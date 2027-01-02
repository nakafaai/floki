# Floki film GPU

`floki_film_gpu` is the Windows Direct3D 12, DXR 1.1, F5 compute, and NVENC film GPU backend for Floki F1 through F5. It executes a `floki_ink.CompiledScene` (opcodes 0 through 10) on a device, reads back RGBA8 stills, builds and dispatches Pass 1 3D visibility with covered ink evidence, runs resident and stateless F5 custom compute passes, streams resident frames through a 6-slot zero-readback D3D12-to-NVENC ring, and provides the concrete Windows `FilmInkDevice`, `FilmRooflineDevice`, and `FilmPassDevice` host layers. It declares zero capabilities (`caps: []`) and guards every Windows FFI entrypoint behind `std.os.target() is .Windows`.

## Public API

The linear `FilmGpuSession` requires `std.Unsafe` and the `FilmGpuHost` bundle in a local host. It reports `floki_gpu.GpuError`. External Git shows can use the [shared frame contract](../film_pass/README.md#render-one-independent-ink-frame) without raw device rights. The Windows driver stays local.

- `FilmGpuSession.open(backend, width, height)` accepts `.D3D12Nvenc` on Windows x64 with even extents of at least 2. Other hosts or backends fail with `.Unavailable`. Invalid extents fail with `.Driver { code: -1 }`.
- `FilmGpuSession.close(move session)` drains the device and releases every owned resource. `FilmGpuSession.close_checked(move session)` propagates idle-drain or device-loss errors (retaining in-flight COM objects on drain failure instead of freeing active GPU memory).
- `FilmGpuSession.ray_query_supported(session)` and `FilmGpuSession.last_vis_error(session)` report hardware DXR 1.1 ray-query support and the last Pass 1 ray-query error code (`0` on success).
- `submit_ink_scene(mut session, scene)` validates the scene extent, non-empty surface table, output surface extent and opcode range, then records opcodes `OP_RASTER_BATCH` (0) through `OP_CONTACT_AO` (10) in source order on one command list. The output stays resident in `surfs[0]`.
- `readback_rgba(mut session, mut dst)` requires exactly `width * height * 4` bytes.
- `render_ink_rgba(mut session, scene, mut dst)` submits and reads back one scene.
- `build_visibility_3d(mut session, vis)` and `build_visibility_3d_with_mode(mut session, vis, mode)` (`VisibilityMode.Auto`, `.StrictRayQuery`, `.FallbackCompute`) build Pass 1 4x MSAA depth, thing ID, shadow/AO and coverage evidence. Capable devices never silently fall back to SM 5.1 compute when DXR interface (`-88`) or ray-query pipeline (`-89`) setup fails; `.StrictRayQuery` also rejects unsupported hardware with `-87`. Scenes with non-empty `vis.surfaces` fail with `-80`.
- `build_covered_visibility_3d(mut session, vis, scene, probe)` and `build_covered_visibility_3d_with_mode(mut session, vis, scene, mode, probe)` compile covered ink coverage, plan retained ink history and upload the evidence packet.
- `clear_visibility_3d(mut session)` deactivates Pass 1 gating.
- `readback_visibility_3d(mut session)` returns the 1x axial depth in metres and `thing_id` maps.
- `readback_visibility_samples(mut session, x, y, width, height)` returns 4x MSAA depths, owners, witnesses, paint and ambiguity masks and per-path masks for the selected rectangle.
- `visibility_counts(mut session, table)` returns `floki_film_pass.VisibilityCounts` after validating witnesses and depths against the surface table in strips of up to 64 rows.
- `begin_timing(mut session)`, `device_timing(session)` and `vis_timing(session)` return GPU and host timing (`DeviceTiming`, `floki_film_pass.Vis3dTiming`).

Negative driver codes from the backend are preserved in `.Driver { code }`. The session is single-threaded and session-confined.

## Render independent frames

Use [`FilmGpuSession.render_ink_frame`](frame.blood) when a take alternates covered and plain ink. Open one session per extent and pass a compiled scene, an `Option<floki_visibility.Vis3dScene>` and exactly `width * height * 4` writable bytes. The session borrows both inputs. Call `begin_timing` once before the take if you need aggregate `device_timing`.

```blood
let evidence = session.render_ink_frame(scene, geometry, mut rgba)?
if evidence is .Some(frame) {
    let timing = frame.timing
    let counts = frame.counts
    // Compare counts.table_digest with the surface table used for this frame.
}
```

The session passes its extent and synchronous device operations to [`floki_film_pass.render_ink_frame`](../film_pass/frame.blood). With geometry, the pass compiles coverage once, uploads it, renders the pixels and returns `floki_film_pass.InkEvidence` with pass timing and streamed counts. Pass a `floki_visibility.Probe` to include owned samples for one rectangle in `frame.samples`. The default probe skips the path-mask readback. With `.None`, the session disables visibility before drawing and returns `.None`. A probe or surface-bound path without geometry fails with driver code `-80`.

For a [mirror or camera insert](../film_pass/README.md#render-a-mirror-or-camera-insert), pass a slice of `floki_film_pass.CameraFeed` after the probe. Each source renders to its reserved plate in this session. Only the receiver reads back color. A probe also returns each camera's samples in `frame.feeds`. Supply the views again on the next exposure. Direct submission cannot consume a previous frame's camera plates.

The [camera insert tests](camera_tests.blood) place a surface four metres from the source camera over a receiver cut at two and three metres. The CPU reference checks the source rays. The opt-in Windows and [Metal](../film_metal/README.md#render-secondary-cameras) tests check both sample sets, all 4,096 output pixels and rejection of the expired plate. The Metal test also supplies a second view at five metres, then uses that opaque black view as an alpha matte and a luminance matte. Alpha passes the blue layer and luminance blocks it.

On an authorized ray-capable Mac, run `MTL_DEBUG_LAYER=1 blood --frozen --read-only-store test pkg/film_gpu/camera_tests.blood --engine native --guard --tag hardware --show-output` after `blood --frozen check`. The test uses one take and four 64 by 64 exposures. Rejected calls must leave session counters unchanged.

The operation checks the destination, scene and camera feeds before submission. An empty operation stream fails with `-2`. An unavailable camera feed fails with `-86`. Invalid geometry, coverage or probe bounds fail with `-80`. A local reset clears visibility and retained tile history on success and failure, including any gate bound through the lower-level calls. Use the destination only on success, since evidence readback can fail after color readback. Use the separate build, render, readback and clear calls when you need to inspect multiple rectangles on the resident gate.

## Four-sample surface evidence

Both backends use [the compiled ink upload](../ink/compiler/covered_frame.blood) and [the same tile history](../ink/compiler/sample_history.blood). Keep the original operation order through raster and composite dispatches. A plate save preserves the four colors in a shared tile. A write to that tile starts a new lifetime when the previous colors no longer apply.

Use the [visibility contract](../visibility/README.md#read-four-samples-per-pixel) to interpret `floki_visibility.Samples`. Each pixel has four axial depths and owner slots in rotated-grid order. Match `table_digest` to the bound surface table before interpreting one-based triangle witnesses. Only the exact nonempty probe returns per-path masks. Counts use strips of at most 64 rows and omit the path tail. They include misses, paint, ambiguity and inconsistent owner, depth or witness values.

Direct3D 12 checks the resident header again after the copy fence. Metal keeps the upload layout with the completed exposure and gathers the requested rows from tightly packed planes. Both feed the same mask decoder and witness checks. The [plate regression](session_tests.blood) separates foreground and background draws with a save. On the half-pixel boundary two lanes belong to each surface. The expected resolved RGBA8 bytes are `78 58 68 ff`.

## Backends

The Windows x64 backend is a trimmed Direct3D 12 implementation in the package root:

- `session.blood`: public linear `FilmGpuSession`, `FilmGpuHost`, and `VisibilityMode` API entrypoints (replacing the retired `film_gpu.blood` stutter name).

- `sys.blood`, `com.blood` and `abi.blood`: Win32 loader calls, `@indirect` COM vtable bindings, D3D12/DXGI/DXC/DXR ABI records and layout checks.
- `context.blood`, `fence.blood`, `device.blood`: session context, partial-open unwind, resource creation, barrier batches, bounded fence waits (`10,000 ms` timeout), `UINT64_MAX` device-removed guard in retired resource reclamation, drain-checked teardown, descriptor binding and RGBA8 readback.
- `compile.blood`: D3DCompile SM 5.1 and DXC SM 6.0/6.5 compilation with `-O3 -WX`, DXC SDK discovery and per-session lazy pipeline creation.
- `scene.blood`, `scene_exec.blood`: opcode recorder, buffer upload and single-slot scene execution.
- `vis3d.blood`: BLAS/TLAS build, dispatch, fallback compute and visibility readbacks.
- `timing.blood`: timestamp query heap, collection and timed submission.
- `custom_pass.blood`: persistent PSO, DXC loader, growable buffer, and per-step timestamp cache (`FilmCustomPassCache`) for validated F5 compute passes.
- `ring_state.blood`, `nvenc_abi.blood`, `nvenc_ring.blood`: pure 2..=8 slot ring config/state machine (`NvencRingTracker`, 6-slot default) and roofline telemetry (`ring_state.blood`), Win64 NVENC 12.2 wire ABI, `@indirect` `FilmGpuWinNvencCalls`, strict Annex-B IDR validator (`nvenc_abi.blood`), and the linear zero-readback `FilmNvencRing` with explicit UAV barriers (`nvenc_ring.blood`).
- `live_device.blood`: concrete `FilmInkDeviceWindows` (implementing both `floki_film_pass.FilmInkDevice` and `floki_film_pass.FilmRooflineDevice`, including WASAPI stereo PCM playback via `floki_gpu.with_desktop_audio`) and `FilmPassDeviceWindows` (implementing stateless `floki_film_pass.FilmPassDevice` with lazy persistent 2x2 compute reuse).

On Apple silicon use the [standalone Metal film package](../film_metal/README.md). Only the integration tests here depend on it. The [shared film pass package](../film_pass/README.md) provides the shader entry names, contact shader, scene math, timing and visibility counts for both recorders.

## Shader sources

Generic HLSL kernels are stored as Pure Blood string constants under `shaders/`:

- `core.blood`: clear, surface copy to pixels, matte sampling and composite blit kernels.
- `filters.blood`: SVG fractal noise, separable Gaussian blur, turbulence displace, drop shadow and plate blit kernels.
- `nv12.blood`: built-in default BT.709 NV12 compute shaders (`hlsl_default_nv12_uav` writing `u1`/`u2` and `hlsl_default_nv12_buf` writing 256B-pitched `u3`) consuming the 256-entry `InkVideoSignal` LUT on `t11` and `default_nv12_dispatch_request`.
- `vector.blood` assembles the program with [shared entry names](../film_pass/kernels.blood) and exposes the [contact shader](../film_pass/contact.blood).

The shared raster and coverage math come from `floki_ink.hlsl_raster()`, and visibility kernels come from `floki_visibility.hlsl_visibility(ray_query)`. Show-owned grade, audit, planar reflection, weather, cloth and video kernels are not part of this package.

### Pattern receiver checks

The [Ink receiver](../ink/README.md#light-a-repeating-pattern-across-a-planar-receiver) shares the existing pixel buffer and 160-byte path record. On Windows with both compilers installed, run `blood --frozen test pkg/film_gpu/shaders/receiver_tests.blood --engine native --tag offline-shader` to compile the scalar and wave kernels without opening a device. The [packet test](shaders/receiver_frame_tests.blood) runs separately with `--skip-tag hardware`.

With explicit device access, run `blood --frozen test pkg/film_gpu/shaders/receiver_frame_tests.blood --engine native --tag hardware` on Windows or Apple silicon. The selected backend compares the entire 64 by 64 output before and after splitting a panel at half a pixel. Independent probes check the two light axes, their product, a partially transparent thread on the cut, and a transparent gap. Record the device, commit and result on each platform before claiming parity.

## Checks

Run the CPU checks from the workspace root with `blood --frozen test pkg/ink pkg/visibility pkg/film_pass pkg/film_gpu/session_tests.blood pkg/film_gpu/frame_tests.blood --engine native`. The [shared frame tests](../film_pass/frame_tests.blood) trace submission order and cleanup after invalid inputs, upload, rendering and evidence failures. The [session tests](frame_tests.blood) check device admission, driver codes and retained history reset. With device permission, include the Windows hardware tests using Blood 0.0.30:

```sh
blood --frozen test pkg/film_gpu
```

The CPU tests cover Windows ABI/context layouts, scene scissors, noise tables, retained ink history, visibility evidence bounds, Metal ray-query source assembly and generic shader invariants. The Windows tests open a render-only D3D12 session, compile the generic kernels through FXC and DXC, render opcodes 0 through 10, check RGBA8 output, validate error paths and session cycles, and compare ray-query visibility against the SM 5.1 fallback with covered samples and streamed counts.

### Alternating HD plates

With permission to use a Windows DXR device, run just the [D3D12 take](session_hardware_tests.blood) from the workspace root.

```sh
blood --frozen test pkg/film_gpu/session_hardware_tests.blood --engine native --tag hardware -k "alternates HD plates"
```

One session renders A, B and A again at 1920 × 1080 with the [standalone Metal take's inputs](../../scripts/metal/main.blood). The camera looks down the negative Z axis from (0, 0, 3) with a 96-pixel focal length. A places the foreground on the right at two metres and the background at three. B puts the foreground on the left at four metres and the background at five. Both colors and parent IDs change. A plate save separates the draws at each exposure.

The [analytic expectations](session_tests.blood) specify the exact RGBA8 and nearest parent ID for every pixel, including the two-lane mix at column 713. Axial depth must differ by less than 0.00001 metres. The probe at columns 712 through 714 on row 997 checks masks, owner slots, depths and triangle witnesses. Across 6,220,800 pixels, all 24,883,200 samples must be painted with no misses, ambiguity or inconsistent witnesses.

The CPU test checks the compiled plate inputs and three probe pixels against those expectations without opening a device. This fixture covers two flat surfaces. Production parity for Nenek Sukahati requires separate comparisons of rendered episode frames.

## Custom compute passes, zero-readback NVENC ring, and live device layers

[`custom_pass.blood`](custom_pass.blood) executes validated [`floki_film_pass.CustomDispatchRequest`](../film_pass/custom_pass.blood) multi-step compute passes directly on `FilmGpuSession`'s existing 18-descriptor root signature (`b0`, `t0..t11`, `u0..u5`), reading resident `surfs[0]`, retained plates (`t7..t10`) and optional 256-entry `VideoSignal` LUTs (`t11`) while emitting UAV barriers between steps, caching compiled PSOs by kernel digest and recording per-step GPU timestamp and traffic telemetry for [`floki_film_pass.FrameRooflineReport`](../film_pass/roofline.blood).

[`nvenc_ring.blood`](nvenc_ring.blood) pairs `FilmGpuSession` and `FilmCustomPassCache` with an asynchronous multi-slot (6-slot default, `2..=8`) Direct3D 12 -> F5 -> NVENC H.264/HEVC ring (`FilmNvencRing`). Custom fused F5 finish passes (`finish_caption_nv12_uber`) or the built-in BT.709 NV12 shaders (`hlsl_default_nv12_uav` writing `u1`/`u2` directly, or `hlsl_default_nv12_buf` writing 256B-pitched `u3` + VRAM-only `CopyTextureRegion`) run directly into GPU-resident `DXGI_FORMAT_NV12` textures with `0 B` CPU RGBA readback, explicit UAV barriers, zero steady-state PSO compiles, `UINT64_MAX` device-loss protection, and `StageTelemetry` (`F5CustomCompute` + `F4HardwareEncode`) reporting.

[`live_device.blood`](live_device.blood) exposes `FilmInkDeviceWindows` (`floki_film_pass.FilmInkDevice` + `floki_film_pass.FilmRooflineDevice`) and `FilmPassDeviceWindows` (`floki_film_pass.FilmPassDevice`) with deterministic LIFO session teardown and `if std.os.target() is .Windows` guards on every Windows FFI path. Run the offline CPU suites without opening any GPU device:

```sh
blood --frozen test pkg/film_gpu/custom_pass_tests.blood pkg/film_gpu/nvenc_ring_tests.blood pkg/film_gpu/live_device_tests.blood --engine native
```
