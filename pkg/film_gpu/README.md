# Floki film GPU

`floki_film_gpu` is the render-only generic film GPU package for Floki F1 and F2. It executes a `floki_ink.CompiledScene` (opcodes 0 through 10) on a device, reads back the RGBA8 frame, builds and dispatches Pass 1 3D visibility with optional covered ink evidence, and exposes sample, count and timing readback. It carries no encoder, audio, weather, cloth, rig, show pass or host C export code. It declares zero capabilities (`caps: []`).

## Public API

All operations live on the linear `FilmGpuSession` under the `FilmGpuHost` bundle and `floki_gpu.GpuError`:

- `FilmGpuSession.open(backend, width, height)` accepts `.D3D12Nvenc` on Windows x64 with even extents of at least 2. Other hosts or backends fail with `.Unavailable`. Invalid extents fail with `.Driver { code: -1 }`.
- `FilmGpuSession.close(move session)` drains the device and releases every owned resource.
- `submit_ink_scene(mut session, scene)` validates the scene extent, non-empty surface table, output surface extent and opcode range, then records opcodes `OP_RASTER_BATCH` (0) through `OP_CONTACT_AO` (10) in source order on one command list. The output stays resident in `surfs[0]`.
- `readback_rgba(mut session, mut dst)` requires exactly `width * height * 4` bytes.
- `render_ink_rgba(mut session, scene, mut dst)` submits and reads back one scene.
- `build_visibility_3d(mut session, vis)` builds Pass 1 4x MSAA depth, thing ID, shadow/AO and coverage evidence. It refuses scenes with non-empty `vis.surfaces` (`-80`).
- `build_covered_visibility_3d(mut session, vis, scene, probe)` compiles covered ink coverage, plans retained ink history and uploads the evidence packet.
- `clear_visibility_3d(mut session)` deactivates Pass 1 gating.
- `readback_visibility_3d(mut session)` returns the 1x axial depth in metres and `thing_id` maps.
- `readback_visibility_samples(mut session, x, y, width, height)` returns 4x MSAA depths, owners, witnesses, paint and ambiguity masks and per-path masks for the selected rectangle.
- `visibility_counts(mut session, table)` streams 64-row strips and validates witnesses and depths against the surface table.
- `begin_timing(mut session)`, `device_timing(session)` and `vis_timing(session)` return GPU and host timing (`DeviceTiming`, `Vis3dTiming`).

Negative driver codes from the backend are preserved in `.Driver { code }`. The session is single-threaded and session-confined.

## Four-sample surface evidence

Both backends use [the compiled ink upload](../ink/compiler/covered_frame.blood) and [the same tile history](../ink/compiler/sample_history.blood). Keep the original operation order through raster and composite dispatches. A plate save preserves the four colors in a shared tile. A write to that tile starts a new lifetime when the previous colors no longer apply.

Use the [visibility contract](../visibility/README.md#read-four-samples-per-pixel) to interpret `VisibilitySamples`. Each pixel has four axial depths and owner slots in rotated-grid order. Match `table_digest` to the bound surface table before interpreting one-based triangle witnesses. Only the exact nonempty probe returns per-path masks. Counts use strips of at most 64 rows and omit the path tail. They include misses, paint, ambiguity and inconsistent owner, depth or witness values.

Direct3D 12 checks the resident header again after the copy fence. Metal keeps the upload layout with the completed exposure and gathers the requested rows from tightly packed planes. Both feed the same mask decoder and witness checks. The [plate regression](film_gpu_tests.blood) separates foreground and background draws with a save. On the half-pixel boundary two lanes belong to each surface. The expected resolved RGBA8 bytes are `78 58 68 ff`.

## Backends

The Windows x64 backend is a trimmed Direct3D 12 implementation in the package root:

- `sys.blood`, `com.blood` and `abi.blood`: Win32 loader calls, `@indirect` COM vtable bindings, D3D12/DXGI/DXC/DXR ABI records and layout checks.
- `context.blood`, `device.blood`: session context, partial-open unwind, resource creation, barrier batches, fence waits, retirement pooling, descriptor binding and RGBA8 readback.
- `compile.blood`: D3DCompile SM 5.1 and DXC SM 6.0/6.5 compilation with `-O3 -WX`, DXC SDK discovery and per-session lazy pipeline creation.
- `scene.blood`, `scene_exec.blood`: opcode recorder, buffer upload and single-slot scene execution.
- `vis3d.blood`: BLAS/TLAS build, dispatch, fallback compute and visibility readbacks.
- `timing.blood`: timestamp query heap, collection and timed submission.

On Apple silicon, [`MetalKernel.check`](metal/compile.blood) compiles the shared ink raster, visibility fallback or inline ray query on the system Metal device. Supply `floki_gpu.apple_probe.QueryOptions` with `allow_hardware: true` and provide the GPU package's `Runtime`, `Metal` and `RayMetal` services. The check verifies the 16 by 16 raster tile or the 8 by 8 visibility group against the device and pipeline limits. The ray query also requires hardware ray tracing. The result records the device registry ID, source digest, entry and threadgroup dimensions.

Run `blood --frozen test pkg/film_gpu/metal/compile_tests.blood --engine native --tag hardware` with device permission. The [checks](metal/compile_tests.blood) release each pipeline after compilation. For a complete raster exposure use the Metal entry below. `FilmGpuSession.open` remains the Windows session constructor.

### Metal frame execution

On the main thread, provide `floki_gpu.apple_probe.PassHost` and call [`FilmGpuSession.render_metal(options, scene, vis, ray, probe)`](metal/frame.blood). Supply an opted-in `QueryOptions`, a compiled canvas and a same-size visibility scene. Choose `ray = true` for a primitive acceleration structure over world-space triangles or `false` for explicit fallback compute. Both run the shared visibility shader, then the original ink raster with the same coverage, four sample depths, owners and witness buffer still on device. The optional probe selects per-path masks. Each call releases its resources after readback. [Scene recording](metal/frame.blood) preserves the compiler's tile scissors, fused clears and per-lane history. [Operations](metal/operations.blood) cover opcodes 0 through 10, including [pattern copies, mask compositing and frame-local plates](metal/composite.blood), [Gaussian blur, fractal noise, displacement and shadow](metal/filters.blood) and the shared contact shader. An empty visibility scene takes the explicit compute path. A missing plate fails. Cross-frame retention belongs to F3 and is outside this call.

`MetalFrame` holds RGBA8, four-lane depth and slot maps, closest depth and parent ID, shadow/AO and tagged evidence in little-endian row order. Evidence starts with four words per pixel. Bits 31 and 30 denote paint and ambiguity. The remaining bits encode the one-based witness. Probe masks follow in pixel then path order. [`MetalFrame.samples(area)`](metal/readback.blood) decodes a bounded rectangle, including per-path masks only when the rectangle matches the probe. `MetalFrame.visibility_counts(table)` checks the surface table digest and counts mismatches. Output storage, including probe and history words, has a 256 MiB limit per buffer. `timing` contains the two GPU command durations including uploads, acceleration builds and final staging. Host wait and bounded readback are measured separately. All durations use nanoseconds.

Run `MTL_DEBUG_LAYER=1 blood --frozen test pkg/film_gpu/metal --engine native --guard --show-output` with access. The [projection regression](metal/frame_tests.blood) uses a one-metre square at three metres with a 96-pixel focal length. Its 32-pixel footprint determines the expected colors, depths, owners and probe masks independently of either shader. A second test compares every pixel and owner of a 1920 by 1080 frame against two overlapping planes with a half-pixel cutout. The [operation tests](metal/operations_tests.blood) cover masked repeat patterns, saved plates, blur and shadow edge values, displacement and depth-gated contact shading. These are analytical device regressions. Show-specific reference images and cross-platform parity remain separate checks.

## Shader sources

Generic HLSL kernels are stored as Pure Blood string constants under `shaders/`:

- `core.blood`: clear, surface copy to pixels, matte sampling and composite blit kernels.
- `filters.blood`: SVG fractal noise, separable Gaussian blur, turbulence displace, drop shadow and plate blit kernels.
- `contact_ao.blood`: dual-target 3D contact ambient occlusion and crevice shading kernel.
- `vector.blood`: program assembly and the exported entry point names.

The shared raster and coverage math come from `floki_ink.hlsl_raster()`, and visibility kernels come from `floki_visibility.hlsl_visibility(ray_query)`. Show-owned grade, audit, planar reflection, weather, cloth and video kernels are not part of this package.

## Checks

Run the CPU checks from the workspace root with `blood --frozen test pkg/ink pkg/visibility pkg/film_gpu/film_gpu_tests.blood --engine native`. With device permission, include the Windows hardware tests using Blood 0.0.30:

```sh
blood --frozen test pkg/film_gpu
```

The CPU tests cover Windows ABI/context layouts, scene scissors, noise tables, retained ink history, visibility evidence bounds, Metal ray-query source assembly and generic shader invariants. The Windows tests open a render-only D3D12 session, compile the generic kernels through FXC and DXC, render opcodes 0 through 10, check RGBA8 output, validate error paths and session cycles, and compare ray-query visibility against the SM 5.1 fallback with covered samples and streamed counts.
