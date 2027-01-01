# Floki Multi-Platform Export, Mobile, Web WASM, and Console HAL (`floki_mobile_web`)

`floki_mobile_web` is a Layer 5 host package from [ADR 0002](../../docs/adr/0002-unified-game-cinema-companion.md) providing multi-platform target profiles, thin iOS/Android/Web host surface adapters, an NDA-clean Console HAL seam, a real Pure Blood `wasm32-unknown-unknown` cdylib entrypoint, and offline export staging under strictly minimal host capabilities (`[.Fs, .Stdio, .Env]`, zero `.Process` and zero `.Net`).

## Modules

- `targets.blood`: Defines `ExportTarget` (`WindowsX64`, `MacOsArm64`, `LinuxSteamDeckX64`, `IosArm64`, `AndroidArm64`, `WebWasm`, `ConsoleXboxGdk`, `ConsolePs5`, `ConsoleSwitch2`), exact Blood `0.0.30` cross-compilation triples, GPU backends (`D3D12Dxr`, `Metal3`, `Vulkan14`, `VulkanMobile`, `WebGpuWgsl`, `ConsoleD3D12Gdk`, `ConsoleNdaPrivate`), texture compression targets (`Bc7`, `Astc4x4`, `Etc1sBasis`), and deterministic `blood build` recipe generation (`--opt z --lto full` + `--emit cdylib` for WASM).
- `ios_host.blood`: Thin iOS host contract (`Metal 3` + `ui.ios`) covering safe-area insets (validated for strictly positive usable logical interior on init and resize), multi-touch tracking (up to 10 points), haptics queueing, thermal frame-pacing step-down (`120 -> 60 -> 30` FPS), and background lifecycle suspension.
- `android_host.blood`: Thin Android host contract (`Vulkan` / GLES + `ui.android`, zero `std.Unsafe`) covering `ANativeWindow` surface creation/destruction, AAudio 48 kHz stereo stream lifecycle (`AndroidAudioConfig`, `AndroidAudioState`, single-span 200-frame submission), safe `arm64-v8a` `AndroidSessionContract` (`floki_game_open`, `floki_game_advance`, `floki_game_frame`, `floki_game_close`), left/right touch-zone action mapping, resize and cutout validation for positive usable logical interior, swapchain generation bumps, multi-touch, gamepad axis/trigger validation, and ASTC vs ETC1S texture fallback.
- `android_bundle.blood`: Pure Blood Android `arm64-v8a` host project generator (`write_android_host_project`, emitting `AndroidManifest.xml`, thin `NativeActivity` + EGL/GLES3 + AAudio 48 kHz stereo host C source, and `BundleConfig.json` with `PAGE_ALIGNMENT_16K` into an external scratch workspace outside the Pure Blood source tree), ELF64 AArch64 16 KB `PT_LOAD` and dynamic export auditor (`verify_android_arm64_elf`), APK 16 KB uncompressed `.so` alignment and APK Signature Scheme v2/v3 verifier (`verify_android_apk`), Google Play `.aab` structural verifier (`verify_android_aab`), and monotonic `versionCode` upgrade validator (`verify_android_upgrade`). Play Console internal-track upload and production upload keys remain explicit external owner credential gates (`AndroidPlayGate`).
- `web_host.blood`: Thin Web host contract (`wasm32-unknown-unknown` + WebGPU WGSL + `ui.web`) plus a self-contained zero-CDN HTML5/WebGPU/WASM loader shell generator and WGSL presentation blit shader. Derives both canvas backing dimensions and `WebHostState.physical_extent` from one checked physical extent (`<= 8192`), fails explicitly on missing WASM exports or failed fetches, requests a WebGPU device, compiles and validates `present.wgsl`, checks GPU validation error scopes, and reports runtime readiness only after first-frame presentation succeeds.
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
