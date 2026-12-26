#include "vk_geometry.h"

// Embed the validated module so the DLL never resolves shaders from the caller's
// working directory. Rebuild the driver after changing the Slang source.
alignas(uint32_t) static const unsigned char shader_code[] = {
#embed "generated/floki_npr.spv"
};
static_assert(sizeof(shader_code) >= 20 && sizeof(shader_code) % 4 == 0);

enum { FRAME, OBJECTS, SCENE, SURFACES, LIGHTS, LAYERS, PIXELS, STORAGE_COUNT };
static const VkBufferUsageFlags input_usage =
    VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT;

typedef struct {
    VkAccelerationStructureKHR handle;
    Buffer storage, scratch;
} Acceleration;

typedef struct Context {
    Device device;
    VkCommandPool pool;
    VkCommandBuffer cmd;
    VkDescriptorSetLayout bindings;
    VkPipelineLayout layout;
    VkPipeline pipeline;
    Acceleration bottom[SHAPE_COUNT], top;
    VkDeviceAddress addresses[SHAPE_COUNT];
    Buffer vertices, transforms, buffers[STORAGE_COUNT], readback;
    uint32_t width, height;
    size_t pixel_bytes, object_count;
    bool pending, submitted;
    uint64_t token;
    struct Context *next;
} Context;

// Opaque tokens avoid dereferencing stale or foreign handles. The caller owns
// synchronization of an individual handle, including destruction.
static SRWLOCK registry_lock = SRWLOCK_INIT;
static Context *contexts;
static uint64_t next_token;

static Context *lookup(uint64_t token) {
    AcquireSRWLockShared(&registry_lock);
    Context *ctx = contexts;
    while (ctx && ctx->token != token) ctx = ctx->next;
    ReleaseSRWLockShared(&registry_lock);
    return ctx;
}

static int32_t begin_commands(Context *ctx) {
    Device *d = &ctx->device;
    VK_TRY(d->vkResetCommandPool(d->handle, ctx->pool, 0));
    VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    VK_TRY(d->vkBeginCommandBuffer(ctx->cmd, &begin));
    return FLOKI_VK_OK;
}

static int32_t queue_commands(Context *ctx) {
    Device *d = &ctx->device;
    VK_TRY(d->vkEndCommandBuffer(ctx->cmd));
    VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,
        .commandBufferCount = 1, .pCommandBuffers = &ctx->cmd};
    VK_TRY(d->vkQueueSubmit(d->queue, 1, &submit, VK_NULL_HANDLE));
    ctx->pending = true;
    return FLOKI_VK_OK;
}

static int32_t wait_for_queue(Context *ctx) {
    if (ctx->pending) {
        Device *d = &ctx->device;
        VK_TRY(d->vkQueueWaitIdle(d->queue));
        ctx->pending = false;
    }
    return FLOKI_VK_OK;
}

static void barrier(Context *ctx, VkPipelineStageFlags src, VkAccessFlags writes,
                    VkPipelineStageFlags dst, VkAccessFlags reads) {
    VkMemoryBarrier memory = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER,
        .srcAccessMask = writes, .dstAccessMask = reads};
    ctx->device.vkCmdPipelineBarrier(ctx->cmd, src, dst, 0, 1, &memory, 0, NULL, 0, NULL);
}

static void release_as(Device *d, Acceleration *as) {
    if (as->handle) d->vkDestroyAccelerationStructureKHR(d->handle, as->handle, NULL);
    as->handle = VK_NULL_HANDLE;
    release_buffer(d, &as->storage);
    release_buffer(d, &as->scratch);
}

static int32_t build_as(Context *ctx, Acceleration *as, VkAccelerationStructureTypeKHR type,
                        const VkAccelerationStructureGeometryKHR *geometry, uint32_t count) {
    Device *d = &ctx->device;
    VkAccelerationStructureBuildGeometryInfoKHR build = {
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR,
        .type = type, .mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
        .flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR,
        .geometryCount = 1, .pGeometries = geometry};
    VkAccelerationStructureBuildSizesInfoKHR sizes = {
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
    d->vkGetAccelerationStructureBuildSizesKHR(d->handle, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR,
                                                &build, &count, &sizes);
    if (!as->handle || as->storage.size < sizes.accelerationStructureSize) {
        release_as(d, as);
        TRY(make_buffer(d, &as->storage, sizes.accelerationStructureSize,
            VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, false));
        VkAccelerationStructureCreateInfoKHR create = {
            .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR,
            .buffer = as->storage.handle, .size = as->storage.size, .type = type};
        VK_TRY(d->vkCreateAccelerationStructureKHR(d->handle, &create, NULL, &as->handle));
    }
    VkDeviceSize mask = d->scratch_alignment - 1u;
    TRY(make_buffer(d, &as->scratch, sizes.buildScratchSize + mask + 1,
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, false));
    build.scratchData.deviceAddress = (as->scratch.address + mask) & ~mask;
    build.dstAccelerationStructure = as->handle;
    VkAccelerationStructureBuildRangeInfoKHR range = {.primitiveCount = count};
    const VkAccelerationStructureBuildRangeInfoKHR *ranges[] = {&range};
    d->vkCmdBuildAccelerationStructuresKHR(ctx->cmd, 1, &build, ranges);
    return FLOKI_VK_OK;
}

static int32_t build_meshes(Context *ctx) {
    Device *d = &ctx->device;
    TRY(make_buffer(d, &ctx->vertices, sizeof(Vertex) * MAX_VERTICES * SHAPE_COUNT, input_usage, true));
    TRY(begin_commands(ctx));
    for (unsigned i = 0; i < SHAPE_COUNT; ++i) {
        unsigned offset = i * MAX_VERTICES;
        uint32_t n = mesh_vertices(i, (Vertex *)ctx->vertices.mapped + offset);
        VkAccelerationStructureGeometryKHR geom = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
            .geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR, .flags = VK_GEOMETRY_OPAQUE_BIT_KHR,
            .geometry.triangles = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR,
                .vertexFormat = VK_FORMAT_R32G32B32_SFLOAT, .vertexStride = sizeof(Vertex), .maxVertex = n - 1,
                .vertexData.deviceAddress = ctx->vertices.address + offset * sizeof(Vertex),
                .indexType = VK_INDEX_TYPE_NONE_KHR}};
        TRY(build_as(ctx, &ctx->bottom[i], VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR, &geom, n / 3));
    }
    barrier(ctx, VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR, VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR,
            VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR, VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR);
    TRY(queue_commands(ctx));
    TRY(wait_for_queue(ctx));
    release_buffer(d, &ctx->vertices);
    for (unsigned i = 0; i < SHAPE_COUNT; ++i) {
        VkAccelerationStructureDeviceAddressInfoKHR query = {
            .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR,
            .accelerationStructure = ctx->bottom[i].handle};
        ctx->addresses[i] = d->vkGetAccelerationStructureDeviceAddressKHR(d->handle, &query);
        if (!ctx->addresses[i]) return FLOKI_VK_DEVICE;
        release_buffer(d, &ctx->bottom[i].scratch);
    }
    return FLOKI_VK_OK;
}

static int32_t create_pipeline(Context *ctx) {
    Device *d = &ctx->device;
    VkCommandPoolCreateInfo pool = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .queueFamilyIndex = d->family};
    VK_TRY(d->vkCreateCommandPool(d->handle, &pool, NULL, &ctx->pool));
    VkCommandBufferAllocateInfo alloc = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .commandPool = ctx->pool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
    VK_TRY(d->vkAllocateCommandBuffers(d->handle, &alloc, &ctx->cmd));

    VkDescriptorSetLayoutBinding bindings[1 + STORAGE_COUNT];
    for (uint32_t i = 0; i < COUNT(bindings); ++i) {
        bindings[i] = (VkDescriptorSetLayoutBinding){.binding = i, .descriptorCount = 1,
            .descriptorType = i == 0 ? VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT};
    }
    VkDescriptorSetLayoutCreateInfo set = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_PUSH_DESCRIPTOR_BIT,
        .bindingCount = COUNT(bindings), .pBindings = bindings};
    VK_TRY(d->vkCreateDescriptorSetLayout(d->handle, &set, NULL, &ctx->bindings));
    VkPushConstantRange range = {.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT, .size = sizeof(Dispatch)};
    VkPipelineLayoutCreateInfo layout = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1, .pSetLayouts = &ctx->bindings, .pushConstantRangeCount = 1, .pPushConstantRanges = &range};
    VK_TRY(d->vkCreatePipelineLayout(d->handle, &layout, NULL, &ctx->layout));
    VkShaderModuleCreateInfo module = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .codeSize = sizeof(shader_code), .pCode = (const uint32_t *)shader_code};
    VkShaderModule shader;
    VK_TRY(d->vkCreateShaderModule(d->handle, &module, NULL, &shader));
    VkComputePipelineCreateInfo info = {.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .layout = ctx->layout, .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = shader, .pName = "main"}};
    VkResult result = d->vkCreateComputePipelines(d->handle, VK_NULL_HANDLE, 1, &info, NULL, &ctx->pipeline);
    d->vkDestroyShaderModule(d->handle, shader, NULL);
    VK_TRY(result);
    return FLOKI_VK_OK;
}

static int32_t initialize(Context *ctx) {
    Device *d = &ctx->device;
    TRY(open_device(d));
    const VkPhysicalDeviceLimits *limits = &d->props.limits;
    if (ctx->pixel_bytes > limits->maxStorageBufferRange / 4u ||
        (ctx->width + 7) / 8 > limits->maxComputeWorkGroupCount[0] ||
        (ctx->height + 7) / 8 > limits->maxComputeWorkGroupCount[1]) return FLOKI_VK_INVALID;
    TRY(create_pipeline(ctx));
    VkBufferUsageFlags storage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    TRY(make_buffer(d, &ctx->buffers[FRAME], sizeof(FramePacket), storage, true));
    TRY(make_buffer(d, &ctx->buffers[SCENE], sizeof(SceneParams), storage, true));
    TRY(make_buffer(d, &ctx->buffers[LIGHTS], sizeof(GpuLightRecord) * MAX_LIGHTS, storage, true));
    VkBufferUsageFlags src = storage | VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    TRY(make_buffer(d, &ctx->buffers[LAYERS], ctx->pixel_bytes * 4, src, false));
    TRY(make_buffer(d, &ctx->buffers[PIXELS], ctx->pixel_bytes, src | VK_BUFFER_USAGE_TRANSFER_DST_BIT, false));
    TRY(make_buffer(d, &ctx->readback, ctx->pixel_bytes + 16, VK_BUFFER_USAGE_TRANSFER_DST_BIT, true));
    return build_meshes(ctx);
}

static void release_context(Context *ctx) {
    Device *d = &ctx->device;
    (void)wait_for_queue(ctx);
    if (ctx->pool) d->vkDestroyCommandPool(d->handle, ctx->pool, NULL);
    if (ctx->pipeline) d->vkDestroyPipeline(d->handle, ctx->pipeline, NULL);
    if (ctx->layout) d->vkDestroyPipelineLayout(d->handle, ctx->layout, NULL);
    if (ctx->bindings) d->vkDestroyDescriptorSetLayout(d->handle, ctx->bindings, NULL);
    release_as(d, &ctx->top);
    for (unsigned i = 0; i < SHAPE_COUNT; ++i) release_as(d, &ctx->bottom[i]);
    release_buffer(d, &ctx->vertices);
    release_buffer(d, &ctx->transforms);
    for (unsigned i = 0; i < STORAGE_COUNT; ++i) release_buffer(d, &ctx->buffers[i]);
    release_buffer(d, &ctx->readback);
    close_device(d);
    free(ctx);
}

uint64_t floki_vk_create(uint32_t width, uint32_t height) {
    if (!width || !height || width > 8192 || height > 8192) return 0;
    Context *ctx = calloc(1, sizeof(*ctx));
    if (!ctx) return 0;
    ctx->width = width;
    ctx->height = height;
    ctx->pixel_bytes = (size_t)width * height * 4;
    int32_t status = initialize(ctx);
    if (status != FLOKI_VK_OK) {
        fprintf(stderr, "floki_vk initialization failed (%d)\n", status);
        release_context(ctx);
        return 0;
    }
    AcquireSRWLockExclusive(&registry_lock);
    ctx->token = ++next_token;
    ctx->next = contexts;
    contexts = ctx;
    ReleaseSRWLockExclusive(&registry_lock);
    return ctx->token;
}

void floki_vk_destroy(uint64_t token) {
    AcquireSRWLockExclusive(&registry_lock);
    Context **entry = &contexts;
    while (*entry && (*entry)->token != token) entry = &(*entry)->next;
    Context *ctx = *entry;
    if (ctx) *entry = ctx->next;
    ReleaseSRWLockExclusive(&registry_lock);
    if (ctx) release_context(ctx);
}

static void record_dispatch(Context *ctx, Dispatch *push) {
    Device *d = &ctx->device;
    // Phase zero reuses the output as a nearest-stroke buffer. Phase one
    // resolves each pixel in place after all cross-pixel writes complete.
    d->vkCmdFillBuffer(ctx->cmd, ctx->buffers[PIXELS].handle, 0, ctx->pixel_bytes, 0);
    barrier(ctx, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
            VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);
    VkWriteDescriptorSetAccelerationStructureKHR top = {
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR,
        .accelerationStructureCount = 1, .pAccelerationStructures = &ctx->top.handle};
    VkWriteDescriptorSet writes[STORAGE_COUNT + 1] = {
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .pNext = &top, .dstBinding = 0,
         .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR}};
    VkDescriptorBufferInfo buffers[STORAGE_COUNT];
    for (unsigned i = 0; i < STORAGE_COUNT; ++i) {
        buffers[i] = (VkDescriptorBufferInfo){.buffer = ctx->buffers[i].handle, .range = ctx->buffers[i].size};
        writes[i + 1] = (VkWriteDescriptorSet){.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
            .dstBinding = i + 1, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
            .pBufferInfo = &buffers[i]};
    }
    d->vkCmdBindPipeline(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->pipeline);
    d->vkCmdPushDescriptorSet(ctx->cmd, VK_PIPELINE_BIND_POINT_COMPUTE, ctx->layout, 0, COUNT(writes), writes);
    for (push->phase = 0; push->phase < 2; ++push->phase) {
        // Both RW bindings are statically writable from this shared entry point.
        if (push->phase == 1) {
            barrier(ctx, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT,
                    VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);
        }
        d->vkCmdPushConstants(ctx->cmd, ctx->layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(*push), push);
        d->vkCmdDispatch(ctx->cmd, (ctx->width + 7) / 8, (ctx->height + 7) / 8, 1);
    }
    barrier(ctx, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT,
            VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT);
    VkBufferCopy rgba = {.size = ctx->pixel_bytes};
    d->vkCmdCopyBuffer(ctx->cmd, ctx->buffers[PIXELS].handle, ctx->readback.handle, 1, &rgba);
    size_t center = (size_t)(ctx->height / 2) * ctx->width + ctx->width / 2;
    VkBufferCopy probe = {.srcOffset = center * 16, .dstOffset = ctx->pixel_bytes, .size = 16};
    d->vkCmdCopyBuffer(ctx->cmd, ctx->buffers[LAYERS].handle, ctx->readback.handle, 1, &probe);
    barrier(ctx, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
            VK_PIPELINE_STAGE_HOST_BIT, VK_ACCESS_HOST_READ_BIT);
}

static int32_t submit(Context *ctx, const FramePacket *packet, const InstanceRecord *objects, size_t count,
                      SceneParams scene, const Surface *surfaces, const GpuLightRecord *lights, size_t light_count) {
    if (!ctx || !packet || packet->version != 1 || packet->width != ctx->width || packet->height != ctx->height ||
        (packet->ns_high & 0x80000000u) || (count && !objects) || count > 32768 ||
        light_count > MAX_LIGHTS || (light_count && !lights)) return FLOKI_VK_INVALID;
    Device *d = &ctx->device;
    if (count > d->max_instances || count > d->props.limits.maxStorageBufferRange / sizeof(Surface))
        return FLOKI_VK_INVALID;
    Dispatch push = {0};
    if (!invert_camera(&scene, &push)) return FLOKI_VK_INVALID;
    GpuLightRecord practical = default_light(&scene);
    if (!light_count) {
        lights = &practical;
        light_count = 1;
    }
    for (size_t i = 0; i < light_count; ++i)
        if (!valid_light(&lights[i])) return FLOKI_VK_INVALID;
    push.light_count = (uint32_t)light_count;
    TRY(wait_for_queue(ctx));
    ctx->submitted = false;
    if (!admits(heap_info(d, d->primary_heap), 0)) return FLOKI_VK_BUDGET;
    // An empty TLAS is valid. Its descriptor buffers must still have nonzero sizes.
    size_t capacity = count ? count : 1;
    TRY(make_buffer(d, &ctx->transforms, capacity * sizeof(VkAccelerationStructureInstanceKHR), input_usage, true));
    TRY(make_buffer(d, &ctx->buffers[OBJECTS], capacity * sizeof(*objects), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true));
    TRY(make_buffer(d, &ctx->buffers[SURFACES], capacity * sizeof(Surface), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true));
    VkAccelerationStructureInstanceKHR *instances = ctx->transforms.mapped;
    Surface *paint = ctx->buffers[SURFACES].mapped;
    for (uint32_t i = 0; i < count; ++i) {
        paint[i] = surfaces ? surfaces[i] : default_surface(objects[i].mesh_id);
        if (!set_transform(&instances[i], &objects[i], &paint[i], i, ctx->addresses)) return FLOKI_VK_INVALID;
    }
    memcpy(ctx->buffers[FRAME].mapped, packet, sizeof(*packet));
    if (count) memcpy(ctx->buffers[OBJECTS].mapped, objects, count * sizeof(*objects));
    memcpy(ctx->buffers[SCENE].mapped, &scene, sizeof(scene));
    memcpy(ctx->buffers[LIGHTS].mapped, lights, light_count * sizeof(*lights));
    if (ctx->transforms.address % 16) return FLOKI_VK_DEVICE;
    TRY(begin_commands(ctx));
    VkAccelerationStructureGeometryKHR geom = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
        .geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR,
        .geometry.instances = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR,
            .data.deviceAddress = ctx->transforms.address}};
    TRY(build_as(ctx, &ctx->top, VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR, &geom, (uint32_t)count));
    barrier(ctx, VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR, VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR,
            VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR);
    record_dispatch(ctx, &push);
    TRY(queue_commands(ctx));
    ctx->submitted = true;
    ctx->object_count = count;
    return FLOKI_VK_OK;
}

int32_t floki_vk_submit(uint64_t token, const FramePacket *packet, const InstanceRecord *objects, size_t count) {
    Context *ctx = lookup(token);
    if (!ctx) return FLOKI_VK_INVALID;
    return submit(ctx, packet, objects, count, default_scene(ctx->width, ctx->height), NULL, NULL, 0);
}

int32_t floki_vk_submit_scene(uint64_t token, const FramePacket *packet, const InstanceRecord *objects, size_t count,
                              const SceneParams *scene, const Surface *surfaces, size_t surface_count) {
    return floki_vk_submit_lit(token, packet, objects, count, scene, surfaces, surface_count, NULL, 0);
}

int32_t floki_vk_submit_lit(uint64_t token, const FramePacket *packet, const InstanceRecord *objects, size_t count,
                            const SceneParams *scene, const Surface *surfaces, size_t surface_count,
                            const GpuLightRecord *lights, size_t light_count) {
    if (!scene || (count && !surfaces) || count != surface_count) return FLOKI_VK_INVALID;
    return submit(lookup(token), packet, objects, count, *scene, surfaces, lights, light_count);
}

int32_t floki_vk_finish(uint64_t token) {
    Context *ctx = lookup(token);
    return ctx ? wait_for_queue(ctx) : FLOKI_VK_INVALID;
}

int32_t floki_vk_readback_rgba(uint64_t token, uint8_t *dst, size_t bytes) {
    Context *ctx = lookup(token);
    if (!ctx || !dst) return FLOKI_VK_INVALID;
    if (!ctx->submitted) return FLOKI_VK_NO_FRAME;
    if (bytes < ctx->pixel_bytes) return FLOKI_VK_BUFFER_SMALL;
    TRY(wait_for_queue(ctx));
    memcpy(dst, ctx->readback.mapped, ctx->pixel_bytes);
    return FLOKI_VK_OK;
}

int32_t floki_vk_center(uint64_t token, FlokiVkCenter *result) {
    Context *ctx = lookup(token);
    if (!ctx || !result) return FLOKI_VK_INVALID;
    if (!ctx->submitted) return FLOKI_VK_NO_FRAME;
    TRY(wait_for_queue(ctx));
    uint32_t words[4];
    memcpy(words, (uint8_t *)ctx->readback.mapped + ctx->pixel_bytes, sizeof(words));
    if (words[3] > ctx->object_count) return FLOKI_VK_DEVICE;
    const InstanceRecord *objects = ctx->buffers[OBJECTS].mapped;
    memcpy(&result->depth_m, &words[0], sizeof(float));
    result->object_id = words[3] ? objects[words[3] - 1].object_id : 0;
    result->blocked_samples = (words[1] >> 24) & 15u;
    result->ao_hits = words[1] >> 28;
    return FLOKI_VK_OK;
}

int32_t floki_vk_info(uint64_t token, FlokiVkInfo *result) {
    Context *ctx = lookup(token);
    if (!ctx || !result) return FLOKI_VK_INVALID;
    *result = heap_info(&ctx->device, ctx->device.primary_heap);
    return FLOKI_VK_OK;
}

uint64_t floki_vk_vram_usage_bytes(uint64_t token) {
    FlokiVkInfo info;
    return floki_vk_info(token, &info) == FLOKI_VK_OK ? info.current_bytes : 0;
}

uint64_t floki_vk_vram_budget_bytes(uint64_t token) {
    FlokiVkInfo info;
    return floki_vk_info(token, &info) == FLOKI_VK_OK ? info.limit_bytes : 0;
}

uint64_t floki_vk_dedicated_bytes(uint64_t token) {
    Context *ctx = lookup(token);
    return ctx ? ctx->device.memory.memoryHeaps[ctx->device.primary_heap].size : 0;
}

int32_t floki_vk_adapter_name(uint64_t token, uint8_t *dst, size_t capacity) {
    Context *ctx = lookup(token);
    if (!ctx || !dst) return FLOKI_VK_INVALID;
    size_t n = strlen(ctx->device.props.deviceName);
    if (n > capacity) return FLOKI_VK_BUFFER_SMALL;
    memcpy(dst, ctx->device.props.deviceName, n);
    return (int32_t)n;
}
