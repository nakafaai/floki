# Source and ABI inventory

## What the repository ships

Floki's [workspace](../workspace.blood) pins Blood 0.0.24. The [lock](../package.lock) selects `pkg/abi` from the same release tag and records its commit and content hash. [Core](../pkg/core/package.blood) grants this dependency no host capabilities. The [source audit](../pkg/cli/source_audit.blood) checks the workspace, core manifest and lock as three separate Git objects.

The root grants a choice of [MIT](../LICENSE-MIT) or [Apache-2.0](../LICENSE-APACHE) for Floki code. A release must retain applicable upstream notices. The [NVENC ABI header](../pkg/gpu/win/floki_nvenc_abi.h) carries a separate copyright and permission notice.

Run the [source inventory](../pkg/cli/README.md#audit-source-types-and-package-grants) on each candidate tree. The [reviewed path and blob pairs](../pkg/cli/source_audit.blood) bound existing migration work. Deleting a legacy file also requires deleting its grant. A reviewed path never authorizes replacing its contents. Generated device binaries and private SDKs stay outside the source tree.

| Owner | Existing input | Technical role and removal test |
| --- | --- | --- |
| Core | [Scalar declarations](../pkg/core/ffi.blood) | Match field offset, alignment and array stride in every consumer. Preserve the native v1 layout while the [v2 codec](../pkg/core/frame_v2.blood) handles persisted records separately. |
| Windows GPU | [D3D12 host](../pkg/gpu/win/floki_d3d12.c), [NVENC declarations](../pkg/gpu/win/floki_nvenc_abi.h), [HLSL](../pkg/gpu/win/floki_shaders.hlsl) | Device creation, command submission, readback and hardware video sessions. Verify resource lifetime, input validation, rendered pixels and decoded output before switching callers. |
| Apple GPU | [Metal host](../pkg/gpu/mac/floki_metal.m) and [shared host data](../pkg/gpu/mac/floki_metal.h) | Apple object lifetimes, Metal queues, shared native structures and VideoToolbox callbacks. Validate asynchronous completion and cancellation on a supported Mac. |
| Vulkan GPU | [Library](../pkg/gpu/vulkan/floki_vk_rt.c), [exports](../pkg/gpu/vulkan/floki_vk_rt.h), [records](../pkg/gpu/vulkan/floki_vk_abi.h), [loader](../pkg/gpu/vulkan/vk_device.h), [geometry](../pkg/gpu/vulkan/vk_geometry.h) | Loader resolution, feature checks, acceleration structures and queue ownership. Compare hit, miss, depth, IDs, barriers, memory bounds and cleanup. |
| Vulkan tools | [Build](../pkg/gpu/vulkan/compile_slang.ts), [shader](../pkg/gpu/vulkan/floki_npr.slang), [hardware harness](../pkg/gpu/vulkan/vk_rt_selftest.c) | Compile the actual kernel and compare the emitted buffer layouts, driver bridge and independent readback. Validate each backend separately. |

## Native v1 entry points

These are the exported boundaries used by the [Blood service](../pkg/gpu/driver.blood) and the [optional Vulkan library](../pkg/gpu/vulkan/floki_vk_rt.h). The table covers the host contract, including diagnostic exports. OS and vendor calls inside each adapter are reviewed with that adapter.

| Host symbols | Reason |
| --- | --- |
| `floki_gpu_create`, `floki_gpu_destroy`, `floki_vk_create`, `floki_vk_destroy` | Acquire and retire device-owned allocations. Preserve the invalid-handle convention and reject stale use. |
| `floki_gpu_submit`, `floki_gpu_submit_scene`, `floki_gpu_submit_lit`, `floki_vk_submit`, `floki_vk_submit_scene`, `floki_vk_submit_lit` | Pass the versioned frame and scalar instance, surface and light data to the selected device implementation. |
| `floki_gpu_finish`, `floki_gpu_readback_rgba`, `floki_vk_finish`, `floki_vk_readback_rgba` | Establish completion and copy tightly packed device output into a checked destination. |
| `floki_gpu_vram_usage_bytes`, `floki_gpu_vram_budget_bytes`, `floki_gpu_dedicated_bytes`, `floki_vk_vram_usage_bytes`, `floki_vk_vram_budget_bytes`, `floki_vk_dedicated_bytes` | Inspect live memory accounting, limits and physical memory for allocation decisions. |
| `floki_gpu_adapter_name`, `floki_vk_adapter_name`, `floki_vk_info`, `floki_vk_center` | Identify the active adapter, query heap information and inspect the centre pixel for device diagnostics. |
| `floki_gpu_nvenc_open`, `floki_gpu_encoder_engines`, `floki_gpu_nvenc_encode`, `floki_gpu_encode_pair`, `floki_gpu_nvenc_close` | Open, inspect, submit and drain hardware compression sessions. The historical API names also cover the Apple host. Confirm actual hardware use with a device test. |

## Release review

Inspect the exact commit, compiler and standard library, locked packages, generated binaries, device libraries, assets and license notices together. Keep the source audit, file provenance and device evidence separate. A clean file inventory alone cannot establish the origin of an asset, the behavior of a driver or the rights to redistribute a vendor SDK.
