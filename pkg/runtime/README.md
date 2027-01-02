# Slim Standalone Game Runtime (`floki_runtime`)

`floki_runtime` is Floki's Layer 5 slim single-binary standalone game shipping runtime. It runs titles directly in-process with zero child-process spawning and zero CLI, film, or compiler dependencies, linking only `floki_core`, `floki_math`, `floki_cache`, `floki_audio`, `floki_title`, `floki_game`, `floki_hud`, `floki_rig`, `floki_gpu`, and `floki_host`.

- **Capabilities ([`package.blood`](package.blood)):** `caps: [.Fs, .Stdio, .Env]` (no `.Process`, no `.Net`).
- **Windows shipping PE configuration:** native Blood 0.0.30 PE `VERSIONINFO` (`windows: Windows { ... }`), `-Wl,/SUBSYSTEM:WINDOWS` (no console window flash), and static `libvcruntime` linking (eliminating `VCRUNTIME140.dll` from the PE import table so only Windows 10/11 OS system DLLs and UCRT remain).
- **Live double-click game loop ([`live_session.blood`](live_session.blood), [`live_audio.blood`](live_audio.blood)):** default launch (zero args or `--play`) runs non-blocking `AsyncLoaderSession` while pumping OS window events, opens the interactive OS window and GPU swapchain (`floki_gpu.with_canvas_desktop` / cross-OS `PlatformHostState` contract for `DxWorldPresenter`, `AppleWorldPresenter`, and `VkWorldPresenter`) plus low-latency audio (`floki_gpu.with_desktop_audio`: WASAPI, CoreAudio, PipeWire), pumps 48 kHz stereo `RealtimeAudioMixer` buffers coupled with `floki_host.AudioPhysicsRouter` (wall/bulkhead occlusion, room reverb zones, and fluid/surface contact Foley) with zero steady-state heap allocations, steps deterministic 240 Hz `TitleRuntime` with a `1..=16` clamped fixed-timestep accumulator, drives `floki_hud.StandardGameMenus` (`Esc` Pause, Settings sliders -> live mixer bus gains, `Alt+Enter` fullscreen, cursor lock/unlock, Quit), commits atomic `.bak`-rotated saves on clean exit, and routes fatal errors to `handle_fatal_native` (crash log + guarded native OS dialog).
- **FFI boundary ([`win_os.blood`](win_os.blood)):** System32-pinned (`LOAD_LIBRARY_SEARCH_SYSTEM32`) dynamic lookups for `SHGetKnownFolderPath(FOLDERID_LocalAppData)` (`shell32.dll`), `CoTaskMemFree` (`ole32.dll`), and headless-guarded `MessageBoxW` (`user32.dll`), with hoisted null/alignment/overflow guards in bounded `UTF-16LE` string decoding.

## Module map

| Module | Key symbols | Purpose |
| --- | --- | --- |
| [`standalone.blood`](standalone.blood) | `StandaloneRuntime`, `StandaloneConfig`, `minimal_self_check_boot`, `build_diagnostic_fpak` | In-process host bootstrap composing `TitleRuntime`, `RealtimeAudioMixer`, `RuntimeAudioEngine`, `StandardGameMenus`, `.fanim` verification, saves, PSO cache, and crash logger |
| [`live_audio.blood`](live_audio.blood) | `RuntimeAudioEngine`, `RuntimeAudioStats`, `RUNTIME_MAX_AUDIO_BLOCK_FRAMES` | Pre-allocated zero-alloc spatial audio pump coupling `AudioPhysicsRouter` wall occlusion, room reverb, and fluid Foley into `RealtimeAudioMixer` and `DesktopAudio` |
| [`live_session.blood`](live_session.blood) | `StandaloneLiveSession`, `RuntimeTimestepPacer`, `LiveFrameOutcome`, `LiveSessionSummary`, `run_live_desktop_session`, `run_headless_live_session` | Interactive OS window, GPU swapchain, `1..=16` clamped 240 Hz fixed-step accumulator, live audio pumping, and atomic `.bak` exit saves |
| [`scene_present.blood`](scene_present.blood) | `lower_ui_draw_cmds_to_canvas` | GPU HUD draw-batch lowering (`UiDrawBatch` + `MsdfAtlas` -> normalized `CanvasRect` quads) and `HostWorldFrame` -> `DxWorldFrameInput` scene lowering |
| [`user_paths.blood`](user_paths.blood) | `UserDataDirs`, `atomic_write_save`, `load_save_with_rollback`, `atomic_commit_with_backup` | OS-standard per-user roots (`%LOCALAPPDATA%`, `~/Library/Application Support` + `~/Library/Caches`, `$XDG_DATA_HOME`/`$XDG_CACHE_HOME`) and `.tmp` durable flush + `.bak` rotation + automatic corruption rollback wrapping `FLKHSAV1` |
| [`pso_cache.blood`](pso_cache.blood) | `PsoCacheStore`, `PsoCacheKey`, `PsoBackendKind`, `encode_pso_container`, `decode_pso_container` | Driver-versioned binary `FPSO` pipeline cache under `<cache_dir>/pso.bin` for `ID3D12PipelineLibrary`, `MTLBinaryArchive`, and `VkPipelineCache` with fail-closed BLAKE3 and GPU/driver/shader invalidation |
| [`loading_screen.blood`](loading_screen.blood) | `AsyncLoaderSession`, `LoadingPumpStatus`, `PsoWarmupItem`, `default_core_pso_items` | Non-blocking per-frame incremental loader pumping OS events, stepping `TitlePakLoader` and PSO pre-warming within `budget_ms`, and emitting animated `StandardGameMenus` Loading Screen draw batches (`0..=10000` bps) |
| [`crash_guard.blood`](crash_guard.blood) | `TraceRingBuffer`, `CrashReport`, `write_crash_log`, `show_fatal_dialog`, `show_fatal_dialog_native` | Fixed 64-entry trace ring buffer, durable `<logs_dir>/crash-<timestamp>.log` writer, and headless/CI-guarded fatal error dialog |
| [`win_os.blood`](win_os.blood) | `WinGuid`, `FOLDERID_LOCAL_APPDATA`, `query_windows_local_appdata`, `show_windows_message_box` | Reviewed Windows System32 dynamic FFI calls |
| [`entry.blood`](entry.blood) | `floki_runtime.main` | Slim standalone shipping executable entrypoint (default `--play`, `--version`, `--self-check`, `--headless-frames N`, `--data-root`, `--self-check-out`) |

## Build and verify

```sh
blood --frozen test --release --engine native --skip-tag hardware pkg/runtime
blood --frozen build floki_runtime.main --release --opt z -o floki-runtime-slim.exe
./floki-runtime-slim.exe --version
./floki-runtime-slim.exe --self-check
./floki-runtime-slim.exe --headless-frames 8
```

On Windows, inspect the resulting executable with `llvm-objdump -p floki-runtime-slim.exe` to confirm `Subsystem 00000002 (Windows GUI)` and zero `VCRUNTIME140.dll` import table entries.
