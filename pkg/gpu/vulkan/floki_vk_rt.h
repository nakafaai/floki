#ifndef FLOKI_VK_RT_H
#define FLOKI_VK_RT_H

#include <stddef.h>
#include "floki_vk_abi.h"

#if defined(FLOKI_VK_BUILD_DLL)
#define FLOKI_VK_API __declspec(dllexport)
#elif defined(FLOKI_VK_USE_DLL)
#define FLOKI_VK_API __declspec(dllimport)
#else
#define FLOKI_VK_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

enum {
    FLOKI_VK_OK = 0,
    FLOKI_VK_INVALID = -1,
    FLOKI_VK_UNAVAILABLE = -2,
    FLOKI_VK_BUDGET = -3,
    FLOKI_VK_DEVICE = -4,
    FLOKI_VK_NO_FRAME = -5,
    FLOKI_VK_BUFFER_SMALL = -6
};

typedef struct {
    char device[256];
    uint32_t loader_api, device_api;
    uint64_t limit_bytes, current_bytes, reserve_bytes, allocated_bytes;
} FlokiVkInfo;

// Diagnostic values from the actual first pass at (width / 2, height / 2).
typedef struct {
    float depth_m;
    uint32_t object_id, blocked_samples, ao_hits;
} FlokiVkCenter;

// One owner per handle. Calls on different handles are independent. Creation
// returns 0 on failure. All status codes are 0 on success and negative on error.
FLOKI_VK_API uint64_t floki_vk_create(uint32_t width, uint32_t height);
FLOKI_VK_API int32_t floki_vk_submit(uint64_t handle, const FramePacket *packet,
                                     const InstanceRecord *instances, size_t count);
FLOKI_VK_API int32_t floki_vk_submit_scene(uint64_t handle, const FramePacket *packet,
    const InstanceRecord *instances, size_t count, const SceneParams *scene,
    const Surface *surfaces, size_t surface_count);
FLOKI_VK_API int32_t floki_vk_submit_lit(uint64_t handle, const FramePacket *packet,
    const InstanceRecord *instances, size_t count, const SceneParams *scene,
    const Surface *surfaces, size_t surface_count, const GpuLightRecord *lights, size_t light_count);

// Submit copies its inputs. Finish waits for the outstanding frame. Readback
// also finishes and writes tightly packed, top-left RGBA8 to caller storage.
FLOKI_VK_API int32_t floki_vk_readback_rgba(uint64_t handle, uint8_t *dst, size_t bytes);
FLOKI_VK_API int32_t floki_vk_finish(uint64_t handle);
FLOKI_VK_API void floki_vk_destroy(uint64_t handle);
FLOKI_VK_API uint64_t floki_vk_vram_usage_bytes(uint64_t handle);
FLOKI_VK_API uint64_t floki_vk_vram_budget_bytes(uint64_t handle);
FLOKI_VK_API uint64_t floki_vk_dedicated_bytes(uint64_t handle);
// Returns the UTF-8 byte count, without a terminating zero, or a negative status.
FLOKI_VK_API int32_t floki_vk_adapter_name(uint64_t handle, uint8_t *dst, size_t capacity);
FLOKI_VK_API int32_t floki_vk_info(uint64_t handle, FlokiVkInfo *result);
FLOKI_VK_API int32_t floki_vk_center(uint64_t handle, FlokiVkCenter *result);

#ifdef __cplusplus
}
#endif
#endif
