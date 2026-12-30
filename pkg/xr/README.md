# OpenXR stereo sessions

`floki_xr` is a Pure Blood OpenXR 1.1 host. The live path targets Windows x64 and [XR_KHR_D3D11_enable](https://registry.khronos.org/OpenXR/specs/1.1/html/xrspec.html#XR_KHR_D3D11_enable). The application supplies a D3D11 device and renders the two eye images. Linux and macOS have loader utilities and CPU tests. They have no graphics binding in this package.

## Connect a renderer

Implement [StereoRenderer](swapchains.blood) in the host. In `select_device`, return an ID3D11Device on the runtime's adapter LUID, the actual feature level and the DXGI color formats the renderer accepts. Retain the device and immediate context through session destruction. The host checks these declarations against the runtime requirements and picks the first common format in runtime order. The runtime validates the device at session creation.

In `render`, use the supplied left and right ID3D11Texture2D pointers, asymmetric views and per-eye rate maps for the requested display time. Submit graphics work on the bound device before returning. The texture pointers are borrowed only during this call. Implement `wait_for_completion(device)` as a blocking GPU completion barrier for all submitted commands referencing these textures, including submissions made before a render error. Before destroying the swapchains, Floki calls this barrier when rendering may have queued work. Return an error if completion cannot be confirmed. The renderer is responsible for translating the rate maps to supported hardware features. Drawing at full resolution is valid.

Wire `std.Unsafe`, `WinXrLoader`, `XrDynamicLoader.Windows`, `OpenXrRawCalls`, `NativeResources`, `OpenXrRawSink.Indirect`, `ResourceCalls.Indirect`, your renderer and filesystem access at the application's FFI root. The [runtime owner](runtime.blood) binds the checked core dispatch internally. Code that previously implemented a pure `OpenXrBackend` trait should supply Blood call layers instead. The [CPU recorder](recording_tests.blood) and [resource recorder](resource_calls_tests.blood) show these interfaces.

1. Call `open_d3d11` with an absolute loader path, trusted SHA-256, app name, profile, positive near distance in metres and world origin in millimetres. Handle ordinary failures with `?`, then match the returned result by move. `.Ok(runtime)` gives the linear owner. `.Err(pending)` means initialization failed and cleanup needs another attempt. The owner keeps the module loaded through instance destruction. [Loader checks](loader.blood) cover file identity, size and digest. The optional JSON discovery utility accepts absolute runtime library paths and does not search the Windows registry.
2. Pump `runtime.poll_events()` while the application is active. The first state event is IDLE. READY starts the session. While `runtime.running()`, call `runtime.step_frame(mode, estimated_work_ns)` even when no layer is visible. The [per-frame rendering request](https://registry.khronos.org/OpenXR/specs/1.1/html/xrspec.html#XrFrameState) takes effect immediately, even before a visibility event arrives. With valid view poses and `shouldRender` true, Floki submits a projection layer. A false request skips stereo work and submits zero layers. Input requires focus independently. After a failed frame begin, the next step reuses the outstanding wait. A new session begin resets pacing history. The runtime supplies the stereo extents, blend mode and view poses. Each eye uses a separate single-layer swapchain and array index zero. The returned projection metadata has no live pointer into temporary submission storage.
3. For input, `runtime.queue_haptic` selects the owned left or right vibration path. The simple controller action set is attached on every session creation. `haptic_status` records the last apply result, and `haptics_submitted` counts accepted calls. A focus change or failure leaves the unsent suffix queued. An accepted call does not prove a physical vibration occurred. The right-hand tracker is optional and requires both extension and system support. Controller poses in the tests are constructed data. `XrSpatialAnchor` stores a world-space coordinate record, with no runtime persistence service.
4. STOPPING ends the session. On LOSS_PENDING call `runtime.recover_lost_session()` and resume polling for the replacement's IDLE event. Recovery queries the system and graphics requirements again, recreates the space and swapchains, attaches the instance's action set and recreates the optional tracker. On EXITING, instance loss or unrecoverable image errors, leave the loop and close. A direct close can start in any session state.

## Teardown and retries

Call `runtime.close()` on every exit. Match the result by move. On `.Ok(())`, the runtime and module are released. On `.Err(pending)`, inspect `pending.error` and retain the linear `PendingClose` value. After the failure is resolved, call `pending.retry()` under the same loader, renderer and dispatch services and handle its result in the same way. Keep the device and renderer alive until close succeeds. The same procedure applies to an owner returned by failed initialization.

Before file identity confirmation or export lookup, the [loader](loader.blood) takes ownership of the new module reference. If a check fails and closing the module also fails, `pending.error` reports the close failure and `pending.loader_issue()` retains the verification or filesystem error. Retrying this owner only closes the module. If rollback succeeds immediately, `open_d3d11` raises the original error.

For direct loader users, `load_xr_library` and its Windows, macOS and Linux helpers return `Result<XrLoadedLibrary, PendingUnload>` after ordinary failures are handled. Their matching unload functions return `Result<(), PendingUnload>`. Match either result by move. On `.Err(pending)`, retain the owner, inspect `pending.error` and the optional `pending.cause`, then call `pending.retry()` under the same `XrDynamicLoader` provider. Use the `.Windows`, `.MacOs` or `.Linux` layer with the corresponding OS loader service for a platform helper. A successful close releases this reference. Other references may keep the library loaded.

A failed GPU wait stops teardown before any session children are destroyed. A failed destroy keeps the remaining handles for retry. Recovery also waits for GPU completion and can be retried after a teardown error. Successful destroys are never replayed. The [loader tests](loader_tests.blood) exercise failed instance destruction at close and during setup. [Lifecycle tests](lifecycle_tests.blood) cover failed completion, session teardown, frame ordering, pulse retries and runtimes without hand tracking.

## Tracking and timing

[Signed tangent spans](stereo_foveated.blood) preserve horizontal and vertical FOV flips. Missing position or orientation validity suppresses projection. Valid poses can still be used without the corresponding tracked bits. The driver interprets one gaze UV as a ray through a 90 degree square centered between the eyes, then projects it separately for each eye. Use `FoveationMode.GazePose` to pass a validated tracking-space gaze pose to the driver. `stereo_gaze_modes` projects its forward ray at infinity. The application supplies gaze data. A standalone rate map takes eye-local UV and protects every tile intersecting the inner disk.

The aggressive preset's 45% threshold is an analytical estimate from tile areas and shading footprints on the test profiles. Actual GPU savings require a device benchmark. `step_frame` simulates work against the predicted display period. The compatibility method `XrSessionDriver.step_observed_frame` injects sample, start and submission times before the frame begins. Both methods return `simulated = true`. The legacy `motion_to_photon_ns` field estimates sample-to-predicted-display time. Neither path measures photons, compositor drops or actual reprojection. `previous_frame_discarded` records a qualified begin result separately from the current frame's estimated deadline miss.

## CPU verification

The [mock runtime](recording_tests.blood) supplies scripted lifecycle events, head poses and gaze samples to the session tests. These fixtures stay private to the test suite. A real headset still needs its own tracking and display checks.

From the repository root with Blood 0.0.26, set `BLOOD_NO_VERDICT_CACHE=1` for fresh results.

```sh
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store test --release --engine native pkg/xr
blood --frozen --read-only-store lint pkg/xr
```

[Session tests](session_tracking_tests.blood) drive the production backend through recording layers. They inspect nested projection pointers during submission, acquisition and release order, rollback, event ownership, timing and telemetry. A hand-encoded lifecycle stream checks telemetry serialization on every platform. The 60-frame digest is pinned on Windows because the procedural input includes platform trigonometry. [Loader tests](loader_tests.blood) use synthetic bytes and MemFs. These checks do not load a device runtime or measure headset behavior. [ABI declarations](openxr_abi.blood) include layout checks and a C header emitter for a subset of records. [Graphics and action records](runtime_abi.blood) have separate size checks.
