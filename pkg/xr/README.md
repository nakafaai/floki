# OpenXR stereo sessions

`floki_xr` is a Pure Blood OpenXR 1.1 session host targeting Windows x64 with [XR_KHR_D3D11_enable](https://registry.khronos.org/OpenXR/specs/1.1/html/xrspec.html#XR_KHR_D3D11_enable). Applications supply a D3D11 device and render both eye textures; Linux and macOS provide dynamic loader utilities and CPU tests without a graphics binding.

- **Capabilities (`package.blood`):** `caps: [.Fs, .Stdio, .Env]`.
- **FFI (`package.blood`):** `@indirect` plus OS dynamic loader symbols (`LoadLibraryExW`, `GetProcAddress`, `FreeLibrary`, `GetLastError` via `kernel32` on Windows; `dlopen`, `dlsym`, `dlclose`, `dlerror` via `dl` on Linux).
- **Dependencies:** `abi` (`.Blood`), `floki_core`, `floki_math`, `floki_graph`, `floki_gpu (allow_ffi: true)`, `floki_render (allow_ffi: true)`, `floki_verify (caps: [.Fs, .Stdio], allow_ffi: true)`.

## Module map

| Area | Modules | Purpose |
| --- | --- | --- |
| OpenXR 1.1 ABI | [`openxr/types.blood`](openxr/types.blood), [`openxr/constants.blood`](openxr/constants.blood), [`openxr/layout.blood`](openxr/layout.blood), [`openxr/dispatch.blood`](openxr/dispatch.blood) | Struct layouts, constants, 64-bit graphics/action ABI + C11 header emitter, checked core dispatch |
| Loader and runtime host | [`loader.blood`](loader.blood), [`runtime/host.blood`](runtime/host.blood), [`backend.blood`](backend.blood), [`negotiation.blood`](negotiation.blood), [`resource_calls.blood`](resource_calls.blood) | SHA-256-verified dynamic loader (`load_xr_library`), `open_d3d11`, D3D11 backend with null-checked `SlabArena` FFI scratch allocations, linear `PendingClose`/`PendingUnload` retry owners |
| Session and stereo rendering | [`swapchains.blood`](swapchains.blood), [`frame_dispatch.blood`](frame_dispatch.blood), [`actions.blood`](actions.blood), [`stereo_foveated.blood`](stereo_foveated.blood), [`session/driver.blood`](session/driver.blood), [`session/state.blood`](session/state.blood), [`session/hand.blood`](session/hand.blood) | `StereoRenderer` trait, single-layer per-eye swapchains, haptics/hand tracking, `FoveationMode`, incremental BLAKE3 telemetry |

## Renderer wiring and session lifecycle

Implement [`StereoRenderer`](swapchains.blood) in the host: `select_device` returns an `ID3D11Device` on the runtime's adapter LUID, feature level, and accepted DXGI formats (keep device and immediate context alive until session destruction); `render` draws borrowed left/right `ID3D11Texture2D` pointers with asymmetric views and per-eye rate maps; `wait_for_completion(device)` blocks until all queued GPU commands referencing those textures complete (including before render errors or swapchain teardown).

Wire `std.Unsafe`, `WinXrLoader`, `XrDynamicLoader.Windows`, `OpenXrRawCalls`, `NativeResources`, `OpenXrRawSink.Indirect`, `ResourceCalls.Indirect`, your renderer, and filesystem access at the FFI root (see [`session/recording_tests.blood`](session/recording_tests.blood) and [`session/resource_calls_tests.blood`](session/resource_calls_tests.blood)).

1. Call `open_d3d11` with an absolute loader path, trusted SHA-256, app name, profile, positive near plane (m), and world origin (mm), then match the result by move (`.Ok(runtime)` linear owner; `.Err(pending)` failed init needing cleanup retry). JSON discovery accepts absolute paths only and never queries the Windows registry.
2. Poll `runtime.poll_events()` (`IDLE` -> `READY` starts the session) and call `runtime.step_frame(mode, estimated_work_ns)` while `runtime.running()`. Projection layers submit only when `shouldRender` is true and view poses are valid; `shouldRender == false` submits zero layers. Each eye uses a single-layer swapchain at array index 0.
3. Queue controller vibrations with `runtime.queue_haptic` (unsent suffixes remain queued across focus loss; right-hand tracking is optional; `XrSpatialAnchor` is an in-memory record without runtime persistence).
4. Handle `STOPPING` (ends session), `LOSS_PENDING` (call `runtime.recover_lost_session()` and wait for replacement `IDLE`), and `EXITING` / fatal errors (exit and close).

## Linear teardown and retries

Always call `runtime.close()` on exit and match by move: `.Ok(())` releases runtime and loader handles; `.Err(pending)` returns a linear `PendingClose` retaining the remaining live handles (`pending.error`, optional `pending.loader_issue()`). Keep the D3D11 device and renderer alive until `pending.retry()` succeeds under the same service layers.

Direct loader callers (`load_xr_library` and platform unloaders) follow the same linear `Result<_, PendingUnload>` retry contract. A failed `wait_for_completion` halts teardown before child destruction; successful destroys are never replayed. See [`runtime/host_tests.blood`](runtime/host_tests.blood) and [`session/lifecycle_tests.blood`](session/lifecycle_tests.blood).

## Foveation, timing, and telemetry

- **Stereo foveation ([`stereo_foveated.blood`](stereo_foveated.blood)):** Signed tangent spans preserve FOV flips; invalid poses suppress projection. `FoveationMode.GazePose` projects a tracking-space gaze ray at infinity; the aggressive preset's 45% shading estimate is analytical and needs hardware benchmarks.
- **Timing and incremental BLAKE3 telemetry ([`session/driver.blood`](session/driver.blood), [`session/state.blood`](session/state.blood)):** `step_frame` and `XrSessionDriver.step_observed_frame` report `simulated = true` and estimate `motion_to_photon_ns` (real headset photon/compositor checks remain hardware gates). Telemetry hashes events incrementally in O(1) (`telemetry_blake3_hex()`) with zero default byte retention; call `set_telemetry_history_limit(max_bytes)` (up to `XR_MAX_TELEMETRY_HISTORY_BYTES`, 64 KiB) to retain a bounded trailing window.

## CPU verification

Run from the workspace root with Blood 0.0.30 and `BLOOD_NO_VERDICT_CACHE=1` (tests drive mock runtimes via MemFs and recording layers; real headset validation is separate):

```sh
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store test --release --engine native pkg/xr
blood --frozen --read-only-store lint pkg/xr
```
