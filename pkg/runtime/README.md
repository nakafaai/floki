# Slim Standalone Game Runtime (`floki_runtime`)

`floki_runtime` is Floki's Layer 5 slim single-binary standalone game shipping runtime. It runs titles directly in-process with zero child-process spawning and zero CLI, film, or compiler dependencies, linking only `floki_core`, `floki_math`, `floki_cache`, `floki_audio`, `floki_title`, `floki_game`, `floki_hud`, `floki_rig`, `floki_gpu`, and `floki_host`.

- **Capabilities ([`package.blood`](package.blood)):** `caps: [.Fs, .Stdio, .Env]` (no `.Process`, no `.Net`).
- **Windows shipping PE configuration:** native Blood 0.0.30 PE `VERSIONINFO` (`windows: Windows { ... }`), `-Wl,/SUBSYSTEM:WINDOWS` (no console window flash), and static `libvcruntime` linking (eliminating `VCRUNTIME140.dll` from the PE import table so only Windows 10/11 OS system DLLs and UCRT remain).
- **FFI boundary ([`win_os.blood`](win_os.blood)):** System32-pinned (`LOAD_LIBRARY_SEARCH_SYSTEM32`) dynamic lookups for `SHGetKnownFolderPath(FOLDERID_LocalAppData)` (`shell32.dll`), `CoTaskMemFree` (`ole32.dll`), and headless-guarded `MessageBoxW` (`user32.dll`), with hoisted null/alignment/overflow guards in bounded `UTF-16LE` string decoding.

## Module map

| Module | Key symbols | Purpose |
| --- | --- | --- |
| [`standalone.blood`](standalone.blood) | `StandaloneRuntime`, `StandaloneConfig`, `minimal_self_check_boot`, `build_diagnostic_fpak` | In-process host bootstrap composing `TitleRuntime`, `RealtimeAudioMixer`, `StandardGameMenus`, `.fanim` verification, saves, PSO cache, and crash logger |
| [`user_paths.blood`](user_paths.blood) | `UserDataDirs`, `atomic_write_save`, `load_save_with_rollback`, `atomic_commit_with_backup` | OS-standard per-user roots (`%LOCALAPPDATA%`, `~/Library/Application Support` + `~/Library/Caches`, `$XDG_DATA_HOME`/`$XDG_CACHE_HOME`) and `.tmp` durable flush + `.bak` rotation + automatic corruption rollback wrapping `FLKHSAV1` |
| [`pso_cache.blood`](pso_cache.blood) | `PsoCacheStore`, `PsoCacheKey`, `PsoBackendKind`, `encode_pso_container`, `decode_pso_container` | Driver-versioned binary `FPSO` pipeline cache under `<cache_dir>/pso.bin` for `ID3D12PipelineLibrary`, `MTLBinaryArchive`, and `VkPipelineCache` with fail-closed BLAKE3 and GPU/driver/shader invalidation |
| [`loading_screen.blood`](loading_screen.blood) | `AsyncLoaderSession`, `LoadingPumpStatus`, `PsoWarmupItem`, `default_core_pso_items` | Non-blocking per-frame incremental loader pumping OS events, stepping `TitlePakLoader` and PSO pre-warming within `budget_ms`, and emitting animated `StandardGameMenus` Loading Screen draw batches (`0..=10000` bps) |
| [`crash_guard.blood`](crash_guard.blood) | `TraceRingBuffer`, `CrashReport`, `write_crash_log`, `show_fatal_dialog`, `show_fatal_dialog_native` | Fixed 64-entry trace ring buffer, durable `<logs_dir>/crash-<timestamp>.log` writer, and headless/CI-guarded fatal error dialog |
| [`win_os.blood`](win_os.blood) | `WinGuid`, `FOLDERID_LOCAL_APPDATA`, `query_windows_local_appdata`, `show_windows_message_box` | Reviewed Windows System32 dynamic FFI calls |
| [`entry.blood`](entry.blood) | `floki_runtime.main` | Slim standalone shipping executable entrypoint (`--version`, `--self-check`, `--data-root`, `--self-check-out`) |

## Build and verify

```sh
blood --frozen test pkg/runtime --release --engine native
blood --frozen build floki_runtime.main --release --opt 3 --lto full -o floki-runtime-slim.exe
```

On Windows, inspect the resulting executable with `llvm-objdump -p floki-runtime-slim.exe` to confirm `Subsystem 00000002 (Windows GUI)` and zero `VCRUNTIME140.dll` import table entries.
