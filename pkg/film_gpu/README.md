# Floki film GPU

`floki_film_gpu` is Floki's show-neutral Windows Direct3D 12, DXR 1.1, F5 compute, and NVENC film backend (F1-F5). It executes [`floki_ink.CompiledScene`](../ink/README.md) opcodes `0..=10`, Pass 1 3D visibility with covered ink evidence, resident/stateless F5 compute passes, a 6-slot zero-readback D3D12-to-NVENC ring, and the Windows `FilmInkDevice`, `FilmRooflineDevice`, and `FilmPassDevice` host layers.

- **Capabilities (`package.blood`):** `caps: []`. Links only `kernel32` on Windows (`@indirect` + Win32 loader/event/QPC); every Windows FFI path guards behind `std.os.target() is .Windows`.
- **FFI & Memory Hardening:** Session state (`WinD3d12Context`, `WinFrameSlot`, `WinVis3dState`, plates, work surfaces, retirement ring, plate pool) lives in a thread-pinned, generation-tagged `std.hot` `BoxLease` with zero Win32 heap allocations (`0` `win_alloc_zero`/`win_free`) and zero raw union word-copy loops. Short-lived C descriptors and NVENC wrapper tables use scoped `std.arena.SlabArena` + `defer`, shader compilation passes `@ptr [u8]` directly to `D3DCompile`, readbacks stream row-by-row directly into caller slices via `RtlMoveMemory`, and NVENC 12.2 ABI offsets are verified safely with `std.mem.offset_of`.
- **Zero-FFI show seam:** External Git shows target [`floki_film_pass`](../film_pass/README.md#render-one-independent-ink-frame) with zero FFI; `floki_film_gpu` stays in the local Windows host, while Apple Silicon uses standalone [`floki_film_metal`](../film_metal/README.md) (test-only dependency here).

## Module map

| Modules | Responsibility |
| --- | --- |
| [`session.blood`](session.blood), [`frame.blood`](frame.blood), [`vis3d.blood`](vis3d.blood), [`visibility_samples.blood`](visibility_samples.blood) | Linear `FilmGpuSession`, `FilmGpuHost`, `VisibilityMode`, `render_ink_frame` (F1-F2), DXR 1.1 / SM 5.1 visibility, 4x MSAA sample/count readbacks |
| [`sys.blood`](sys.blood), [`com.blood`](com.blood), [`abi.blood`](abi.blood), [`context.blood`](context.blood), [`fence.blood`](fence.blood), [`device.blood`](device.blood), [`compile.blood`](compile.blood), [`scene.blood`](scene.blood), [`scene_exec.blood`](scene_exec.blood), [`timing.blood`](timing.blood) | Win32 loader + `@indirect` COM, partial-open unwind, 10 s fence waits, `UINT64_MAX` device-loss guard, FXC SM 5.1 + DXC SM 6.0/6.5 `-O3 -WX`, opcode recorder, timestamps |
| [`custom_pass.blood`](custom_pass.blood) | `FilmCustomPassCache` running [`CustomDispatchRequest`](../film_pass/custom_pass.blood) on `b0`, `t0..t11`, `u0..u5` with digest PSO cache, UAV barriers, and roofline timestamps |
| [`ring_state.blood`](ring_state.blood), [`nvenc_abi.blood`](nvenc_abi.blood), [`nvenc_ring.blood`](nvenc_ring.blood) | `2..=8` slot ring tracker (6-slot default) + roofline telemetry, Win64 NVENC 12.2 ABI + Annex-B IDR check, linear zero-readback `FilmNvencRing` |
| [`live_device.blood`](live_device.blood) | `FilmInkDeviceWindows` (`FilmInkDevice` + `FilmRooflineDevice` + WASAPI via `floki_gpu.with_desktop_audio`) and stateless `FilmPassDeviceWindows` |
| [`shaders/core.blood`](shaders/core.blood), [`filters.blood`](shaders/filters.blood), [`nv12.blood`](shaders/nv12.blood), [`vector.blood`](shaders/vector.blood) | Show-neutral HLSL: clear/blit/matte, SVG filters, BT.709 NV12 (`hlsl_default_nv12_uav`, `hlsl_default_nv12_buf`, `t11` 256-entry `InkVideoSignal` LUT), [`floki_film_pass`](../film_pass/kernels.blood) assembly |

## Public API

`FilmGpuSession` is single-threaded and requires `std.Unsafe` + `FilmGpuHost` in a local host (`floki_gpu.GpuError` preserves negative driver codes in `.Driver { code }`):

- **Lifecycle:** `open(.D3D12Nvenc, width, height)` requires Windows x64 and even extents `>= 2` (`.Unavailable` elsewhere; `-1` bad extents). `close` drains and releases; `close_checked` propagates drain/device-loss errors without freeing active GPU memory.
- **Ink (F1) and Visibility (F2):** `submit_ink_scene` records opcodes `0..=10` into resident `surfs[0]`; `readback_rgba` / `render_ink_rgba` take `width * height * 4` bytes. `build_visibility_3d[_with_mode]` (`.Auto`, `.StrictRayQuery`, `.FallbackCompute`) and `build_covered_visibility_3d[_with_mode]` build 4x MSAA depth, `thing_id`, shadow/AO, and covered ink evidence without silent fallback on DXR interface (`-88`) or pipeline (`-89`) failure (`.StrictRayQuery` returns `-87` if unsupported; invalid scenes/probes return `-80`). `readback_visibility_3d`, `readback_visibility_samples`, `visibility_counts` (`<= 64`-row strips), `clear_visibility_3d`, and `begin_timing`/`device_timing`/`vis_timing` complete F1-F2.

## Render independent frames

Use [`FilmGpuSession.render_ink_frame`](frame.blood) when a take alternates covered and plain ink, passing scene, `Option<Vis3dScene>`, optional `Probe`, optional [`CameraFeed`](../film_pass/README.md#render-a-mirror-or-camera-insert) slice, and `width * height * 4` writable bytes:

```blood
let evidence = session.render_ink_frame(scene, geometry, mut rgba)?
if evidence is .Some(frame) {
    let timing = frame.timing // Match frame.counts.table_digest to bound surface table.
}
```

- **Contract:** Delegates to [`floki_film_pass.render_ink_frame`](../film_pass/frame.blood). `.Some(geometry)` compiles coverage once and returns `InkEvidence`; `.None` clears visibility and returns `.None`. Empty ops fail with `-2`, unavailable feeds `-86`, invalid geometry/probes/surface-bound paths without geometry `-80`. Visibility and tile history reset on success and failure; read `rgba` only on success.
- **Secondary cameras and 4-sample evidence:** Each `CameraFeed` renders to its reserved plate; only the receiver reads back RGBA8, and expired plates fail ([`camera_tests.blood`](camera_tests.blood), [Metal secondary cameras](../film_metal/README.md#render-secondary-cameras)). Both backends share [`../ink/compiler/covered_frame.blood`](../ink/compiler/covered_frame.blood), [`sample_history.blood`](../ink/compiler/sample_history.blood), and the 4-sample [visibility contract](../visibility/README.md#read-four-samples-per-pixel) (half-pixel plate regression `78 58 68 ff` in [`session_tests.blood`](session_tests.blood)).
- **Alternating HD plates:** [`session_hardware_tests.blood`](session_hardware_tests.blood) renders A/B/A at 1920x1080 matching [`../../scripts/metal/main.blood`](../../scripts/metal/main.blood) (analytic RGBA8, `< 0.00001 m` axial depth error, 24,883,200 painted samples). This fixture covers two flat surfaces; production parity for a downstream show requires separate comparisons of rendered show frames.

## F5 compute, NVENC ring, and live layers

- **Custom compute ([`custom_pass.blood`](custom_pass.blood)):** Runs `CustomDispatchRequest` on `b0`, `t0..t11` (retained plates `t7..t10`, 256-entry `InkVideoSignal` LUT `t11`), and `u0..u5` with UAV barriers, digest PSO cache, and [`FrameRooflineReport`](../film_pass/roofline.blood) telemetry.
- **Zero-readback NVENC ring ([`nvenc_ring.blood`](nvenc_ring.blood), [`ring_state.blood`](ring_state.blood), [`shaders/nv12.blood`](shaders/nv12.blood)):** 6-slot (`2..=8`) H.264/HEVC ring writing GPU-resident `DXGI_FORMAT_NV12` via fused F5 finish passes (automatically falling back to `InkEncodeRequest.custom_finish_fallback` on `u3` when a driver rejects direct NV12 texture UAVs) or `hlsl_default_nv12_uav`/`hlsl_default_nv12_buf` (`0 B` CPU RGBA readback, `UINT64_MAX` device-loss guard, `StageTelemetry`).
- **Live layers ([`live_device.blood`](live_device.blood)):** `FilmInkDeviceWindows` (`FilmInkDevice` + `FilmRooflineDevice` + `submit_vis_scene` + `retain_visibility`/`readback_visibility_samples`/`clear_visibility` + `codec`/`qp`/`gop` ring config + WASAPI via `floki_gpu.with_desktop_audio`) and stateless `FilmPassDeviceWindows`.

### Pattern receiver checks

Compile scalar/wave kernels for the [planar pattern receiver](../ink/README.md#light-a-repeating-pattern-across-a-planar-receiver) offline on Windows and run CPU packet checks:

```sh
blood --frozen test pkg/film_gpu/shaders/receiver_tests.blood --engine native --tag offline-shader
blood --frozen test pkg/film_gpu/shaders/receiver_frame_tests.blood --engine native --skip-tag hardware
```

With explicit device access on Windows or Apple Silicon, run `receiver_frame_tests.blood` with `--tag hardware` to verify 64x64 half-pixel panel split parity.

## Verification

```sh
blood --frozen check
blood --frozen --read-only-store test pkg/ink pkg/visibility pkg/film_pass pkg/film_gpu/session_tests.blood pkg/film_gpu/frame_tests.blood pkg/film_gpu/custom_pass_tests.blood pkg/film_gpu/nvenc_ring_tests.blood pkg/film_gpu/live_device_tests.blood --engine native
```

Hardware proofs (explicit device permission only):

```sh
blood --frozen test pkg/film_gpu
blood --frozen test pkg/film_gpu/session_hardware_tests.blood --engine native --tag hardware -k "alternates HD plates"
MTL_DEBUG_LAYER=1 blood --frozen --read-only-store test pkg/film_gpu/camera_tests.blood --engine native --guard --tag hardware --show-output
```
