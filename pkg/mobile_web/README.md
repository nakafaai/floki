# Floki Multi-Platform Export, Mobile, Web WASM, and Console HAL (`floki_mobile_web`)

`floki_mobile_web` is a Layer 5 host package from [ADR 0002](../../docs/adr/0002-unified-game-cinema-companion.md) providing multi-platform target profiles, thin iOS/Android/Web host surface adapters, an NDA-clean Console HAL seam, a real Pure Blood `wasm32-unknown-unknown` cdylib entrypoint, and offline export staging under strictly minimal host capabilities (`[.Fs, .Stdio, .Env]`, zero `.Process` and zero `.Net`).

## Modules

- `targets.blood`: Defines `ExportTarget` (`WindowsX64`, `MacOsArm64`, `LinuxSteamDeckX64`, `IosArm64`, `AndroidArm64`, `WebWasm`, `ConsoleXboxGdk`, `ConsolePs5`, `ConsoleSwitch2`), exact Blood `0.0.30` cross-compilation triples, GPU backends (`D3D12Dxr`, `Metal3`, `Vulkan14`, `VulkanMobile`, `WebGpuWgsl`, `ConsoleD3D12Gdk`, `ConsoleNdaPrivate`), texture compression targets (`Bc7`, `Astc4x4`, `Etc1sBasis`), and deterministic `blood build` recipe generation (`--opt z --lto full` + `--emit cdylib` for WASM).
- `ios_host.blood`: Thin iOS host contract (`Metal 3` + `ui.ios`) covering safe-area insets (validated for strictly positive usable logical interior on init and resize), multi-touch tracking (up to 10 points) with safe-area touch-to-action mapping, 48 kHz stereo `AVAudioEngine` pull-buffer contracts, haptics queueing, thermal frame-pacing step-down (`120 -> 60 -> 30` FPS), and background lifecycle suspension.
- `ios_bundle.blood`: Pure Blood iOS arm64 host wrapper emitter and offline App Store Connect / TestFlight `.xcarchive` validator. Programmatically emits `FlokiGameBridge.h` (strictly the 4 safe native session exports `floki_game_open`, `floki_game_advance`, `floki_game_frame`, `floki_game_close`), an Objective-C `CAMetalLayer` + `CADisplayLink` + lock-free 48 kHz stereo `AVAudioSourceNode` + `UIWindowSceneDelegate` host (`FlokiIosHost.m`), app/archive `Info.plist` files, a Pure Blood thin `arm64` Mach-O and Apple-only `LC_LOAD_DYLIB` inspector (`inspect_ios_macho`), and offline `.xcarchive` staging/validation (`stage_ios_xcarchive`, `validate_ios_xcarchive`) with explicit documentation that App Store Connect provisioning profile and TestFlight upload require owner credentials.
- `android_host.blood`: Thin Android host contract (`Vulkan` + `ui.android`) covering `ANativeWindow` surface creation/destruction, resize and cutout validation for positive usable logical interior, swapchain generation bumps, multi-touch, gamepad axis/trigger validation, and ASTC vs ETC1S texture fallback.
- `web_host.blood`: Thin Web host contract (`wasm32-unknown-unknown` + WebGPU WGSL + `ui.web`) plus a self-contained zero-CDN HTML5/WebGPU/WASM loader shell generator and WGSL presentation blit shader. Derives both canvas backing dimensions and `WebHostState.physical_extent` from one checked physical extent (`<= 8192`), fails explicitly on missing WASM exports, WASI imports (directing callers to `floki game web-bundle`), or failed fetches, requests a WebGPU device, compiles and validates `present.wgsl`, checks GPU validation error scopes, and reports runtime readiness only after first-frame presentation succeeds.
- `wasi_web_host.blood`: Production Pure Blood WASI Preview 1 + WebGPU + WebAudio browser host generator (`WasiWebHostConfig`, `WasiWebHostState`, `generate_wasi_game_html`, `generate_wasi_game_wgsl`) for `wasm32-wasip1` game builds. Emits zero-CDN, iframe-safe HTML5/ES-module and 2D/3D WGSL assets with fail-closed SHA-256 verification before compilation, an in-memory zero-filesystem `wasi_snapshot_preview1` shim (`fd_read`, `fd_write`, `proc_exit`, `args_sizes_get`, `args_get`, `environ_sizes_get`, `environ_get`, `clock_time_get`, `fd_close`, `fd_fdstat_get`), WebGPU validation scopes and DPR resize handling, 48 kHz stereo PCM16-to-Float32 WebAudio scheduling with user-gesture unlock and visibility pause, and keyboard, touch, and Gamepad bridging to protocol-2 bindings. Covered by [`wasi_web_host_tests.blood`](wasi_web_host_tests.blood).
- `console_hal.blood`: NDA-clean Layer 5 `ConsoleHost` service contract (`XboxGdk`, `PlayStation5`, `Switch2`) for swapchain descriptors, user profiles/save quotas, isolated scratch-slot certification saves (`__floki_cert_scratch_*.sav`) with pre-write user/quota/occupancy guards and cleanup, gamepad/haptics, and suspend/resume checks (Layer 0-4 architectural isolation is enforced statically by `floki check-dag` and `floki audit-source`).
- `wasm_entry.blood`: Real Pure Blood `@export` `wasm32-unknown-unknown` cdylib module (`floki_wasm_abi_version`, `floki_wasm_tick_ns`, `floki_wasm_seed_step`, `floki_wasm_probe_entry`, `floki_wasm_render_checksum`, `floki_wasm_render_frame`).
- `exporter.blood`: Offline `stage_export` writer backing `floki export <target> <WORLD.json> <OUT_DIR> [--opt z|3] [--lto full|thin]` with atomic write, readback SHA-256 verification, and explicit `staging_status: "offline_staged_only"` labeling.

## Compiling the WASM Target Locally

Keep generated `.wasm` artifacts outside Git:

```sh
blood --frozen --read-only-store build floki_mobile_web --target wasm32-unknown-unknown --emit cdylib --opt z --lto full -o ../floki_demo.wasm
```

## Phase G6 Multi-Platform Export and Console HAL Proof

[`g6_export_proof_tests.blood`](g6_export_proof_tests.blood) verifies deterministic offline export staging and readback SHA-256 parity across all nine `ExportTarget` profiles, WebGPU shell invariants (`index.html`, `present.wgsl`, `world.fpak.json`, zero CDN links, unified HiDPI physical canvas backing extent `<= 8192`), direct Pure Blood WASM entrypoint determinism, and isolated scratch-slot Console HAL certification across `XboxGdk`, `PlayStation5`, and `Switch2`.

## Running Tests

```sh
blood --frozen --read-only-store test pkg/mobile_web --engine native
blood --frozen --read-only-store test --release --engine native pkg/mobile_web/g6_export_proof_tests.blood
```
