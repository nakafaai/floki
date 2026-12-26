// Private, per-handle Vulkan dispatch and allocation. No import library or SDK runtime.
#ifndef FLOKI_VK_DEVICE_H
#define FLOKI_VK_DEVICE_H

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define VK_NO_PROTOTYPES
#include <windows.h>
#include <vulkan/vulkan.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "floki_vk_rt.h"

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define TRY(expr) do { int32_t status_ = (expr); if (status_ != FLOKI_VK_OK) return status_; } while (0)
#define VK_TRY(expr) do { VkResult result_ = (expr); if (result_ != VK_SUCCESS) { \
    fprintf(stderr, "floki_vk: %s failed (%d)\n", #expr, result_); return FLOKI_VK_DEVICE; } } while (0)

#define INSTANCE_PROCS(X) \
    X(vkDestroyInstance) X(vkEnumeratePhysicalDevices) X(vkGetPhysicalDeviceProperties2) \
    X(vkGetPhysicalDeviceFeatures2) X(vkEnumerateDeviceExtensionProperties) \
    X(vkGetPhysicalDeviceQueueFamilyProperties) X(vkGetPhysicalDeviceMemoryProperties2) \
    X(vkGetPhysicalDeviceFormatProperties) X(vkCreateDevice) X(vkGetDeviceProcAddr)
#define DEVICE_PROCS(X) \
    X(vkDestroyDevice) X(vkGetDeviceQueue) X(vkQueueSubmit) X(vkQueueWaitIdle) \
    X(vkCreateBuffer) X(vkDestroyBuffer) X(vkGetBufferMemoryRequirements) \
    X(vkAllocateMemory) X(vkFreeMemory) X(vkBindBufferMemory) X(vkGetBufferDeviceAddress) \
    X(vkMapMemory) X(vkUnmapMemory) X(vkCreateCommandPool) X(vkDestroyCommandPool) \
    X(vkAllocateCommandBuffers) X(vkResetCommandPool) X(vkBeginCommandBuffer) X(vkEndCommandBuffer) \
    X(vkGetAccelerationStructureBuildSizesKHR) X(vkCreateAccelerationStructureKHR) \
    X(vkGetAccelerationStructureDeviceAddressKHR) X(vkCmdBuildAccelerationStructuresKHR) \
    X(vkDestroyAccelerationStructureKHR) X(vkCreateShaderModule) X(vkDestroyShaderModule) \
    X(vkCreateDescriptorSetLayout) X(vkDestroyDescriptorSetLayout) X(vkCmdPushDescriptorSet) \
    X(vkCreatePipelineLayout) X(vkDestroyPipelineLayout) X(vkCreateComputePipelines) \
    X(vkDestroyPipeline) X(vkCmdBindPipeline) X(vkCmdDispatch) X(vkCmdPipelineBarrier) \
    X(vkCmdPushConstants) X(vkCmdCopyBuffer) X(vkCmdFillBuffer)

typedef struct {
#define DECLARE(name) PFN_##name name;
    INSTANCE_PROCS(DECLARE)
    DEVICE_PROCS(DECLARE)
#undef DECLARE
    HMODULE loader;
    VkInstance instance;
    VkPhysicalDevice gpu;
    VkDevice handle;
    VkQueue queue;
    uint32_t family, loader_api, primary_heap, scratch_alignment;
    uint64_t max_instances;
    VkPhysicalDeviceProperties props;
    VkPhysicalDeviceMemoryProperties memory;
    VkDeviceSize allocated[VK_MAX_MEMORY_HEAPS];
} Device;

typedef struct {
    VkBuffer handle;
    VkDeviceMemory memory;
    VkDeviceAddress address;
    VkDeviceSize size, allocation;
    uint32_t heap;
    void *mapped;
} Buffer;

static const char *const required_extensions[] = {
    VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME, VK_KHR_RAY_QUERY_EXTENSION_NAME,
    VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME, VK_KHR_BUFFER_DEVICE_ADDRESS_EXTENSION_NAME,
    VK_EXT_MEMORY_BUDGET_EXTENSION_NAME
};

static bool supported_extensions(Device *d, VkPhysicalDevice gpu) {
    uint32_t count;
    if (d->vkEnumerateDeviceExtensionProperties(gpu, NULL, &count, NULL) != VK_SUCCESS) return false;
    VkExtensionProperties *items = calloc(count, sizeof(*items));
    if (!items) return false;
    bool ok = d->vkEnumerateDeviceExtensionProperties(gpu, NULL, &count, items) == VK_SUCCESS;
    for (size_t i = 0; ok && i < COUNT(required_extensions); ++i) {
        uint32_t j = 0;
        while (j < count && strcmp(required_extensions[i], items[j].extensionName) != 0) ++j;
        ok = j < count;
    }
    free(items);
    return ok;
}

static bool select_gpu(Device *d, VkPhysicalDevice gpu) {
    VkPhysicalDeviceAccelerationStructurePropertiesKHR limits = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR};
    VkPhysicalDeviceProperties2 p = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &limits};
    d->vkGetPhysicalDeviceProperties2(gpu, &p);
    if (p.properties.apiVersion < VK_API_VERSION_1_4 ||
        p.properties.deviceType != VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ||
        p.properties.limits.maxPerStageDescriptorStorageBuffers < 7 ||
        !limits.minAccelerationStructureScratchOffsetAlignment || !supported_extensions(d, gpu)) return false;

    VkFormatProperties format;
    d->vkGetPhysicalDeviceFormatProperties(gpu, VK_FORMAT_R32G32B32_SFLOAT, &format);
    if (!(format.bufferFeatures & VK_FORMAT_FEATURE_ACCELERATION_STRUCTURE_VERTEX_BUFFER_BIT_KHR)) return false;
    VkPhysicalDeviceRayQueryFeaturesKHR ray = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR};
    VkPhysicalDeviceAccelerationStructureFeaturesKHR accel = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR, .pNext = &ray};
    VkPhysicalDeviceBufferDeviceAddressFeatures addr = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_BUFFER_DEVICE_ADDRESS_FEATURES, .pNext = &accel};
    VkPhysicalDeviceVulkan14Features core = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES, .pNext = &addr};
    VkPhysicalDeviceFeatures2 features = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &core};
    d->vkGetPhysicalDeviceFeatures2(gpu, &features);
    if (!ray.rayQuery || !accel.accelerationStructure || !addr.bufferDeviceAddress || !core.pushDescriptor)
        return false;

    uint32_t count;
    d->vkGetPhysicalDeviceQueueFamilyProperties(gpu, &count, NULL);
    VkQueueFamilyProperties *families = calloc(count, sizeof(*families));
    if (!families) return false;
    d->vkGetPhysicalDeviceQueueFamilyProperties(gpu, &count, families);
    uint32_t family = 0;
    while (family < count && !(families[family].queueFlags & VK_QUEUE_COMPUTE_BIT)) ++family;
    free(families);
    if (family == count) return false;
    ray = (VkPhysicalDeviceRayQueryFeaturesKHR){.sType = ray.sType, .rayQuery = VK_TRUE};
    accel = (VkPhysicalDeviceAccelerationStructureFeaturesKHR){
        .sType = accel.sType, .pNext = &ray, .accelerationStructure = VK_TRUE};
    addr = (VkPhysicalDeviceBufferDeviceAddressFeatures){
        .sType = addr.sType, .pNext = &accel, .bufferDeviceAddress = VK_TRUE};
    core = (VkPhysicalDeviceVulkan14Features){.sType = core.sType, .pNext = &addr, .pushDescriptor = VK_TRUE};
    float priority = 1.0f;
    VkDeviceQueueCreateInfo queue = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = family, .queueCount = 1, .pQueuePriorities = &priority};
    VkDeviceCreateInfo create = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = &core, .queueCreateInfoCount = 1, .pQueueCreateInfos = &queue,
        .enabledExtensionCount = COUNT(required_extensions), .ppEnabledExtensionNames = required_extensions};
    if (d->vkCreateDevice(gpu, &create, NULL, &d->handle) != VK_SUCCESS) return false;

    d->gpu = gpu;
    d->family = family;
    d->props = p.properties;
    d->scratch_alignment = limits.minAccelerationStructureScratchOffsetAlignment;
    d->max_instances = limits.maxInstanceCount;
    return true;
}

static int32_t open_device(Device *d) {
    char system[MAX_PATH + sizeof("\\vulkan-1.dll")];
    UINT len = GetSystemDirectoryA(system, MAX_PATH);
    if (!len || len >= MAX_PATH) return FLOKI_VK_UNAVAILABLE;
    memcpy(system + len, "\\vulkan-1.dll", sizeof("\\vulkan-1.dll"));
    d->loader = LoadLibraryA(system);
    if (!d->loader) return FLOKI_VK_UNAVAILABLE;
    PFN_vkGetInstanceProcAddr get = (PFN_vkGetInstanceProcAddr)GetProcAddress(d->loader, "vkGetInstanceProcAddr");
    if (!get) return FLOKI_VK_UNAVAILABLE;
    PFN_vkEnumerateInstanceVersion version = (PFN_vkEnumerateInstanceVersion)get(NULL, "vkEnumerateInstanceVersion");
    PFN_vkCreateInstance create = (PFN_vkCreateInstance)get(NULL, "vkCreateInstance");
    if (!version || !create || version(&d->loader_api) != VK_SUCCESS || d->loader_api < VK_API_VERSION_1_4)
        return FLOKI_VK_UNAVAILABLE;
    VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "floki-npr", .apiVersion = VK_API_VERSION_1_4};
    VkInstanceCreateInfo info = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app};
    VK_TRY(create(&info, NULL, &d->instance));
#define LOAD_I(name) d->name = (PFN_##name)get(d->instance, #name); if (!d->name) return FLOKI_VK_UNAVAILABLE;
    INSTANCE_PROCS(LOAD_I)
#undef LOAD_I
    uint32_t count;
    VK_TRY(d->vkEnumeratePhysicalDevices(d->instance, &count, NULL));
    VkPhysicalDevice *gpus = calloc(count, sizeof(*gpus));
    if (!gpus) return FLOKI_VK_UNAVAILABLE;
    if (d->vkEnumeratePhysicalDevices(d->instance, &count, gpus) == VK_SUCCESS) {
        for (uint32_t i = 0; i < count; ++i) if (select_gpu(d, gpus[i])) break;
    }
    free(gpus);
    if (!d->gpu) return FLOKI_VK_UNAVAILABLE;
#define LOAD_D(name) d->name = (PFN_##name)d->vkGetDeviceProcAddr(d->handle, #name); \
    if (!d->name) return FLOKI_VK_UNAVAILABLE;
    DEVICE_PROCS(LOAD_D)
#undef LOAD_D
    d->vkGetDeviceQueue(d->handle, d->family, 0, &d->queue);
    VkPhysicalDeviceMemoryProperties2 props = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2};
    d->vkGetPhysicalDeviceMemoryProperties2(d->gpu, &props);
    d->memory = props.memoryProperties;
    VkDeviceSize best = 0;
    for (uint32_t i = 0; i < d->memory.memoryHeapCount; ++i) {
        VkMemoryHeap heap = d->memory.memoryHeaps[i];
        if ((heap.flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) && heap.size > best) {
            best = heap.size;
            d->primary_heap = i;
        }
    }
    return best ? FLOKI_VK_OK : FLOKI_VK_UNAVAILABLE;
}

static void close_device(Device *d) {
    if (d->handle && d->vkDestroyDevice) d->vkDestroyDevice(d->handle, NULL);
    if (d->instance && d->vkDestroyInstance) d->vkDestroyInstance(d->instance, NULL);
    if (d->loader) FreeLibrary(d->loader);
}

// Match Budget.admits with subtraction after both bounds checks. Heap usage can
// lag behind a fresh allocation, so retain a lower bound from this handle too.
static FlokiVkInfo heap_info(Device *d, uint32_t heap) {
    VkPhysicalDeviceMemoryBudgetPropertiesEXT budget = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT};
    VkPhysicalDeviceMemoryProperties2 props = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2, .pNext = &budget};
    d->vkGetPhysicalDeviceMemoryProperties2(d->gpu, &props);
    uint64_t usage = budget.heapUsage[heap];
    FlokiVkInfo info = {.loader_api = d->loader_api, .device_api = d->props.apiVersion,
        .limit_bytes = budget.heapBudget[heap], .allocated_bytes = d->allocated[heap],
        .current_bytes = usage > d->allocated[heap] ? usage : d->allocated[heap],
        .reserve_bytes = budget.heapBudget[heap] / 20};
    memcpy(info.device, d->props.deviceName, sizeof(info.device));
    return info;
}

static bool admits(FlokiVkInfo b, VkDeviceSize extra) {
    if (b.current_bytes > b.limit_bytes) return false;
    uint64_t available = b.limit_bytes - b.current_bytes;
    return b.reserve_bytes <= available && extra <= available - b.reserve_bytes;
}

static void release_buffer(Device *d, Buffer *b) {
    if (b->mapped) d->vkUnmapMemory(d->handle, b->memory);
    if (b->handle) d->vkDestroyBuffer(d->handle, b->handle, NULL);
    if (b->memory) {
        d->vkFreeMemory(d->handle, b->memory, NULL);
        d->allocated[b->heap] -= b->allocation;
    }
    *b = (Buffer){0};
}

static uint32_t memory_type(Device *d, uint32_t bits, bool host) {
    VkMemoryPropertyFlags required = host ? VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
                                          : VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    uint32_t best = UINT32_MAX;
    for (uint32_t i = 0; i < d->memory.memoryTypeCount; ++i) {
        VkMemoryPropertyFlags f = d->memory.memoryTypes[i].propertyFlags;
        if (!(bits & (1u << i)) || (f & required) != required) continue;
        if (best == UINT32_MAX) best = i;
        if (!host || ((f & VK_MEMORY_PROPERTY_HOST_CACHED_BIT) && !(f & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)))
            return i;
    }
    return best;
}

// Buffers stay owned by the context, including partially allocated error paths.
static int32_t make_buffer(Device *d, Buffer *b, VkDeviceSize size, VkBufferUsageFlags usage, bool host) {
    if (b->size >= size && b->handle) return FLOKI_VK_OK;
    release_buffer(d, b);
    VkBufferCreateInfo info = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = size,
        .usage = usage, .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
    VK_TRY(d->vkCreateBuffer(d->handle, &info, NULL, &b->handle));
    VkMemoryRequirements req;
    d->vkGetBufferMemoryRequirements(d->handle, b->handle, &req);
    uint32_t type = memory_type(d, req.memoryTypeBits, host);
    if (type == UINT32_MAX) return FLOKI_VK_UNAVAILABLE;
    b->heap = d->memory.memoryTypes[type].heapIndex;
    if (!admits(heap_info(d, b->heap), req.size)) return FLOKI_VK_BUDGET;
    bool addressed = (usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT) != 0;
    VkMemoryAllocateFlagsInfo flags = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO,
        .flags = VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT};
    VkMemoryAllocateInfo alloc = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
        .pNext = addressed ? &flags : NULL, .allocationSize = req.size, .memoryTypeIndex = type};
    VK_TRY(d->vkAllocateMemory(d->handle, &alloc, NULL, &b->memory));
    b->allocation = req.size;
    d->allocated[b->heap] += req.size;
    VK_TRY(d->vkBindBufferMemory(d->handle, b->handle, b->memory, 0));
    if (addressed) {
        VkBufferDeviceAddressInfo query = {.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, .buffer = b->handle};
        b->address = d->vkGetBufferDeviceAddress(d->handle, &query);
        if (!b->address) return FLOKI_VK_DEVICE;
    }
    if (host) VK_TRY(d->vkMapMemory(d->handle, b->memory, 0, VK_WHOLE_SIZE, 0, &b->mapped));
    b->size = size;
    return FLOKI_VK_OK;
}
#endif
