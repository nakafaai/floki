// A single hardware queue feeds all sessions on the selected NVIDIA adapter.
// CPU work ends at scene staging. Only explicit readback copies pixels to RAM.
#include <stdio.h>
#include <initguid.h>
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <d3dcompiler.h>
#define FLOKI_GPU_IMPLEMENTATION
#include "../mac/floki_metal.h"
#include "floki_nvenc_abi.h"

static const char shaders[] = {
#embed "floki_shaders.hlsl"
};

#define DROP(p) do { if (p) (p)->lpVtbl->Release(p); } while (0)
#define UAV D3D12_RESOURCE_STATE_UNORDERED_ACCESS
#define SRV D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE
#define COMMON D3D12_RESOURCE_STATE_COMMON
#define COPY_SRC D3D12_RESOURCE_STATE_COPY_SOURCE
#define COPY_DST D3D12_RESOURCE_STATE_COPY_DEST
#define GPU_ADDRESS(p) ID3D12Resource_GetGPUVirtualAddress(p)

enum { PAINT, OUTLINE, FINISH, VIDEO, PIPELINES };
enum { GROUND, WASH, RGBA, NV12_PLANES, RESOURCES };
enum { INPUTS = 3, READ_VIEWS = 3, VIEWS = READ_VIEWS+RESOURCES };

typedef struct {
    uint32_t refs;
    IDXGIAdapter3 *adapter;
    DXGI_ADAPTER_DESC1 desc;
    ID3D12Device *device;
    ID3D12CommandQueue *queue;
    ID3D12RootSignature *root;
    ID3D12PipelineState *pipeline[PIPELINES];
} Physical;

static Physical gpu;

typedef struct {
    HMODULE dll;
    uint64_t handle;
    uint64_t (*create)(uint32_t,uint32_t);
    int32_t (*submit)(uint64_t,const FramePacket *,const InstanceRecord *,size_t);
    int32_t (*scene)(uint64_t,const FramePacket *,const InstanceRecord *,size_t,const SceneParams *,
                     const Surface *,size_t);
    int32_t (*lit)(uint64_t,const FramePacket *,const InstanceRecord *,size_t,const SceneParams *,
                   const Surface *,size_t,const GpuLightRecord *,size_t);
    int32_t (*finish)(uint64_t);
    int32_t (*read)(uint64_t,uint8_t *,size_t);
    uint64_t (*usage)(uint64_t);
    uint64_t (*budget)(uint64_t);
    uint64_t (*dedicated)(uint64_t);
    int32_t (*name)(uint64_t,uint8_t *,size_t);
    void (*destroy)(uint64_t);
} Vulkan;

struct Native {
    Vulkan vk;
    bool attached, failed;
    ID3D12CommandAllocator *allocator;
    ID3D12GraphicsCommandList *cmd;
    ID3D12Fence *fence;
    uint64_t serial;
    ID3D12Heap *pool;
    ID3D12Resource *buffers[RESOURCES], *upload, *readback;
    ID3D12DescriptorHeap *descriptors;
    D3D12_GPU_DESCRIPTOR_HANDLE views[VIEWS];
    uint32_t capacity;
    Encoder enc[2];
};

static bool open_vulkan(Host *h) {
    Vulkan *v = &h->device->vk;
    wchar_t path[32768];
    DWORD len = GetEnvironmentVariableW(L"FLOKI_VK_DLL",path,32768);
    if (len) {
        if (len >= 32768 || len < 4 || path[1] != L':' || (path[2] != L'\\' && path[2] != L'/')) return false;
        v->dll = LoadLibraryExW(path,NULL,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    } else {
        v->dll = LoadLibraryExW(L"floki_vk_rt.dll",NULL,LOAD_LIBRARY_SEARCH_APPLICATION_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    }
    if (!v->dll) return false;
#define LOAD_VK(field,name) v->field = (typeof(v->field))GetProcAddress(v->dll,"floki_vk_" name)
    LOAD_VK(create,"create");
    LOAD_VK(submit,"submit");
    LOAD_VK(scene,"submit_scene");
    LOAD_VK(lit,"submit_lit");
    LOAD_VK(finish,"finish");
    LOAD_VK(read,"readback_rgba");
    LOAD_VK(usage,"vram_usage_bytes");
    LOAD_VK(budget,"vram_budget_bytes");
    LOAD_VK(dedicated,"dedicated_bytes");
    LOAD_VK(name,"adapter_name");
    LOAD_VK(destroy,"destroy");
#undef LOAD_VK
    if (!v->create || !v->submit || !v->scene || !v->lit || !v->finish || !v->read ||
        !v->usage || !v->budget || !v->dedicated || !v->name || !v->destroy) return false;
    v->handle = v->create(h->width,h->height);
    if (!v->handle) return false;
    h->dedicated = v->dedicated(v->handle);
    int32_t bytes = v->name(v->handle,(uint8_t *)h->name,sizeof(h->name)-1);
    if (bytes <= 0 || bytes >= (int32_t)sizeof(h->name)) return false;
    h->name[bytes] = 0;
    return true;
}

static int submit_vulkan(Vulkan *v, const Submission *s) {
    if (!s->scene) return v->submit(v->handle,s->packet,s->instances,s->count);
    if (!s->light_count) return v->scene(v->handle,s->packet,s->instances,s->count,
                                         s->scene,s->surfaces,s->count);
    return v->lit(v->handle,s->packet,s->instances,s->count,s->scene,s->surfaces,
                  s->count,s->lights,s->light_count);
}

static bool choose_adapter(void) {
    IDXGIFactory4 *factory = NULL;
    if (FAILED(CreateDXGIFactory1(&IID_IDXGIFactory4,(void **)&factory))) return false;
    for (UINT i = 0; ; ++i) {
        IDXGIAdapter1 *a = NULL;
        DXGI_ADAPTER_DESC1 desc;
        if (FAILED(IDXGIFactory4_EnumAdapters1(factory,i,&a))) break;
        if (SUCCEEDED(IDXGIAdapter1_GetDesc1(a,&desc)) && !(desc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE) &&
            desc.VendorId == 0x10de && desc.DedicatedVideoMemory > gpu.desc.DedicatedVideoMemory &&
            SUCCEEDED(D3D12CreateDevice((IUnknown *)a,D3D_FEATURE_LEVEL_12_0,&IID_ID3D12Device,NULL))) {
            IDXGIAdapter3 *candidate = NULL;
            if (SUCCEEDED(IDXGIAdapter1_QueryInterface(a,&IID_IDXGIAdapter3,(void **)&candidate))) {
                DROP(gpu.adapter);
                gpu.adapter = candidate;
                gpu.desc = desc;
            }
        }
        DROP(a);
    }
    DROP(factory);
    return gpu.adapter && SUCCEEDED(D3D12CreateDevice((IUnknown *)gpu.adapter,D3D_FEATURE_LEVEL_12_0,
                                                      &IID_ID3D12Device,(void **)&gpu.device));
}

static bool make_pipelines(void) {
    D3D12_ROOT_PARAMETER roots[INPUTS+VIEWS] = {0};
    D3D12_DESCRIPTOR_RANGE ranges[VIEWS] = {0};
    for (UINT i = 0; i < INPUTS; ++i) {
        roots[i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
        roots[i].Descriptor.ShaderRegister = i;
    }
    for (UINT i = 0; i < VIEWS; ++i) {
        bool read = i < READ_VIEWS;
        ranges[i].NumDescriptors = 1;
        ranges[i].RangeType = read ? D3D12_DESCRIPTOR_RANGE_TYPE_SRV : D3D12_DESCRIPTOR_RANGE_TYPE_UAV;
        ranges[i].BaseShaderRegister = read ? INPUTS+i : i-READ_VIEWS;
        roots[INPUTS+i].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        roots[INPUTS+i].DescriptorTable = (D3D12_ROOT_DESCRIPTOR_TABLE){1,&ranges[i]};
    }
    D3D12_ROOT_SIGNATURE_DESC desc = {.NumParameters=INPUTS+VIEWS, .pParameters=roots};
    ID3DBlob *blob = NULL, *error = NULL;
    HRESULT hr = D3D12SerializeRootSignature(&desc,D3D_ROOT_SIGNATURE_VERSION_1,&blob,&error);
    DROP(error);
    if (FAILED(hr)) return false;
    hr = ID3D12Device_CreateRootSignature(gpu.device,0,ID3D10Blob_GetBufferPointer(blob),
        ID3D10Blob_GetBufferSize(blob),&IID_ID3D12RootSignature,(void **)&gpu.root);
    DROP(blob);
    if (FAILED(hr)) return false;
    const char *entry[] = {"paint","outline","finishPaint","video"};
    for (int i = 0; i < PIPELINES; ++i) {
        error = blob = NULL;
        hr = D3DCompile(shaders,sizeof(shaders),"floki_shaders.hlsl",NULL,NULL,entry[i],"cs_5_1",
                        D3DCOMPILE_ENABLE_STRICTNESS|D3DCOMPILE_OPTIMIZATION_LEVEL3|
                        D3DCOMPILE_WARNINGS_ARE_ERRORS,0,&blob,&error);
        if (FAILED(hr) && error) fprintf(stderr,"%s\n",(char *)ID3D10Blob_GetBufferPointer(error));
        DROP(error);
        if (FAILED(hr)) return false;
        D3D12_COMPUTE_PIPELINE_STATE_DESC pso = {.pRootSignature=gpu.root,
            .CS={ID3D10Blob_GetBufferPointer(blob),ID3D10Blob_GetBufferSize(blob)}};
        hr = ID3D12Device_CreateComputePipelineState(gpu.device,&pso,&IID_ID3D12PipelineState,
                                                     (void **)&gpu.pipeline[i]);
        DROP(blob);
        if (FAILED(hr)) return false;
    }
    return true;
}

static void release_device(void) {
    for (int i = 0; i < PIPELINES; ++i) DROP(gpu.pipeline[i]);
    DROP(gpu.root);
    DROP(gpu.queue);
    DROP(gpu.device);
    DROP(gpu.adapter);
    gpu = (Physical){0};
}

static bool attach(Host *h) {
    if (!gpu.refs) {
        D3D12_COMMAND_QUEUE_DESC desc = {.Type=D3D12_COMMAND_LIST_TYPE_DIRECT};
        if (!choose_adapter() || FAILED(ID3D12Device_CreateCommandQueue(gpu.device,&desc,
            &IID_ID3D12CommandQueue,(void **)&gpu.queue)) || !make_pipelines()) {
            release_device();
            return false;
        }
    }
    ++gpu.refs;
    h->device->attached = true;
    h->dedicated = gpu.desc.DedicatedVideoMemory;
    WideCharToMultiByte(CP_UTF8,0,gpu.desc.Description,-1,h->name,sizeof(h->name),NULL,NULL);
    return true;
}

static Memory native_memory(Host *h) {
    if (h->backend == 2) {
        Vulkan *v = &h->device->vk;
        return (Memory){v->budget(v->handle),v->usage(v->handle)};
    }
    DXGI_QUERY_VIDEO_MEMORY_INFO info;
    if (FAILED(IDXGIAdapter3_QueryVideoMemoryInfo(gpu.adapter,0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&info)))
        return (Memory){0};
    uint64_t limit = info.Budget < h->dedicated ? info.Budget : h->dedicated;
    return (Memory){limit,info.CurrentUsage};
}

static D3D12_RESOURCE_DESC buffer_desc(uint64_t bytes, bool writable) {
    return (D3D12_RESOURCE_DESC){.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER, .Width=bytes,
        .Height=1, .DepthOrArraySize=1, .MipLevels=1, .SampleDesc.Count=1,
        .Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
        .Flags=writable ? D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS : D3D12_RESOURCE_FLAG_NONE};
}

static ID3D12Resource *committed(D3D12_HEAP_TYPE type, D3D12_RESOURCE_DESC desc, D3D12_RESOURCE_STATES state) {
    D3D12_HEAP_PROPERTIES heap = {.Type=type, .CreationNodeMask=1, .VisibleNodeMask=1};
    ID3D12Resource *r = NULL;
    HRESULT hr = ID3D12Device_CreateCommittedResource(gpu.device,&heap,D3D12_HEAP_FLAG_NONE,&desc,
                                                       state,NULL,&IID_ID3D12Resource,(void **)&r);
    return SUCCEEDED(hr) ? r : NULL;
}

static uint64_t allocation_size(D3D12_RESOURCE_DESC *desc) {
    D3D12_RESOURCE_ALLOCATION_INFO info;
    ID3D12Device_GetResourceAllocationInfo(gpu.device,&info,0,1,desc);
    return info.SizeInBytes;
}

// Root GPU addresses cannot distinguish overlapping placed resources. Each
// view identifies its exact buffer, element count and stride for validation.
static bool make_views(Native *n, const D3D12_RESOURCE_DESC *desc) {
    D3D12_DESCRIPTOR_HEAP_DESC heap = {.NumDescriptors=VIEWS,
        .Type=D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, .Flags=D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE};
    if (FAILED(ID3D12Device_CreateDescriptorHeap(gpu.device,&heap,&IID_ID3D12DescriptorHeap,
               (void **)&n->descriptors))) return false;
    UINT step = ID3D12Device_GetDescriptorHandleIncrementSize(gpu.device,heap.Type);
    D3D12_CPU_DESCRIPTOR_HANDLE cpu;
    D3D12_GPU_DESCRIPTOR_HANDLE address;
    ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(n->descriptors,&cpu);
    ID3D12DescriptorHeap_GetGPUDescriptorHandleForHeapStart(n->descriptors,&address);
    const UINT stride[RESOURCES] = {32,16,4,4};
    for (UINT i = 0; i < VIEWS; ++i) {
        UINT id = i < READ_VIEWS ? i : i-READ_VIEWS;
        UINT count = (UINT)(desc[id].Width/stride[id]);
        if (i < READ_VIEWS) {
            D3D12_SHADER_RESOURCE_VIEW_DESC view = {.ViewDimension=D3D12_SRV_DIMENSION_BUFFER,
                .Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,
                .Buffer={.NumElements=count, .StructureByteStride=stride[id]}};
            ID3D12Device_CreateShaderResourceView(gpu.device,n->buffers[id],&view,cpu);
        } else {
            D3D12_UNORDERED_ACCESS_VIEW_DESC view = {.ViewDimension=D3D12_UAV_DIMENSION_BUFFER,
                .Buffer={.NumElements=count, .StructureByteStride=stride[id]}};
            ID3D12Device_CreateUnorderedAccessView(gpu.device,n->buffers[id],NULL,&view,cpu);
        }
        n->views[i] = address;
        cpu.ptr += step;
        address.ptr += step;
    }
    return true;
}

static bool allocate_pool(Host *h) {
    Native *n = h->device;
    uint64_t pixels = (uint64_t)h->width*h->height;
    uint64_t yuv = ((h->width+255u)&~255u)*(h->height+h->height/2u);
    D3D12_RESOURCE_DESC desc[RESOURCES] = {
        buffer_desc(32*pixels,true),buffer_desc(16*pixels,true),
        buffer_desc(4*pixels,true),buffer_desc(yuv,true)
    };
    // Two physical spans. Ground dies at outline, wash dies at finishPaint.
    // The final RGBA and planar buffers reuse those bytes without inheriting data.
    uint64_t span[2] = {0};
    for (unsigned i = 0; i < RESOURCES; ++i) {
        uint64_t size = allocation_size(&desc[i]);
        if (size == UINT64_MAX) return false;
        if (size > span[i%2]) span[i%2] = size;
    }
    Memory mem = native_memory(h);
    if (!admits(mem.limit,mem.usage,span[0]+span[1])) return false;
    D3D12_HEAP_DESC heap = {.SizeInBytes=span[0]+span[1], .Flags=D3D12_HEAP_FLAG_ALLOW_ONLY_BUFFERS,
        .Properties={.Type=D3D12_HEAP_TYPE_DEFAULT, .CreationNodeMask=1, .VisibleNodeMask=1}};
    if (FAILED(ID3D12Device_CreateHeap(gpu.device,&heap,&IID_ID3D12Heap,(void **)&n->pool))) return false;
    for (unsigned i = 0; i < RESOURCES; ++i)
        if (FAILED(ID3D12Device_CreatePlacedResource(gpu.device,n->pool,(i%2)*span[0],&desc[i],COMMON,
            NULL,&IID_ID3D12Resource,(void **)&n->buffers[i]))) return false;
    return make_views(n,desc);
}

static bool native_open(Host *h) {
    Native *n = h->device = calloc(1,sizeof(Native));
    if (!n) return false;
    if (h->backend == 2) return open_vulkan(h);
    if (h->backend != 0 || !attach(h) || !allocate_pool(h)) return false;
    D3D12_COMMAND_LIST_TYPE type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    if (FAILED(ID3D12Device_CreateCommandAllocator(gpu.device,type,&IID_ID3D12CommandAllocator,
        (void **)&n->allocator))) return false;
    if (FAILED(ID3D12Device_CreateCommandList(gpu.device,0,type,n->allocator,NULL,
        &IID_ID3D12GraphicsCommandList,(void **)&n->cmd))) return false;
    return SUCCEEDED(ID3D12GraphicsCommandList_Close(n->cmd)) &&
           SUCCEEDED(ID3D12Device_CreateFence(gpu.device,0,D3D12_FENCE_FLAG_NONE,&IID_ID3D12Fence,(void **)&n->fence));
}

static int native_finish(Host *h) {
    Native *n = h->device;
    if (h->backend == 2) return n->vk.finish(n->vk.handle);
    if (n->failed) return DEVICE_ERROR;
    if (!n->serial) return 0;
    if (ID3D12Fence_GetCompletedValue(n->fence) < n->serial &&
        FAILED(ID3D12Fence_SetEventOnCompletion(n->fence,n->serial,NULL))) n->failed = true;
    if (ID3D12Fence_GetCompletedValue(n->fence) == UINT64_MAX) n->failed = true;
    return n->failed ? DEVICE_ERROR : 0;
}

static void native_close(Host *h) {
    Native *n = h->device;
    if (!n) return;
    if (n->vk.handle) n->vk.destroy(n->vk.handle);
    if (n->vk.dll) FreeLibrary(n->vk.dll);
    if (n->attached) {
        native_finish(h);
        nv_release(&n->enc[0]);
        nv_release(&n->enc[1]);
        DROP(n->readback);
        DROP(n->upload);
        DROP(n->descriptors);
        for (int i = 0; i < RESOURCES; ++i) DROP(n->buffers[i]);
        DROP(n->pool);
        DROP(n->cmd);
        DROP(n->allocator);
        DROP(n->fence);
        if (--gpu.refs == 0) release_device();
    }
    free(n);
}

static bool begin_commands(Host *h) {
    Native *n = h->device;
    if (native_finish(h) || FAILED(ID3D12CommandAllocator_Reset(n->allocator)) ||
        FAILED(ID3D12GraphicsCommandList_Reset(n->cmd,n->allocator,NULL))) return false;
    ID3D12GraphicsCommandList_SetComputeRootSignature(n->cmd,gpu.root);
    ID3D12GraphicsCommandList_SetDescriptorHeaps(n->cmd,1,&n->descriptors);
    return true;
}

static int execute(Native *n) {
    if (FAILED(ID3D12GraphicsCommandList_Close(n->cmd))) return DEVICE_ERROR;
    ID3D12CommandList *list = (ID3D12CommandList *)n->cmd;
    ID3D12CommandQueue_ExecuteCommandLists(gpu.queue,1,&list);
    if (FAILED(ID3D12CommandQueue_Signal(gpu.queue,n->fence,++n->serial))) {
        n->failed = true;
        return DEVICE_ERROR;
    }
    return 0;
}

static void transition(Native *n, int id, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
    D3D12_RESOURCE_BARRIER b = {.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
        .Transition={n->buffers[id],D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,before,after}};
    ID3D12GraphicsCommandList_ResourceBarrier(n->cmd,1,&b);
}

static void activate(Native *n, int id) {
    D3D12_RESOURCE_BARRIER b = {.Type=D3D12_RESOURCE_BARRIER_TYPE_ALIASING,
                                .Aliasing={NULL,n->buffers[id]}};
    ID3D12GraphicsCommandList_ResourceBarrier(n->cmd,1,&b);
    transition(n,id,COMMON,UAV);
    ID3D12GraphicsCommandList_SetComputeRootDescriptorTable(n->cmd,INPUTS+READ_VIEWS+id,n->views[READ_VIEWS+id]);
}

static void bind_read(Native *n, int id, D3D12_RESOURCE_STATES before) {
    transition(n,id,before,SRV);
    ID3D12GraphicsCommandList_SetComputeRootDescriptorTable(n->cmd,INPUTS+id,n->views[id]);
}

static void dispatch(Native *n, int stage, uint32_t width, uint32_t height) {
    ID3D12GraphicsCommandList_SetPipelineState(n->cmd,gpu.pipeline[stage]);
    ID3D12GraphicsCommandList_Dispatch(n->cmd,(width+7)/8,(height+7)/8,1);
}

static bool stage_scene(Host *h, const Globals *globals) {
    Native *n = h->device;
    uint32_t capacity = h->capacity ? h->capacity : 1;
    if (capacity > n->capacity) {
        uint64_t bytes = sizeof(Globals)+capacity*(sizeof(Object)+2*sizeof(Node));
        ID3D12Resource *upload = committed(D3D12_HEAP_TYPE_UPLOAD,buffer_desc(bytes,false),
                                          D3D12_RESOURCE_STATE_GENERIC_READ);
        if (!upload) return false;
        DROP(n->upload);
        n->upload = upload;
        n->capacity = capacity;
    }
    D3D12_RANGE no_reads = {0};
    uint8_t *base = NULL;
    if (FAILED(ID3D12Resource_Map(n->upload,0,&no_reads,(void **)&base))) return false;
    memcpy(base,globals,sizeof(Globals));
    if (globals->count) {
        memcpy(base+sizeof(Globals),h->objects,globals->count*sizeof(Object));
        memcpy(base+sizeof(Globals)+capacity*sizeof(Object),h->nodes,globals->node_count*sizeof(Node));
    }
    ID3D12Resource_Unmap(n->upload,0,NULL);
    return true;
}

static int native_submit(Host *h, const Submission *s, const Globals *globals) {
    Native *n = h->device;
    if (h->backend == 2) return submit_vulkan(&n->vk,s);
    if (native_finish(h) || !stage_scene(h,globals) || !begin_commands(h)) return DEVICE_ERROR;
    D3D12_GPU_VIRTUAL_ADDRESS objects = GPU_ADDRESS(n->upload)+sizeof(Globals);
    ID3D12GraphicsCommandList_SetComputeRootShaderResourceView(n->cmd,0,GPU_ADDRESS(n->upload));
    ID3D12GraphicsCommandList_SetComputeRootShaderResourceView(n->cmd,1,objects);
    ID3D12GraphicsCommandList_SetComputeRootShaderResourceView(n->cmd,2,objects+n->capacity*sizeof(Object));
    activate(n,GROUND);
    dispatch(n,PAINT,h->width,h->height);
    bind_read(n,GROUND,UAV);
    activate(n,WASH);
    dispatch(n,OUTLINE,h->width,h->height);
    transition(n,GROUND,SRV,COMMON);
    bind_read(n,WASH,UAV);
    activate(n,RGBA);
    dispatch(n,FINISH,h->width,h->height);
    transition(n,WASH,SRV,COMMON);
    transition(n,RGBA,UAV,COMMON);
    return execute(n);
}

static int native_read(Host *h, uint8_t *dst, size_t capacity) {
    Native *n = h->device;
    if (h->backend == 2) return n->vk.read(n->vk.handle,dst,capacity);
    size_t bytes = (size_t)h->width*h->height*4;
    if (!n->readback) n->readback = committed(D3D12_HEAP_TYPE_READBACK,buffer_desc(bytes,false),COPY_DST);
    if (!n->readback || !begin_commands(h)) return DEVICE_ERROR;
    transition(n,RGBA,COMMON,COPY_SRC);
    ID3D12GraphicsCommandList_CopyBufferRegion(n->cmd,n->readback,0,n->buffers[RGBA],0,bytes);
    transition(n,RGBA,COPY_SRC,COMMON);
    if (execute(n) || native_finish(h)) return DEVICE_ERROR;
    D3D12_RANGE range = {0,bytes}, no_writes = {0};
    void *base = NULL;
    if (FAILED(ID3D12Resource_Map(n->readback,0,&range,&base))) return DEVICE_ERROR;
    memcpy(dst,base,bytes);
    ID3D12Resource_Unmap(n->readback,0,&no_writes);
    return 0;
}

static int encoder_open(Host *h, uint32_t slot, uint32_t codec, uint32_t fps) {
    Encoder *e = &h->device->enc[slot];
    if (e->session) return BUSY;
    uint32_t capacity = h->width*h->height*3;
    if (capacity < 1u<<20) capacity = 1u<<20;
    D3D12_RESOURCE_DESC tex = {.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D, .Width=h->width,
        .Height=h->height, .DepthOrArraySize=1, .MipLevels=1, .Format=DXGI_FORMAT_NV12, .SampleDesc.Count=1};
    Memory mem = native_memory(h);
    if (!admits(mem.limit,mem.usage,allocation_size(&tex))) return OVER_BUDGET;
    e->width = h->width;
    e->height = h->height;
    int rc = nv_configure(e,gpu.device,codec,fps);
    if (!rc) {
        e->texture = committed(D3D12_HEAP_TYPE_DEFAULT,tex,COMMON);
        e->bitstream = committed(D3D12_HEAP_TYPE_READBACK,buffer_desc(capacity,false),COPY_DST);
        if (!e->texture || !e->bitstream || FAILED(ID3D12Device_CreateFence(gpu.device,0,
            D3D12_FENCE_FLAG_NONE,&IID_ID3D12Fence,(void **)&e->complete))) rc = DEVICE_ERROR;
    }
    if (!rc) rc = nv_register(e,capacity);
    if (rc) nv_release(e);
    return rc;
}

static int encoder_close(Host *h, uint32_t slot) {
    int rc = native_finish(h);
    int status = nv_release(&h->device->enc[slot]);
    return rc ? rc : status;
}

uint32_t floki_gpu_encoder_engines(uint64_t token, uint32_t slot) {
    enter_driver();
    Host *h = lookup(token);
    uint32_t count = h && h->backend == 0 && slot < 2 ? h->device->enc[slot].engines : 0;
    leave_driver();
    return count;
}

static void copy_nv12(Native *n, Encoder *e) {
    uint32_t pitch = (e->width+255u)&~255u;
    D3D12_RESOURCE_BARRIER barrier = {.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
        .Transition={e->texture,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,COMMON,COPY_DST}};
    ID3D12GraphicsCommandList_ResourceBarrier(n->cmd,1,&barrier);
    for (unsigned plane = 0; plane < 2; ++plane) {
        D3D12_TEXTURE_COPY_LOCATION dst = {.pResource=e->texture,
            .Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX, .SubresourceIndex=plane};
        D3D12_TEXTURE_COPY_LOCATION src = {.pResource=n->buffers[NV12_PLANES],
            .Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT,
            .PlacedFootprint={.Offset=plane*pitch*e->height, .Footprint={
                .Format=plane ? DXGI_FORMAT_R8G8_UNORM : DXGI_FORMAT_R8_UNORM,
                .Width=e->width>>plane, .Height=e->height>>plane, .Depth=1, .RowPitch=pitch}}};
        ID3D12GraphicsCommandList_CopyTextureRegion(n->cmd,&dst,0,0,0,&src,NULL);
    }
    barrier.Transition.StateBefore = COPY_DST;
    barrier.Transition.StateAfter = COMMON;
    ID3D12GraphicsCommandList_ResourceBarrier(n->cmd,1,&barrier);
}

static int encode(Host *h, uint32_t mask, bool key, Output outputs[2]) {
    Native *n = h->device;
    for (int i = 0; i < 2; ++i)
        if ((mask&(1u<<i)) && (!n->enc[i].session || n->enc[i].broken)) return UNAVAILABLE;
    if (!begin_commands(h)) return DEVICE_ERROR;
    ID3D12GraphicsCommandList_SetComputeRootShaderResourceView(n->cmd,0,GPU_ADDRESS(n->upload));
    bind_read(n,RGBA,COMMON);
    activate(n,NV12_PLANES);
    dispatch(n,VIDEO,(h->width+3)/4,h->height+h->height/2);
    transition(n,RGBA,SRV,COMMON);
    transition(n,NV12_PLANES,UAV,COPY_SRC);
    for (int i = 0; i < 2; ++i)
        if (mask&(1u<<i)) copy_nv12(n,&n->enc[i]);
    transition(n,NV12_PLANES,COPY_SRC,COMMON);
    if (execute(n)) return DEVICE_ERROR;
    // Submit both sessions before locking either output. Always drain the
    // other session if a send fails or one caller buffer proves too small.
    int rc = 0;
    for (int i = 0; i < 2; ++i) {
        if (!(mask&(1u<<i))) continue;
        int status = nv_send(&n->enc[i],n->fence,n->serial,key);
        if (status) rc = status;
    }
    for (int i = 0; i < 2; ++i) {
        if (!n->enc[i].pending) continue;
        int status = nv_receive(&n->enc[i],&outputs[i]);
        if (status) rc = status;
    }
    if (rc) for (int i = 0; i < 2; ++i)
        if (mask&(1u<<i)) n->enc[i].needsIdr = true;
    return rc;
}
