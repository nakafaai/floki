# Source and ABI inventory

## What the repository ships

Floki's [workspace](../workspace.blood) pins Blood 0.0.25. The [lock](../package.lock) fixes the Git revision and content digest of four packages from this release. Each uses `source: .Blood` with an empty host capability grant.

| Package | Consumer | Contract |
| --- | --- | --- |
| `abi` | [Core](../pkg/core/package.blood), [Visibility](../pkg/visibility/package.blood), [Cloth XPBD](../pkg/cloth_xpbd/package.blood) and [GPU](../pkg/gpu/package.blood) | Derive declarations from the scalar records shared with native code. The standalone [visibility shaders](../pkg/visibility/shaders.blood) and [cloth XPBD shaders](../pkg/cloth_xpbd/shaders.blood) live in Pure Blood and add zero native files. |
| `timeline` | [Core](../pkg/core/clock.blood) | Convert between frame boundaries and nanoseconds with checked arithmetic. Preserve direct frame-to-sample conversions to avoid rounding twice. |
| `color` | [Renderer](../pkg/render/npr_pipeline.blood) | Decode sRGB samples to linear light while matching the shader breakpoint for floating-point inputs. |
| `verify` | [Clock tests](../pkg/verify/package.blood), [GPU tests](../pkg/gpu/dx_compute_properties_tests.blood) and [desktop tests](../pkg/desktop/package.blood) | Exercise clock arithmetic, FLIP group indexing, rounded buffer budgets and the desktop clock across arbitrary epoch offsets. Only test targets depend on this package. |

### Why some operations stay local

- **Image interchange.** The `image` package in Blood 0.0.25 introduces module cycles in the complete Blood dependency map. Its encoder can drop the alpha channel on opaque frames. The [PNG profile](../pkg/interop/README.md) keeps RGBA and uses bounded decompression from `std.compress.deflate`.
- **Geometry and timing.** The public [camera](../pkg/math/README.md) and rig calculations use `f64`. Substituting the single-precision vectors and curves in `math` and `motion` would change rounding. Scalar interpolation uses `std.f64`. Clock intervals include a zero numerator and sometimes require products wider than 128 bits. The [clock](../pkg/core/clock.blood) uses wide integer operations with a `std.bigint` fallback.
- **Rendering.** Replacing the authored noise and material equations with `noise` and `materials` would change the reference shading. The generic `gpu` contracts and the WGSL fragment front end in `shader` do not describe the current Slang compute bindings or native device lifetimes. A device session owns in-flight commands and readback. A general idle resource `pool` cannot decide when a fence has completed.
- **Data and tests.** The `audio` package requests filesystem access. The Floki mixer operates on memory and leaves file access to the CLI. The engine's graphs retain ordered inputs and scene identities beyond generic `graph` traversal. The `verify` library supports model testing. The checks in [Floki verify](../pkg/verify) measure framing, motion and media directly.

### Windows desktop host

The [desktop package](../pkg/desktop/package.blood) is a separate application root with filesystem, argument and standard stream access. It imports the [package verification API](../pkg/cli/desktop.blood) and the [GPU service](../pkg/gpu/desktop/calls.blood). The system loader uses fixed DLL names and the System32 search flag. The Win32 and D3D11 calls use the reviewed indirect-call grant. No additional C or C++ source, import library, third-party SDK or external shader file is required. Review the [in-memory shader source](../pkg/gpu/desktop/shader.blood) and the runtime bytecode hashes with the driver and display trace. These stages serve the desktop player only. Existing native adapter grants and parity obligations still apply.

The [desktop light](../pkg/gpu/desktop/lighting.blood) shares a single R32 typeless depth texture between a depth view and a shader view. The views are never bound together. The device creates the [samplers](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ns-d3d11-d3d11_sampler_desc) at slot 23. The context binds them at slot 10. The colour pass reads the depth texture through the existing shader-resource binding. The [mirror](../pkg/gpu/desktop/mirror.blood) unbinds its colour target before [GenerateMips](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11devicecontext-generatemips) at context slot 54. The RGBA16 float texture allows render-target and shader-resource use. It has no CPU mapping.

The [surface functions](../pkg/gpu/desktop/materials.blood) compile into the same two SM5 stages. A [windowless inspection](../pkg/gpu/desktop/readback.blood) uses the same device, pipeline and shaders. Its additional context call is [CopyResource](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11devicecontext-copyresource), slot 47 in the Win64 D3D11 context. Only an explicit inspection creates a staging texture with CPU read access. Check the [mapped row pitch](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ns-d3d11-d3d11_mapped_subresource) before consuming the rows.

The [optional WASAPI output](../pkg/gpu/desktop/audio.blood) resolves only `CoInitializeEx`, `CoUninitialize` and `CoCreateInstance` from the system copy of `ole32.dll`. The [typed calls](../pkg/gpu/desktop/audio_calls.blood) use the existing indirect-call grant. A thread owns its [COM initialization](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-coinitializeex), endpoint, client and render service for the entire session. Release them in reverse order. The [packet checks](../pkg/gpu/desktop/audio_tests.blood) cover CPU memory and rejection paths. Endpoint behavior and audible synchronization still require a device test.

### Vulkan compute calls

The [Vulkan compute executor](../pkg/gpu/vk_compute.blood) reuses the query device and its checked budgets. [Transfer commands](../pkg/gpu/vk_compute_commands.blood) use the existing indirect-call capability. The [reviewed identities](../pkg/gpu/vk_compute_artifact.blood) cover the Slang source, reflection bytes and complete SPIR-V module. Rebuild and compare all three whenever a generator or compiler changes. The device check and its comparison limits are in the [compute guide](vulkan-compute.md).

### Windows compute calls

The [DirectCompute queue](direct-compute.md) uses Blood COM bindings, the existing loader and the existing indirect-call grant. The [device module](../pkg/gpu/dx_compute_device.blood) adds typed calls for pipeline binding, root constants and predication. The [shader pins](../pkg/gpu/dx_compute_pins.blood) cover the emitted source, Slang reflection and DXIL. Validate offline and inspect final readbacks separately before adopting a changed program.

### Apple host calls

The [Apple diagnostic](apple-probe.md), [Metal queries](metal-query.md) and [Apple renderer](../pkg/gpu/apple_render.blood) use typed Objective-C messages (including `MTLDevice.name` and `NSString.UTF8String` for bounded 255-byte adapter-name copies), Core Foundation ownership, dispatch groups and VideoToolbox callbacks. The [manifest](../pkg/gpu/package.blood) names each selector, class and external symbol. The official `objc` package offers general object lifetimes, blocks and main-queue helpers. These services need typed Metal sends, selectors checked against the selected device, aggregate returns and C callbacks. Command completion uses a retained command and a dispatch group. The implementation uses no Objective-C blocks or runtime class registration.

Check the emitted arm64 signatures, SDK linkage and real device behavior separately. An offline source receipt does not authorize removal of the existing renderer.

## Licenses and native sources

The root grants a choice of [MIT](../LICENSE-MIT) or [Apache-2.0](../LICENSE-APACHE) for Floki code. A release must retain applicable upstream notices. The [NVENC ABI header](../pkg/gpu/win/floki_nvenc_abi.h) carries a separate copyright and permission notice.

Run the [source inventory](../pkg/cli/README.md#audit-source-types-and-package-grants) on each candidate tree. The [reviewed path and blob pairs](../pkg/cli/source_audit.blood) bound existing migration work. The process-capable build program is pinned separately from the native files. Deleting a native file also requires deleting its grant. A reviewed path never authorizes replacing its contents. Generated device binaries and private SDKs stay outside the source tree.

| Owner | Existing input | Technical role and removal test |
| --- | --- | --- |
| Core | [Scalar declarations](../pkg/core/ffi.blood) | Match field offset, alignment and array stride in every consumer. Preserve the native v1 layout while the [v2 codec](../pkg/core/frame_v2.blood) handles persisted records separately. |
| Windows GPU | [D3D12 host](../pkg/gpu/win/floki_d3d12.c), [NVENC declarations](../pkg/gpu/win/floki_nvenc_abi.h), [HLSL](../pkg/gpu/win/floki_shaders.hlsl) | Device creation, command submission, readback and hardware video sessions. Verify resource lifetime, input validation, rendered pixels and decoded output before switching callers. |
| Apple GPU | [Metal host](../pkg/gpu/mac/floki_metal.m) and [shared host data](../pkg/gpu/mac/floki_metal.h) | Apple object lifetimes, Metal queues, shared native structures and VideoToolbox callbacks. Validate asynchronous completion and cancellation on a supported Mac. |
| Vulkan GPU | [Library](../pkg/gpu/vulkan/floki_vk_rt.c), [exports](../pkg/gpu/vulkan/floki_vk_rt.h), [records](../pkg/gpu/vulkan/floki_vk_abi.h), [loader](../pkg/gpu/vulkan/vk_device.h), [geometry](../pkg/gpu/vulkan/vk_geometry.h) | Loader resolution, feature checks, acceleration structures and queue ownership. Compare hit, miss, depth, IDs, barriers, memory bounds and cleanup. |
| Vulkan tools | [Blood build program](../scripts/compile_slang.blood), [shader](../pkg/gpu/vulkan/floki_npr.slang), [hardware harness](../pkg/gpu/vulkan/vk_rt_selftest.c) | Compile the actual kernel and compare the emitted buffer layouts, driver bridge and independent readback. Validate each backend separately. |

The [Helio run record](helio.md) identifies four CLI-generated PNGs and their SHA-256 digests. The source inventory checks each exact path and Git blob as documentation. Changes require new render evidence and a review of the corresponding pin.

The two original Floki wordmarks for [dark](assets/floki-dark.svg) and [light](assets/floki-light.svg) backgrounds use vector paths and local gradients. They contain no fonts, embedded images, scripts or external resources. Check each theme at small sizes and review both the XML and the corresponding blob pin when editing the artwork.

The three film study stills ([Spindrift](assets/spindrift.png), [Cinder](assets/cinder.png), and [Patina](assets/patina.png)) are Windows DXR frames produced by the [film study pipeline](film-studies.md). Each PNG has an exact path and Git blob pin in the source inventory; updates require fresh render evidence and pin review.

The [paired VideoToolbox encoder](videotoolbox.md) uses Core Video, Core Media and VideoToolbox. Metal writes one shared BGRA IOSurface from a renderer-owned GPU image for paired encoding. The independent camera path uploads NV12 planes. The [typed service](../pkg/gpu/apple_encode_abi.blood) declares 48 framework symbols and seven selectors in the reviewed GPU manifest. The existing callback grant covers the completion entry. Verify framework linkage, callback retention, color and full decoding on an authorized Apple silicon device.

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

## Compare a replacement

Produce a [comparison plan](../pkg/cli/README.md#compare-adapter-evidence) before modifying the source grants. The [plan](../pkg/cli/parity_plan.blood) lists the Git blobs and the device coverage needed for each. The Windows host uses the Apple header. Both hosts embed the same shader. The Windows Vulkan path resolves eleven exports at runtime. The two additional exports, `floki_vk_info` and `floki_vk_center`, are diagnostics on the standalone library. A build using the Windows host still needs its encoder declarations even when testing Vulkan.

| Target | Observations | What the run must establish |
| --- | ---: | --- |
| Vulkan | 41 | Sixteen host calls, thirteen library exports, ten common controls, missing loader and rejection of video on this backend. |
| D3D12 | 33 | Sixteen host calls, ten common controls, five video cases, balanced COM ownership and failed HRESULT handling. |
| Metal | 33 | Sixteen host calls, ten common controls, five video cases, callback execution on another thread and balanced object lifetimes. |

1. Keep the full UTF-8 output of `git ls-tree` byte for byte. Preserve line endings when transferring it between machines. The plan digest covers the compact Blood JSON encoding of the plan, including the listing digest, ordered source grants and cases. Use the printed digest directly.
2. Run the existing binary and a distinct replacement build from the same reviewed inputs. Capture device identity, driver, runtime, toolchain, build flags, compiler output and relevant validation messages. Keep the fixed environment separate from the binary and the selected implementation.
3. For each host and library entry exercise its return value, writes and failure contract. The common controls cover a clean build, layout, stale handles, overflow, memory bounds, device loss, barrier order, hit and miss, then separate decoded wide and portrait sequences. For video exercise H.264 and HEVC, drain two different streams, fail one session and cancel with work outstanding.
4. Define the expected observations with the reviewer before testing. Include the case name in each input envelope. Capture ordered frame identities, timestamps, plane layout, decoded pixels and terminal status where applicable. Keep the raw traces for review. Normalize volatile handles and timestamps by a fixed rule agreed up front. Never replace a measured result with a success flag. A different normalized digest blocks this exact comparison. Assess visual quality and performance separately.
5. Freeze the reviewed reference book. Compare the candidate against that book using the independently recorded SHA-256. A successful comparison still leaves all twelve sources in the pre-removal inventory.

Both books use [the same JSON records](../pkg/cli/parity_check.blood). Use the exact target and case order in the plan. Digests are lowercase SHA-256 values.

| Record | Fields |
| --- | --- |
| Book | `version` is 1. Set `role` to `reference` or `candidate`. Include `plan_sha256` and the three `runs` (or one named run when checking a single host with `--backend`). |
| Run | `backend`, `device_sha256`, `environment_sha256`, `binary_sha256` and `observations`. Both sides must agree on device and environment. |
| Observation | `name`, `input_sha256`, `result_sha256`, `trace_sha256`. Inputs are unique per target. Include the role, backend and case in the trace envelope. Each trace must be unique across both books. |

A single-backend check (`--backend vulkan`, `d3d12` or `metal`) verifies one host's observations under the same full 107-case `plan_sha256` and reports `complete_plan: false`. Retiring the twelve native sources still requires the complete 107-case comparison across all three backends.

This check compares recorded identities. It cannot authenticate their producer, recover missing raw data or establish that a run used hardware. Independently examine the retained traces and source changes. After an approved change, build the new tree from scratch, rerun the device tests and inspect `audit-source` on the new commit. Require `only_blood_sources` before declaring the migration complete.

## Release review

Inspect the exact commit, compiler and standard library, locked packages, generated binaries, device libraries, assets and license notices together. Keep the source audit, file provenance and device evidence separate. A clean file inventory alone cannot establish the origin of an asset, the behavior of a driver or the rights to redistribute a vendor SDK.
