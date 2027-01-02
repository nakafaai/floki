# Vulkan inline ray queries

Use the [Blood generator](../pkg/gpu/vk/query/artifact.blood) to compile and inspect a compute shader offline. The separate [Windows x64 dispatcher](../pkg/gpu/vk/query/execute.blood) builds acceleration structures, runs a bounded batch and checks every returned row against a [CPU intersection reference](../pkg/gpu/vk/query/reference.blood). The [scene bridge](../pkg/render/scene_v2/query.blood) compares those measurements with the rasterizer and picker.

The offline path needs no graphics device. A successful build, CPU callback test or shader receipt does not establish hardware parity. The existing image renderer, ABI 1 and native drivers are unchanged.

## Emit and verify offline

Build the [CLI](../pkg/cli/README.md) with Blood 0.0.30 and the locked dependencies. Start PowerShell 7 in a fresh directory with `floki` and `slangc` available. The [query plan](../pkg/cli/ray/files.blood) uses precise floating point, row-major layout, SPIR-V 1.6, the ray query capability and downstream validation.

```powershell
$plan = floki shader-plan query spirv | ConvertFrom-Json
if ($LASTEXITCODE -ne 0) { throw "Cannot prepare query" }
Set-Content -LiteralPath $plan.input -Value $plan.source -Encoding utf8NoBOM -NoNewline
$arguments = $plan.arguments
slangc @arguments
if ($LASTEXITCODE -ne 0) { throw "Slang compilation failed" }
floki shader-audit query spirv .
if ($LASTEXITCODE -ne 0) { throw "Query audit failed" }
```

For a custom host, call `floki_gpu.emit_vk_query()?`. Write the source verbatim to `plan.input` and pass `plan.arguments` directly to Slang. Read the original source, reflection and module with limits of 4 KiB, 1 MiB and 4 KiB respectively. Call `floki_gpu.inspect_vk_query(source, reflection, code)?` with these byte slices. Its receipt records the target, three BLAKE3 digests and artifact length.

The [reflection checker](../pkg/gpu/vk/query/reflection.blood) requires one compute entry, group size 8 by 8 by 1, three matching resource lists, correct descriptor indices and set, used flags, access direction and 16-byte `uint4` rows. It rejects duplicate JSON keys. The full inspector also compares the source to fresh graph output and pins the exact reflection and SPIR-V. A reserialized reflection file needs a fresh review even if the layout is unchanged. Never use a receipt alone as dispatch authority.

These SHA-256 values identify the reviewed Windows Slang 2026.24.2 build. Preserve compiler diagnostics with each independent rebuild.

| File | Bytes | SHA-256 |
| --- | ---: | --- |
| `slangc.exe` | 302,592 | `c5731f3f70a4fb75e1dce5962ab5931ff2f848b9c085d6849f898518b39e206c` |
| `query.slang` | 1,328 | `ded2f93f644c7d6f0dda8e651443826dc5ec1630df752a86f0c794ff5d994f78` |
| `query.spirv.json` | 6,950 | `a39c8fc71793f7fca0a4cfc9d817e61933f2344675e4ce1537226ea1069c9d67` |
| `query.spirv` | 2,884 | `4f404c26e2c29233f7d5aabfa4cbda8b8c121326a3747d0c412ed8a7b443bae9` |

For an independent listing, emit `spirv-asm` to a separate path. Check `RayQueryKHR`, `flokiCompute`, set zero, the read-only input, the traversal loop and the two result stores. The committed identity instruction must read `InstanceCustomIndexKHR`. Rebuild and review both outputs before changing a pin.

## Hit and binding contract

Each [query frame](../pkg/gpu/vk/query/scene.blood) has one non-indexed triangle mesh, one or more placements and a ray list. The [shader](../pkg/gpu/vk/query/shader.blood) forces opacity and runs traversal to completion. The first accepted candidate need not be the closest triangle.

| Set 0 slot | Resource | Content |
| ---: | --- | --- |
| 0 | Acceleration structure | Top-level structure for the current placements |
| 1 | Read-only storage | Three 16-byte rows per ray. Origin XYZ and near, direction XYZ and far, then mask, stamp, ray count and zero |
| 2 | Writable storage | Two 16-byte rows per result. Hit flag, custom instance ID, primitive index and geometry index, then ray parameter, two barycentrics and stamp |

Floating values travel as their IEEE 754 bits. The [host](../pkg/gpu/vk/query/io.blood) clears the result buffer and expects `1 + (frame_index << 20) + ray_index` in every final word, including misses. A miss has seven zero words before the stamp. For hits, geometry is zero and the primitive is a zero-based triangle index. Custom ID zero is valid. The hit flag distinguishes it from a miss.

Each instance uses an invertible row-major 3 by 4 transform acting on a column vector. The packed 64-byte record has the 12 floats at byte 0, the unique 24-bit ID at 48, the inclusion mask at 51, a zero offset and flags word at 52 and the 64-bit bottom-level address at 56. Pass an instance only when its mask overlaps the ray mask. For a backend that consumes four packed columns of three floats, use `instance.packed_columns()`. For one reporting a zero-based placement ordinal, convert once with `frame.hit_from_index(row)?` before comparison. Vulkan already returns the custom ID.

The ray parameter measures distance only for a unit direction. The graph clamps the near bound to 0.0001. The CPU reference includes both endpoints and takes the first equal-distance triangle in input order. Physical traversal can make different choices on a tie. Avoid exact interval endpoints and coincident geometry in hardware calibration. For triangle corners A, B and C, the weights are `(1 - u - v, u, v)`. Compare identities exactly, barycentrics within 0.00001 and parameter error within `0.00001 * max(1, expected)`. Invalid values fail even when both rows contain the same invalid data.

## Compare a scene

Use `scene.queries(view, pixels)?` for sparse absolute top-left pixel coordinates. To check a complete crop, use `scene.query_tile(tile)?` with the raster tile for the same exposure. It checks row-major order, the camera, stable hit identities and the original center-ray result before returning a plan.

- Submit `plan.frames()` in order. Each covered draw has one identity placement because the vertices are already in world space. Fully discarded draws and individual cutouts leave gaps in the original one-based identifiers. Resolve a covered primitive with `scene.identify(plan.slot(frame_index, hit.primitive)?)?`. Retain the same immutable scene.
- The picker and rasterizer own shared edges by the top-left rule. Within one single-precision unit of an edge in barycentric space, the [sampling code](../pkg/render/scene_v2/query_edges.blood) preserves the side of the original center. At an exact edge it applies the top-left rule. It intersects the allowable screen directions across visible triangles and caps the shift at `width / 4194304` pixels horizontally and `height / 4194304` vertically. Inspect `plan.offsets()` for the actual fractional film positions. The original center remains the comparison target. If the packed rays cannot reproduce its nearest identity and value tolerances, planning returns `scene_v2.query_precision`.
- Collect one vector of actual hits per frame. Call `plan.verify(rows.view_of())?` to check every draw, including occluded surfaces, then reduce the measured rows to one nearest global slot per ray. Equal measured distances choose the lower slot. Never replace a measured row with its expected value.
- Covered glass remains pickable. This checks first-surface identity, distance and barycentrics. It does not evaluate transmission, shading, history or image quality.

The bridge permits 1 to 65,536 samples, up to 256 draws, at most 262,144 draw-sample pairs and 16,777,216 facet-sample pairs. An empty covered scene or a near plane below the shader minimum is unsupported.

## Explicit device dispatch

The [CLI diagnostic](../pkg/cli/ray/command.blood) accepts `floki device-query vulkan DIRECTORY --enable-hardware INDEX`. Supply the verified build directory and the zero-based Vulkan adapter ordinal. It tests the four calibration frames and returns the shader receipt and full query report in one JSON object. The index must be below 256.

Use a disposable process on Windows x64 only with explicit permission for a specific adapter. `QueryOptions {}` returns `Driver { error: Disabled }` before reading inputs or loading a DLL. The host can call `options.validate()?` before opening files. A separately authorized path must supply `allow_hardware: true` and `adapter_index: .Some(ordinal)`. An absent, unavailable or unsuitable ordinal cannot silently select another device. The default fence timeout is five seconds and the permitted range is 1 through 60,000,000,000 nanoseconds.

```blood
provide { std.Unsafe } {
    provide { floki_gpu.vk_probe.Loader, floki_gpu.vk_probe.Calls, floki_gpu.vk_probe.QueryCalls } {
        let result = try floki_gpu.vk_probe.query(options, frames.view_of(), source, reflection, code)
        // Handle Pending by exiting this disposable process immediately.
    }
}
```

Open both `provide` blocks in the host entry point or a test. A helper requests all four services with `needs`. The dispatcher checks the three artifacts again, samples memory pressure and releases the batch before publishing a result. A hit mismatch returns the frame and ray indices. A successful `QueryReport` supports `std.json.encode(report)` and includes the adapter, module digest, allocations and measured frames. A `Pending` error means retirement was unproven. Exit the process immediately. The submission, device and loader must stay alive until process exit. Never retry in that process.

### Limits, synchronization and recovery

The [device selector](../pkg/gpu/vk/query/device.blood) requires a variant-zero Vulkan 1.4 loader, a discrete 1.4 adapter and a compute queue. The required extensions are `VK_KHR_acceleration_structure`, `VK_KHR_ray_query`, `VK_KHR_deferred_host_operations` and `VK_EXT_memory_budget`. The query enables push descriptors, buffer device addresses, acceleration structures and ray queries. RGB32F acceleration geometry, descriptor counts, geometry limits and scratch alignment must be supported.

The batch accepts 1 to 256 frames. A frame contains 1 to 1,048,576 triangles, 1 to 65,536 instances and 1 to 1,048,576 rays. Limit the entire batch to 4,194,304 rays and 16,777,216 ray-instance-triangle intersections for the independent CPU comparison.

The [builder](../pkg/gpu/vk/query/as.blood) sizes each distinct shape, reserves the larger of build and update scratch and pads for alignment. The first frame rebuilds both levels. Change the topology token for a connectivity or primitive identity edit even if counts are unchanged. Changing the token, vertex count or instance count rebuilds both levels. Vertex-only edits refit both. Unchanged geometry reuses the bottom level and updates placements.

The [memory planner](../pkg/gpu/vk/query/memory.blood) creates seven buffers and reserves their actual requirements before allocating device memory. Both acceleration structures and scratch use device-local memory. Vertices, instances, rays and results require coherent host-visible storage. Overlapping ranges, invalid addresses and unusable mappings fail before upload.

For each heap, take the lower of budget and size. Reserve the larger of 256 MiB or one tenth of that value, then clamp the remaining ceiling to `heap_cap`. Subtract usage and outstanding commitments without wrapping. A 10,240 MiB budget with 1,536 MiB used leaves 7,680 MiB when uncapped. Before the first submission and after every fence, charge the larger of newly reported usage or initial usage plus the batch allocations. Any excess aborts the entire batch.

One queue, command buffer and fence are active at a time. Barriers order host uploads, in-place builds, scratch reuse, traversal and host readback. The [pipeline](../pkg/gpu/vk/query/pipeline.blood) pushes exact buffer ranges and dispatches `ceil(ray_count / 64)` groups along X. Each group has 64 lanes. A final partial group discards excess lanes before addressing a ray. A failed wait rejects the batch even if a subsequent status check reports completion. Device loss allows teardown. Recreate the batch from CPU inputs in a new process after recovery.

### ABI and dynamic dispatch

The [GPU manifest](../pkg/gpu/package.blood) already covers the six Win32 imports, `kernel32` and typed `@indirect` calls used by the [loader probe](vulkan-probe.md). The query shares its 20 dynamic lookups and adds the [36 commands below](../pkg/gpu/vk/query/dispatch.blood). All addresses belong to a live instance or device. The native renderer facade is outside this path. The stable 4 KiB host block holds nested records and aligned shader words only during synchronous calls.

| Scope | Additional resolved names |
| --- | --- |
| Instance | `vkEnumerateDeviceExtensionProperties`, `vkGetPhysicalDeviceFeatures2`, `vkGetPhysicalDeviceProperties2`, `vkGetPhysicalDeviceFormatProperties`, `vkGetPhysicalDeviceMemoryProperties2` |
| Buffers | `vkCreateBuffer`, `vkGetBufferMemoryRequirements`, `vkBindBufferMemory`, `vkDestroyBuffer`, `vkGetBufferDeviceAddress`, `vkMapMemory`, `vkUnmapMemory` |
| Acceleration | `vkGetAccelerationStructureBuildSizesKHR`, `vkCreateAccelerationStructureKHR`, `vkDestroyAccelerationStructureKHR`, `vkGetAccelerationStructureDeviceAddressKHR`, `vkCmdBuildAccelerationStructuresKHR` |
| Recording | `vkCreateCommandPool`, `vkAllocateCommandBuffers`, `vkResetCommandPool`, `vkDestroyCommandPool`, `vkBeginCommandBuffer`, `vkEndCommandBuffer`, `vkResetFences`, `vkCmdPipelineBarrier` |
| Pipeline | `vkCreateShaderModule`, `vkDestroyShaderModule`, `vkCreateDescriptorSetLayout`, `vkDestroyDescriptorSetLayout`, `vkCreatePipelineLayout`, `vkDestroyPipelineLayout`, `vkCreateComputePipelines`, `vkDestroyPipeline` |
| Dispatch | `vkCmdBindPipeline`, `vkCmdPushDescriptorSet`, `vkCmdDispatch` |

Compare [the records](../pkg/gpu/vk/query/abi.blood) with [Vulkan-Headers 1.4.357](https://github.com/KhronosGroup/Vulkan-Headers/blob/e3b1eec08173d6b825cd3ac88c885a63b621504a/include/vulkan/vulkan_core.h) using the [header-only layout check](vulkan-probe.md#win64-layout-checks). The geometry union starts at byte 24 and flags at 88. The build descriptor carries source and destination at 32 and 40, a geometry pointer at 56 and scratch at 72. Its range parameter is an array of pointers. Each descriptor write is 64 bytes, with binding at 24, type at 36 and buffer info at 48.

## Test boundaries

After fetching the locked dependencies, select only the CPU files. Native callbacks use local memory and typed Blood function pointers. The deliberately empty tagged rows in the callback tests must fail the physical hit comparison.

```powershell
$env:BLOOD_NO_VERDICT_CACHE = "1"
$tests = Get-ChildItem pkg/gpu/vk_query*_tests.blood | ForEach-Object { "pkg/gpu/" + $_.Name }
$tests += "pkg/render/scene_v2/query_tests.blood"
blood --frozen test @tests --engine native
```

For a separately authorized device check, use `floki_gpu.vk_probe.query_calibration()`. A one-byte heap cap must reject the batch before any device-memory allocation. With the normal budget, require four reports in order `Rebuild`, `Transform`, `Refit`, `Rebuild`, with 11 measurements each.

| Frame | Independent control |
| ---: | --- |
| 0 | Ray 0 hits ID 17 at parameter 2 with barycentrics 0.125 and 0.25. Ray 2 sees ID 11259375 at 5. Ray 6 reports primitive 1. Ray 9 clips the nearer instance. |
| 1 | The placement changes. Ray 0 sees ID 11259375, ray 1 misses and ray 7 hits at 2. |
| 2 | Deformation moves ray 7 to 2.5. Ray 8 still misses. |
| 3 | A third triangle changes ray 8 to a hit on primitive 2. |

Record the adapter and driver IDs, build revision, compiler and artifacts, all allocations and frame results, validation and synchronization diagnostics, and a second independent replay. Verify lost-device recovery separately on an authorized fault-injection setup. These device checks remain outstanding until measured.
