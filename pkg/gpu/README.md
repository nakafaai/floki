# GPU programs and devices

The [report checks](encode_receipt.blood) bind each completed pair to its request before [MOV packaging](../../docs/mux.md#consume-a-paired-encoder-report). Preserve the diagnostic metadata separately from the compressed payload.

The [GPU manifest](package.blood) uses the Blood `abi` package to derive HLSL declarations for the scalar scene, surface and light records. The [active driver](driver.blood) handles device sessions. The [optional Vulkan backend](vulkan/README.md) has its own build and runtime requirements. The APIs below generate new programs offline. Device execution requires a separate integration test.

## Present a desktop frame

For private image inspection, [the offscreen player](../desktop/README.md#inspect-the-renderer-without-a-window) uses the same hardware pipeline with a single-sample RGBA8 target. The [staging path](desktop/readback.blood) ends the event query after the texture copy. Row pitch is measured in bytes and may exceed the active row width. This path has no swap chain or presentation counters.

The [layout and input tests](desktop/input_tests.blood) and [padded row checks](desktop/readback_tests.blood) run without a graphics device. Tests that link the Windows loader run only on Windows, including refusals that return before loading a library.

The [session entry](desktop/session.blood) and each direct [loader call](desktop/window.blood) guard the Windows target. To inspect the Linux fallback, set `IR_OUT` to a fresh directory outside the checkout and compile the desktop entry to LLVM IR.

```text
blood --frozen build floki_desktop.main --emit ir --target x86_64-unknown-linux-gnu -o IR_OUT
```

Check each emitted module for the Linux target and the absence of imports for `LoadLibraryExW`, `GetProcAddress` and `FreeLibrary`. The output can still contain diagnostic strings and the Blood functions that reject unsupported targets. This check covers code generation only.

The [desktop constant buffer](desktop/abi.blood) holds 192 oriented instances and the 36 corners of a single bound mesh. The 64-byte instance carries the center, squared bounding radius, half extents, upper height, XYZW rotation and material. Use the same rotation for drawing and inverse ray transforms. Conservative bounds reject distant rays before testing individual box faces. The [packet tests](../render/tide_desktop_tests.blood) compare each corner, normal and bound with the scene.

Use [DesktopWorks](desktop/works.blood) to assemble up to 4,096 boxes, closed cylinders and hollow sleeves on 32 moving mounts. Cylinders use local Z for the spindle axis. Each mount has an independent [bounding volume hierarchy](desktop/works_tree.blood) in its local frame. A pose update preserves the compiled parts and the order of the hierarchy. The [compiler tests](desktop/works_tests.blood) exercise the capacity limit, malformed parts, subtree bounds, visibility resets and pose updates without heap allocations.

Each device keeps the [content digest](desktop/works_cache.blood) of its last successful part upload. The draw maps that buffer only if the part or tree bytes change. Rotation, translation, cable length and visibility travel in the constant buffer. The world bounds of each mount let rays reject a whole assembly before reading the tree. [Reuse tests](desktop/works_cache_tests.blood) check pose changes, invalidation and scaled bounds.

The [sun pass](desktop/lighting.blood) rasterizes the active parts into a 4096 × 3072 depth texture with no colour target. Its 96 × 72 m coverage stays fixed as the camera moves. The [shadow filter](desktop/shadows.blood) projects depth comparisons onto the receiving plane. A five-point search estimates separation from the blocker and sets the radius of the comparison taps, following [percentage-closer soft shadows](https://developer.download.nvidia.com/shaderlibrary/docs/shadow_PCSS.pdf). Very thin occluders and contact gaps below the 23.44 mm texel size can disappear. The [projection tests](desktop/lighting_tests.blood) check route coverage, memory layout and sampler settings.

The [typed D3D11 buffer](desktop/works_upload.blood) holds five float4 rows per part and two per tree node. The same [shader resource view](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ns-d3d11-d3d11_shader_resource_view_desc) feeds both stages. The [vertex stage](desktop/turning.blood) constructs 24 sectors around a solid spindle or 48 around a hollow sleeve, including its bore and end faces. The sun, reflection and eye passes use the same triangles. The [contact queries](desktop/works_contact.blood) use circular profiles at those radii, including the bore. A replaced hull contributes to none of these passes.

The [contact index](desktop/groups.blood) reserves 24 groups of eight rows. It sorts row indices by depth and horizontal position while preserving draw order for equal centers. Each group holds the union of its oriented bounds with a small allowance for single precision. The pixel shader skips groups outside the reach of surface shading or spray. A partial group reads only its occupied rows. The [index tests](desktop/groups_tests.blood) check capacity, rotation, duplicate positions and the allocation budget for a full packet.

The pixel stage takes world-position derivatives before branching between solid surfaces and [water](desktop/coast.blood). The [material functions](desktop/materials.blood) resolve the projected footprint on both axes of each face. This lets steel treads, chips in the masonry and small highlights fade independently. Nearby box, cylinder and sleeve profiles contribute contact shading. Empty bores remain open to rays.

Clouds, corrosion and stone sample a shared [integer lattice](desktop/lattice.blood). Each corner uses a [PCG permutation](https://jcgt.org/published/0009/03/02/paper.pdf) before interpolation. Keeping fractional weights separate from cell addresses avoids a rounding step that can select a different row at a slice boundary. Inspect the open sky above the raised bridge at 24 seconds and the upper right at 90.75 seconds for dotted curves.

The [reflection pass](desktop/mirror.blood) mirrors the camera across mean water level and clips submerged faces. At 1920 × 1080 it writes linear RGB and distance to a 960 × 540 float texture. The [water lookup](desktop/reflections.blood) displaces the reflected ray over the remaining distance to a surface. It samples progressively coarser mip levels as the angular footprint broadens. A wider frustum leaves room for waves to bend the reflection. Near its outer edge the shader blends into sky lighting. The plane approximates wave reflections and cannot reveal geometry hidden from the mirrored eye. The [resize tests](desktop/mirror_tests.blood) cover one-pixel, odd and maximum dimensions.

The [sky](desktop/atmosphere.blood) samples a drifting three-dimensional field on the viewing sphere. The [headlands](desktop/headlands.blood) share a bounded height search between the player and the reflected eye. The bounding volume extends from -7 m to 29 m and contains the submerged shelf. Near the cliff, the water samples its depth and horizontal gradient. Four filtered bands of wind chop perturb the reflection independently of the gauge. The same relief test clips the wet faces of the piers. The foam pass checks the height and distance of nearby solids, including moving paddles, before applying a crest and wash pattern.

Each machined part carries linear colour, roughness, metalness and a stable variation seed. The mill deck maps grain, water stains and fastener marks to each board's local axes. Geometry defines the gaps between boards.

The [wear model](desktop/wear.blood) samples the local solid to keep paint chips and corrosion attached to moving parts. It measures distance to a cap or bore before changing roughness at the rim. The [gauge shader](desktop/dial.blood) draws the calibrated scale and pointer inside the physical bezel.

The [Tide Tower host](../desktop/README.md) uses a dedicated [Win64 session](desktop/session.blood). The [hardware pipeline](desktop/device.blood) selects a DXGI hardware adapter, compiles the [two fixed stages](desktop/shader.blood) and submits the [instanced scene](desktop/draw.blood) from the sun, the reflected eye and the player. The vertex and pixel stages share camera, beacon and oriented hull inputs. The sun pass submits only the solid geometry. Both colour passes add the far triangle. A GPU event query gates readiness. [Frame statistics](desktop/present.blood) confirm the submitted ID and identify whether the display time was sampled at that refresh. Device use is explicit. The offline entries never construct this session.

## Compile a typed shader graph

Build a [`ShaderGraph`](ir.blood) with stable node IDs and ordered input ports. Call `compile(output)` to check every node and produce an immutable instruction sequence. Source order does not affect the result. Duplicate or missing IDs, cycles, dead nodes, type mismatches and invalid constant arithmetic fail before source generation.

- `program.reference(parameters, extent, samples)` computes a [CPU reference](ir_eval.blood). Use zero unused components and normalized directions.
- `program.uniforms(parameters, extent)` writes a [common layout](ir_layout.blood). A 16-byte header precedes 16-byte float4 slots and 64-byte row-major matrices. The constant buffer is limited to 64 KiB.
- `program.slang()` emits [Slang source](ir_slang.blood) and a line-to-node map for the `flokiCompute` entry. Bind constants at slot 0, optional linear float4 samples at slot 1 and float4 output at slot 2. Dispatch 8 by 8 threads per group, rounding both image dimensions up.

Run `blood test pkg/gpu/ir_tests.blood` for arithmetic, layout and diagnostics without opening a device.

## Lower and inspect materials

[`VopGraph`](vop.blood) adds sRGB decoding, linear mixing and diffuse lighting. [`DiffuseMaterial.program()`](vop_surface.blood) separates the generated code from the tint, incoming irradiance, surface normal and light direction. Changing valid uniform values reuses the same source.

Use [`ShaderTarget.slang_args`](vop_targets.blood) in a fresh build directory. Check compiler success before calling [`program.inspect`](vop_artifact.blood) with the generated source, target, [reflection JSON](vop_reflection.blood) and artifact. This checks source consistency, entry point, bindings, layout and container structure. Retain the receipt with the compiler version and independent validator results. The receipt alone cannot establish that the compiler produced those bytes from that source.

SPIR-V uses version 1.6 and downstream validation. DXIL uses compute shader model 6.6 and also requires `dxv`. The Metal target emits MSL source. Run the Apple compiler and use real devices to verify shader execution and platform capabilities.

## Inspect liquid and gas passes offline

Use the [CLI build plans](../cli/README.md#prepare-and-audit-an-offline-compute-program) to export four [FLIP passes](../../docs/fluid.md) and three [Pyro passes](../../docs/volumes.md). The physics package generates Slang. The CLI compares the input file with freshly generated bytes. [FluidKernel](fluid_layout.blood) checks the compute entry, group dimensions, descriptor slots, header fields, buffer elements and access modes in Slang's reflection. It also checks the artifact envelope and returns a receipt.

Use a new directory per compilation. Two distinct programs can share an interface. The receipt identifies the supplied bytes and cannot prove that a given compiler produced them together. Keep the toolchain version and independent validator results. DXIL needs DXV, and generated Metal source still needs an Apple build. No device is opened.

## Bake normals and occlusion offline

Use the [texture kernel](bake_slang.blood) with `floki shader-plan bake TARGET`. The [CLI](../cli/README.md#prepare-and-audit-an-offline-compute-program) accepts `spirv`, `dxil` and `msl`. Its [layout checker](kernel_layout.blood) requires the same constant record, row types, register numbers, access modes and 64 by 1 by 1 group in each target's reflection. The three targets share a single source. Always run DXV on DXIL. Metal source needs an Apple compiler and a device check.

| Binding | Type | Interpretation |
| --- | --- | --- |
| 0 | Constant `uint4` | Texel count, blocker count, ray count, invert green |
| 1 | Eight `float4` rows per texel | World hit and source slot, occlusion tangent with bias, bitangent with radius, geometric normal, resolved normal with roughness, receiver tangent with metalness, signed bitangent and receiver normal |
| 2 | Three `float4` rows per blocker | World vertices in metres, first W stores the source slot |
| 3 | One `float4` per ray | Cosine-weighted unit hemisphere direction in local coordinates |
| 4 | Writable `uint4` per texel | Packed RGBA8 tangent normal and ORM, source slot and blocked ray count |

Slots are exact positive integers in binary32. Zero denotes unused space. The [host packet](../render/bake_dispatch.blood) enforces the cell limits, prefilters blockers by coverage and mask, and supplies a dummy row for an empty blocker view while keeping its count zero. The kernel writes zero to unoccupied texels. Its signed subarea test assigns a shared edge to one triangle. Plane depth uses the supplied unit sample, with both bias and radius included. Rounding near edges and channel thresholds still needs explicit comparison with the CPU plate.

## Run resident DirectCompute passes

Use [`DxComputeBatch`](dx_compute.blood) to plan a Windows compute list for FLIP, Pyro, skinning and baking. The [DirectCompute guide](../../docs/direct-compute.md) covers packet layouts, GPU pressure solving, skinned blockers, the final readback and the independent CPU oracle. The queue checks shader model 6.6 without requiring DXR. The existing [ray query](../../docs/dxr-query.md) still checks DXR separately.

## Chain Vulkan compute passes

Use [VkChain](vk_compute_plan.blood) to plan typed storage, dispatches and terminal reads. The [Vulkan compute guide](../../docs/vulkan-compute.md) explains how to compile the modules, check input generations and observe a compact gas field. The [executor](vk_compute.blood) keeps one device-local allocation resident between passes.

## Prepare a Vulkan v1 frame

Use [VkFrame.prepare](vk_frame_scene.blood) to validate a camera and its sidecars and pack hardware instances without a graphics device. Use [render_frames](vk_frame.blood) for a bounded batch or [VkFrameRenderer](vk_frame_renderer.blood) for a stream of one extent. The [frame guide](../../docs/vulkan-frame.md) covers device ownership, [physical device identification](vk_frame_identity.blood), decoded centre layers and tightly packed RGBA8. Hardware requires an explicitly selected Windows x64 adapter and a dedicated process.

## Check the Vulkan kernel offline

The [NPR inspector](npr_dxil.blood) checks a separate, fixed kernel. Both sets of [Slang reflection](npr_layout.blood) must agree with the HLSL declarations derived from Blood records. The inspector checks dispatch dimensions, resource bindings, [SPIR-V](npr_spirv.blood) member offsets, array strides and ray queries, plus the member names, scalar types, offsets and stride in each DXC resource listing. The [build program](../../scripts/compile_slang.blood) compiles the returned C assertions against the native header and runs DXV on the binary.

Run `blood --frozen test pkg/gpu/npr_tests.blood` for parser tests with synthetic inputs. Follow the [Vulkan build guide](vulkan/README.md) to check actual compiler outputs on a Windows build host. Neither step opens a device.

## Check inline ray queries

The [query generator](vk_query_shader.blood) emits one Slang program for the [Vulkan](../../docs/vulkan-query.md), [DXR](../../docs/dxr-query.md) and [Metal](../../docs/metal-query.md) paths. Each path checks the source, compiler output and reflection before dispatch. The [scene bridge](../render/scene_v2_query.blood) preserves the correspondence between measurements and authored surfaces. Use the [CLI](../cli/README.md#prepare-and-audit-an-offline-compute-program) for offline builds. A device run requires separate permission and a dedicated Windows x64 or Apple silicon process.

## Expose a linear film strip on Windows

A [film scene](film.blood) contains smooth triangles, one extinction and emission grid, a lens frame and light inputs. The [camera compiler](film_program.blood) lowers typed scalar and vector expressions to a closed Slang program. It uses the query pipeline bindings with a separate [DXIL admission check](film_receipt.blood). [expose_windows](film_windows.blood) checks the selected adapter, allocation budget, fence and absolute pixel tags. A strip must fit both the group and sample limits. Each pixel has two tagged records in one output buffer. One holds linear RGB. The other holds the first two luminance moments and the mean defocus radius. [Readback](film_rows.blood) validates both before returning a strip to the host.

## Inspect hardware support on Windows

With the [pinned compiler](../../workspace.blood), `blood --frozen test pkg/gpu/vk_probe_tests.blood pkg/gpu/vk_probe_native_tests.blood` checks the Vulkan ABI using CPU callbacks. The [Windows guide](../../docs/windows-probe.md#run-the-cpu-checks) covers the DXGI and NVENC tables. Running the entire GPU package on Windows or macOS also selects hardware tests.

The [Vulkan loader diagnostic](../../docs/vulkan-probe.md) tests device selection, allocation, queue submission and fence release on x64. Explicit hardware selection is required. The CPU tests use native callbacks with injected failures. They never submit work to Vulkan.

[Paired NVENC encoding](../../docs/nvenc.md) accepts two independent RGBA8 views or same-adapter shared NV12 textures. Select H.264 or HEVC for each stream. The default request is disabled. The guide covers the CPU tests, packet metadata, fence ownership and remaining device checks.

The [DXGI and NVENC diagnostic](../../docs/windows-probe.md) opens a D3D12 device and two concurrent encoder sessions to inspect capabilities. It does not encode frames. Each probe owns its loader references and releases them on ordinary failure. See the respective guides for exceptional cleanup and the exact native symbols.

## Inspect hardware support on Apple silicon

Use the [Apple diagnostic](../../docs/apple-probe.md) for a Metal transfer and a separate H.264 sample encode. The [CLI](../cli/README.md#inspect-an-apple-device) can then check the ray calibration on that same registry ID. CPU callback tests and offline shader inspection open no device.

[Paired VideoToolbox encoding](../../docs/videotoolbox.md) has two explicit inputs. Use [`encode_apple_metal`](apple_encode_host.blood) with `.MetalPair` for two hardware encodes of one renderer-owned private RGBA8 buffer. The [Metal transfer](apple_encode_metal.blood) waits for the producer, writes one BGRA IOSurface and shares it between sessions. Check `report.matches_metal(request)`. The [hardware test](apple_surface_device_tests.blood) supplies staged scanlines on a separate queue.

Use `encode_apple` with `.Nv12Upload` for independent camera clocks and dimensions. It packs BT.709 RGBA8 on the CPU and uploads NV12. Each slot can use H.264 or HEVC. Both entry points default to disabled hardware and require a fresh main-thread process for each enabled job.

## Audit a camera exposure

[FilmSamples](film.blood) reports the actual upload and readback ranges, explicit local scene storage and dispatch count in addition to the peak committed allocation. Keep all four quantities with the [camera receipt](../../docs/rainlight.md). A mapped upload has no second device-local input allocation. Its bytes count once per submission. An output includes both colour and guide moments.

[Tile dispatch](film_dispatch.blood) keeps geometry, the instance and shader rows in a single default-heap buffer throughout one exposure. Each dispatch covers whole scanlines and at most 16,777,216 primary paths. Extra 16-byte headers update the same camera row after a resource transition. The output ranges are disjoint. A single copy returns the colour and moment planes for every tile after the last dispatch. The separate diagnostic query still reads the upload buffer directly.
