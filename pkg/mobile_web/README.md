# Multi-platform export, mobile, web WASM, and Console HAL (`floki_mobile_web`)

`floki_mobile_web` is a Layer 5 host package from [ADR 0002](../../docs/adr/0002-unified-game-cinema-companion.md) providing export target profiles, thin iOS/Android/Web host adapters and resident PBR emitters, an NDA-clean Console HAL seam, a Pure Blood `wasm32-unknown-unknown` cdylib entry, and atomic offline staging under `[.Env, .Fs, .Stdio]` (zero `.Process`, zero `.Net`).

## Target and emitter map

| Area | Modules | Purpose |
| --- | --- | --- |
| Target profiles | [`targets.blood`](targets.blood) | Nine `ExportTarget` profiles (`windows-x64`, `macos-arm64`, `linux-x64`, `ios-arm64`, `android-arm64`, `web-wasm`, `xbox-gdk`, `ps5`, `switch2`), Blood `0.0.30` cross triples, GPU backends, texture formats (`Bc7`, `Astc4x4`, `Etc1sBasis`), and `blood build` recipes |
| Web WASI + WebGPU | [`wasi_web_host.blood`](wasi_web_host.blood) + `web/` (`wgsl_shader`, `fx_shaders`, `world_codec`, `world_renderer`, `wasi_runtime`, `input_map`, `renderer_and_host`) | `floki game web-bundle` browser host for `wasm32-wasip1`: zero-CDN HTML5/WGSL with inline data favicon, SHA-256 WASM pin, O(1) JSPI + `SharedArrayBuffer`/Worker WASI over `FLKW`, resident `S3DC`/`S3DF` OpenPBR + 8-layer Reverse-Z PCF shadows (isolated empty `@group(1)` shadow pipeline layout) + shadow-occluded spotlight volumetric haze + MikkTSpace + SH9/IBL + `LookBin` + Lagarde wetness/SSS + decoupled `scene_extent -> present_extent` retro optics (vertex snap, affine UV, nearest point sampling, `NearestSharp`/`CrtScanline`/`Bilinear`, RGB555/666 Bayer) + Narrow-Range SSFR fluid + GPU VFX + `Sprite2dBatch` + native-`present_extent` Chlumsky MSDF HUD + `rgba16float` HDR post-FX (linearized AgX/ACES/Neutral), guarded pointer-lock look, opt-in async readback, 48 kHz WebAudio |
| iOS Metal 3 | [`ios_host.blood`](ios_host.blood), [`ios_bundle.blood`](ios_bundle.blood) + `ios/` (`controller`, `input`, `metal`, `shader`) | Safe-area/touch/thermal/`AVAudioEngine` contract; emits `FlokiGameBridge.h` + `FlokiIosHost.m` (Metal 3 EDR `RGBA16Float`, `CADisplayLink`, resident `MTLBuffer`/`MTLTexture` ASTC/RGBA8, 3-frame ring, 4-layer Reverse-Z PCF shadows + shadow-occluded spotlight volumetric haze, OpenPBR/`LookBin` + Lagarde wetness/SSS + decoupled `scene_extent -> present_extent` retro optics (`[[center_noperspective]]` affine UV, `filter::nearest`, RGB555/666 Bayer) + Narrow-Range SSFR fluid + GPU VFX + `Sprite2dBatch` + native-`present_extent` Chlumsky MSDF HUD + linearized AgX/ACES/Neutral post-FX, portrait-fit status telemetry, touch/`GCExtendedGamepad` look); Mach-O `LC_LOAD_DYLIB` and `.xcarchive` validators |
| Android GLES 3.0 | [`android_host.blood`](android_host.blood), [`android_bundle.blood`](android_bundle.blood) + `android/` (`activity`, `controls`, `digest`, `gles`, `input`, `label`, `shading`, `sound`, `world`) | `ANativeWindow`/AAudio 48 kHz contract; emits `AndroidManifest.xml`, `NativeActivity` + EGL/GLES 3.0 + AAudio host (60 B VBO/IBO, ASTC/sRGB/RGBA8 mips, `std140` UBOs, scissored 2048x2048 2x2 `GL_DEPTH_COMPONENT24` PCF shadow atlas + shadow-occluded spotlight volumetric haze, Lagarde wetness/SSS + decoupled `scene_extent -> present_extent` retro optics + GLES3 point samplers + Narrow-Range SSFR fluid FBO ping-pong + GPU VFX + `Sprite2dBatch` + native-`present_extent` Chlumsky MSDF HUD + `GL_R11F_G11F_B10F` HDR linearized AgX/ACES/Neutral post-FX), and `BundleConfig.json` (`PAGE_ALIGNMENT_16K`); ELF64 16 KB `PT_LOAD`, APK v2/v3, `.aab`, and `versionCode` auditors |
| Web probe and cdylib | [`web_host.blood`](web_host.blood), [`wasm_entry.blood`](wasm_entry.blood) | Zero-CDN 1x1 WebGPU staging probe (`staging_device_probe`, `sceneRendered: false`) and `@export` `wasm32-unknown-unknown` cdylib (`floki_wasm_*`) |
| Console HAL | [`console_hal.blood`](console_hal.blood) | NDA-clean Layer 5 `ConsoleHost` (`XboxGdk`, `PlayStation5`, `Switch2`) for swapchains, profiles, save quotas, isolated scratch-slot certification (`__floki_cert_scratch_*.sav`), haptics, and suspend/resume |
| Offline staging | [`exporter.blood`](exporter.blood) | Atomic `stage_export` writer backing `floki export TARGET WORLD.json\|WORKSPACE_DIR OUT_DIR [--opt z\|3] [--lto full\|thin]` with SHA-256 readback (`staging_status: "offline_staged_only"`) |

## Canonical resident world wire and native hosts

Web (WASI + WebGPU), iOS (Metal 3), and Android (GLES 3.0) share one unversioned binary wire contract:

- **`FLKW` (`0x574B4C46`) framing:** 16-byte little-endian header (`magic`, `kind`, `flags`, `payload_len`, Castagnoli `CRC32C`) with commands `CMD_CATALOG_SYNC` (`1`), `CMD_STEP_AND_PRESENT` (`2`), `CMD_PRESENT` (`3`), `CMD_QUIT` (`4`) and responses `MSG_READY` (`0x8001`: `level_index: u64`, `seed: u64`, `tick_limit: u64`, 64-byte `plan_sha256`, raw bindings), `MSG_CATALOG_DELTA` (`0x8002`), `MSG_FRAME` (`0x8003`), `MSG_DONE` (`0x8004`), `MSG_ERROR` (`0x80FF`).
- **`S3DC` (`0x43443353`) resident catalog delta:** Uploaded once on load or revision bump (`base_rev == 0` resets tables; steady-state frames upload `0 B` static geometry/textures). Carries 60 B `Vertex3d` meshes, textures (`InlineRaw`, `AssetResource`, `ProceduralPbr`), 136 B OpenPBR + `LookBin` materials, 180 B `Environment` (sky, IBL, SH9, fog), and 60 B `PostFxProfile`.
- **`S3DF` (`0x46443353`) per-frame delta:** Carries `Camera3d`, up to 64 `Light3d` entries (directional, spot, point), `DrawInstance` transforms, `skin_palette` joints, environment/post-FX overrides, optional Wave G7 flags for decoupled `scene_extent` + `GpuRetroOptics` + `GpuWetnessParams` (bit `4`), `FluidSplatBatch` Narrow-Range SSFR splats and optical preset (bit `8`), and `GpuVfxBatch` particles, `Sprite2dBatch` quads, and crisp native-`present_extent` Chlumsky MSDF HUD quads (bit `16`), plus up to 4,096 overlay rects, a 4,096-byte UTF-8 HUD, and batched 48 kHz stereo PCM16LE (`count * 200` frames).
- **6-export native C-ABI:** Both iOS (`FlokiGameBridge.h`) and Android (`dlsym`) bind `floki_game_open`, `floki_game_bindings`, `floki_game_catalog`, `floki_game_step`, `floki_game_frame`, and `floki_game_close`, batching due 240 Hz ticks per refresh with accumulated look deltas (`look_dx`, `look_dy`), syncing catalog only on revision bumps, and reading `MSG_FRAME` into a reusable `256 KiB` buffer.

## Packaging and offline export invariants

- **CLI staging (`floki export TARGET WORLD.json|WORKSPACE_DIR OUT_DIR`):** Writes `target-profile.json`, `build-recipe.json`, target manifests (`index.html`, `present.wgsl`, and `world.fpak.json` for `web-wasm` with `web_runtime_role: "staging_device_probe_no_scene_render"`; `ios-surface.json`; `android-surface.json`; `desktop-surface.json`; or `console-hal-checklist.json`), and readback-verified `export-manifest.json`. See [pkg/cli/README.md](../cli/README.md).
- **Android APK/AAB checks:** Pass the same `AndroidBundleConfig` to `verify_android_apk` and `verify_android_aab` that generated the project (`BundleConfig.json` sets `PAGE_ALIGNMENT_16K`). Scheme block IDs and JAR names are structural checks (`cryptographic_signature_verified: false`); run `apksigner verify --verbose` and JAR verification separately.
- **iOS `.xcarchive` checks:** Staging and readback require an exact match between the Mach-O deployment target and `MinimumOSVersion`, including the patch component.

## Compiling the WASM target locally

Keep generated `.wasm` artifacts outside Git:

```sh
blood --frozen --read-only-store build floki_mobile_web --target wasm32-unknown-unknown --emit cdylib --opt z --lto full -o ../floki_demo.wasm
```

## Multi-platform export and Console HAL verification

[`g6_export_proof_tests.blood`](g6_export_proof_tests.blood), [`exporter_tests.blood`](exporter_tests.blood), [`wasi_web_host_tests.blood`](wasi_web_host_tests.blood), and [`world_emitters_tests.blood`](world_emitters_tests.blood) verify readback SHA-256 parity across all nine `ExportTarget` profiles, WebGPU shell invariants (`index.html`, `present.wgsl`, `world.fpak.json`, zero CDN links, physical extent `<= 8192`), canonical `FLKW`/`S3DC`/`S3DF` emitters across WebGPU/iOS/Android, WASM determinism, and isolated scratch-slot Console HAL certification across `XboxGdk`, `PlayStation5`, and `Switch2`.

```sh
blood --frozen --read-only-store test pkg/mobile_web --engine native
blood --frozen --read-only-store test --release --engine native pkg/mobile_web/g6_export_proof_tests.blood pkg/mobile_web/world_emitters_tests.blood
```
