# Play Tide Tower on Windows

Build the [desktop executable](entry.blood) on Windows 10 version 1803 or later, x64, with Blood 0.0.28, the matching standard library and the [Floki prerequisites](../../README.md#platforms). Use a hardware adapter with Direct3D feature level 11.0, DXGI flip presentation, the Windows shader compiler and per-monitor DPI awareness v2. A [high-resolution waitable timer](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createwaitabletimerexw) paces display checks without changing the system timer period. The optional XInput path uses controller zero. No Steam client or account is required.

## Build and launch

Follow the [workspace checks](../../README.md#development). Set `PLAYER_OUT` to an external path ending in `.exe`. Keep the release and all run directories separate. Use the same reviewed source revision for the CLI and the player.

```text
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store build floki_desktop.main -o PLAYER_OUT
```

From a fresh staging directory, use the [packaging procedure](../../docs/steam.md#prepare-and-pack-the-windows-player) with the actual player path, notices and 40-digit Git revision. Review the player imports, runtime requirements, notices and generated plan. Keep an independent SHA-256 pin of the final release index. Use that digest for `PIN` below.

```text
floki steam prepare PLAYER_OUT notices.txt REVISION 2 wasd inputs
floki steam pack inputs/plan.json inputs/source package
floki steam verify package PIN
cd package
.\tide.exe --floki-local PIN ../play
```

Run the packaged `tide.exe` from its own directory. The [admission check](../verify/desktop.blood) verifies the package, checks that the current executable is its declared entry, reads all four cell bundles and rejects any Steam runtime before opening a window. An existing output or an output inside the package fails. A launch using the CPU-only [offline form](../../docs/steam.md#replay-the-route-and-recover-the-save) still reports zero presentations. The original CLI and CPU player have no desktop dispatcher.

## Enable local sound

Ordinary play is silent. To opt in to audible playback, prepare the [twelve CC0 cuts](../../docs/tide-recordings.md) outside the installation. On an authorized Windows computer, add `--enable-sound TAKES` at the end of the local command. Put a prior save before the switch.

```text
.\tide.exe --floki-local PIN ../audible --enable-sound ../takes
.\tide.exe --floki-local PIN ../continued ../audible/progress.sav --enable-sound ../takes
```

Only local play accepts the switch. The player validates the complete recording pack before opening the default console render endpoint in [WASAPI shared mode](../gpu/README.md#play-recorded-desktop-audio). A missing or changed recording, unavailable endpoint or rejected audio format fails the opted-in session. The player never opens a microphone or changes the system volume.

The [game loop](live.blood) advances the mix even when the window is minimized. Focus loss and pause fade to silence. A reload clears pending output and starts with the restored world as its cue baseline. If more than six blocks are due at once, the game catches up without replaying stale audio. The [CPU replay](../cli/README.md#export-recorded-sound) exports the same mix without opening a device. Check audible timing, underruns, focus changes, reload and endpoint loss on the intended hardware before release.

## Controls and saves

Use the task prompt in the title bar to find the lock, rotor, winch, crossing and lantern. Movement follows the [game's world axes](../../docs/tide-tower.md#drive-the-world).

| Control | Action |
| --- | --- |
| WASD, arrows, D-pad or left stick | Move |
| Hold the right mouse button and drag, or use the right stick | Look |
| E, Space, left mouse button, A or X on the controller | Use |
| R or controller B | Return to a safe landing |
| Escape or Start | Pause or resume |
| F5 | Save to a fresh numbered slot |
| F9 | Reopen the last numbered slot or the original save supplied at launch |
| Close the window | Save the current game to `progress.sav` and finish the run |

The packaged layout selects the keyboard hint. Both sets of default controls work. Loss of focus and minimization suspend active play and release held controls. Restore the window to continue. Slots retain the original input tape. Reloading rebases the monotonic clock at the saved cut and releases stale device buttons. The [game limits](../../docs/tide-tower.md#replay-and-restore) still apply.

To continue in a new run, pass a previous save as the fourth argument. Only a current version 2 save is accepted; a version 1 slot is rejected. The prior file is never rewritten.

```text
.\tide.exe --floki-local PIN ../continued ../play/progress.sav
```

Each normal close stores the save, input tape, state, `trace.json` and finally `desktop.json`. The [save path](../verify/desktop.blood) reopens the bytes and compares state and tape. A receipt can describe an unfinished game. Inspect the completion count, beacon and confirmed presentations and observe actual play and recovery on the target machine before making a playability claim.

## Inspect the renderer without a window

On an authorized Windows hardware adapter, start the packaged player in its own directory with a fresh external output path. The hardware flag is required.

```text
.\tide.exe --floki-offscreen PIN ../inspection --enable-hardware
```

The [inspection](capture.blood) samples 13 fixed cuts from the original tape, including the moving bridge and the lit beacon. It uses the same camera, geometry, D3D11 draw and shaders as the player. A private [readback session](../gpu/desktop/readback.blood) renders to a 1920 × 1080 texture, copies the result to staging, waits for completion and removes row padding. It never creates a window or swap chain, samples input devices or calls Present.

Compare the empty winch socket at 80 seconds with the fitted rotor at 90.75 seconds. The deck markings should rotate with the bridge. At 172 seconds the gauge needle is parked below the scale. The last cut is within arm's reach of the beacon. Look for a complete dial at eye level, illuminated graduations and a needle on the scale. The [gauge](../gpu/desktop/dial.blood) reads centimetres relative to still water just east of the tower. The long divisions are 5 cm apart. The needle follows the simulated waves and has no effect on gameplay.

Review the individual `cut-*.png` files in game-time order. The player decodes each saved PNG and checks its RGBA digest against the GPU readback. It reopens `progress.sav` and renders the restored viewpoint again. The final image digest must match before the player writes `capture.json`. The receipt includes the device, shader and package hashes. A failed inspection can leave partial files.

The game clock advances directly to each recorded cut. The inspection reports zero presentations and supplies no display timing, physical interaction, Steam session or performance comparison. Inspect motion separately on the target display.

## Capture the reference route

Use a foreground 1920 × 1080 physical client on a display large enough to hold it. Pick `PRESENTATIONS` from the independently agreed [interactive plan](../../docs/benchmark.md#interactive-route), between 600 and 32,768 inclusive. The count is mandatory. No automatic count reduction occurs.

```text
.\tide.exe --floki-route PIN ../route PRESENTATIONS
```

The [route driver](route.blood) warms the real pipeline, then delivers the exact original [reference inputs](../graph/game_route.blood) over 180 seconds. Both packaged control layouts use this same reference tape. The package is admitted before comparing its initial state against a clean replay world. The four cell admission records stay out of the reference input. The original fixed game and physics clocks are independent of presentation cadence. Escape, close, loss of focus, an extent change or missing display evidence aborts the measurement.

The [trace](trace.blood) keeps actual QPC times in nanoseconds, frequency in ticks per second, adapter and shader identities, the planned count and each measured frame. Its `sample` is an [AbbaSample](../verify/abba_trace.blood). Input acquisition measures the message and replay sampling pass. It does not measure a physical button's electrical latency. The start and device timestamps bracket simulation and scene preparation. A completed [D3D11 event query](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11devicecontext-getdata) gates readiness. The host then submits the frame and matches the swap chain's last present ID against [DXGI display statistics](https://learn.microsoft.com/en-us/windows/win32/direct3ddxgi/dxgi-flip-model). A measured display time requires the sampled refresh to equal the displayed refresh. The host keeps the original [QPC and refresh counters](https://learn.microsoft.com/en-us/windows/win32/api/dxgi/ns-dxgi-dxgi_frame_statistics).

The route saves `stages.json` with [ordered time intervals](stages.blood) for the read, simulation and scene preparation, device, presentation, final simulation tail, write and validation. Pacing sleeps stay outside the active intervals. The file contains `3 × PRESENTATIONS + 4` spans. At 60 Hz, retain all 10,800 samples and 32,404 spans. The [comparison reader](../verify/abba_desktop.blood) accepts the complete sequence up to 32,768 presentations and 98,308 spans.

Drivers that expose only a different synchronization refresh can still display local play. They cannot supply exact route timestamps through this path. Failed sessions retain `incomplete.json` when storage is available. Preserve partial directories for diagnosis.

The route reopens its saved bytes and calls [AbbaRoute.capture](../verify/abba_output.blood). It requires matching replay and restored state, 10,800 logic ticks, 43,200 physics steps, two respawns and one completion. These files supply raw observations only. A complete `.Recorded` comparison also needs the preapproved workload and reference output, distinct pinned builds, calibrated clock error, measured load and thermal intervals, valid stage spans, complete ABBA blocks and an independent review. Preserve every measured frame. Never invent missing intervals or drop samples to meet a record limit. Local sessions supply no Steam transfers or callback evidence.

## Cross-OS FPS host and stealth controls

Alongside Tide Tower's [`TideControls`](controls.blood), [`fps_host.blood`](fps_host.blood) holds a package-internal cross-OS `FpsHost` and `FpsControls` model over `floki_gpu.PlatformHostState` and `floki_gpu.MicCapture` covering `Win32Dxgi`, `MacOsMetal`, and `LinuxWaylandX11` (Steam Deck native) hosts. Its operations are package-private helpers for `pkg/desktop` tests and are not callable from other Blood packages.

| Default binding | Action |
| --- | --- |
| `W`, `A`, `S`, `D` or left stick | Unit-normalized planar movement |
| `Shift` or L3 | Sprint |
| `Ctrl`, `C` or B | Crouch |
| `Q` / `X` or LB / RB | Peek left / peek right |
| `E` or A | Interact |
| `F` or Y | Toggle flashlight |
| `Esc` or Start | Pause and release FPS pointer lock |
| `M` or Back | Toggle microphone stealth mute |
| Raw mouse lock or right stick | First-person look (`DesktopEvent.RawLook`) |

Inside `pkg/desktop` tests, `fps_controls_rebind` overrides key bindings and `fps_host_pump_frame` steps window resize/DPI events, pointer lock safety, gamepad inputs, and offline or live microphone amplitude alerts together.

## Check without opening a device

```text
blood --frozen test pkg/desktop pkg/verify/desktop_tests.blood pkg/gpu/desktop/input_tests.blood pkg/gpu/desktop/raw_input_tests.blood pkg/gpu/desktop/mic_capture_tests.blood pkg/gpu/desktop/readback_tests.blood pkg/render/tide_desktop_tests.blood pkg/graph/game_distance_tests.blood --engine native
```

These tests exercise Tide Tower dispatch rules, FPS raw input and stealth host controls, controller transitions, resumption, admission, save integrity, geometry, timing rejection and the complete CPU route. Verify actual visuals, physical controls, presentation statistics and clean-machine dependencies separately on an authorized device.
