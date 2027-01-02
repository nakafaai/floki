# Source and ABI inventory

## Workspace and locked package boundary

Floki pins Blood `0.0.30` in [workspace.blood](../workspace.blood) and locks 23 official packages at `c28f09053cb2fdabfd3bd6ee6aa8222ad3614309` in [package.lock](../package.lock) (`source: .Blood`). Of 50 workspace packages, 40 declare `caps: []` (Layers 0-4) and 10 Layer 5 host packages carry minimal host capabilities (`floki_verify` and `floki_film_host` take only `[.Fs, .Stdio]`). [`floki check-dag`](../pkg/cli/dag.blood) enforces 227 direct grants and 19 negative controls; [`floki check-arch`](../pkg/cli/arch/audit.blood) verifies zero drift across [ARCHITECTURE.md](../ARCHITECTURE.md), `workspace.blood`, all 50 `package.blood` manifests, and the 6-layer topological DAG.

Blood [checks every path forwarding FFI authority](https://github.com/anomalyco/blood/blob/v0.0.30/compiler/drive/packages/cli/authority.blood#L838-L857), including through `floki_render` and `floki_vfx`. `floki_verify` depends on neither `floki_render` nor any FFI edge. Independent [Metal film clients](../pkg/film_metal/README.md) grant FFI only through [`floki_metal`](../pkg/metal/README.md#use-a-frozen-git-dependency).

| Locked package | Consumers | Contract |
| --- | --- | --- |
| `abi` | [Core](../pkg/core/package.blood), [Ink](../pkg/ink/package.blood), [Graph](../pkg/graph/package.blood), [Deformable](../pkg/deformable/package.blood), [Visibility](../pkg/visibility/package.blood), [Cloth XPBD](../pkg/cloth_xpbd/package.blood), [GPU](../pkg/gpu/package.blood) | Derives scalar C/HLSL/Metal ABI headers in Pure Blood with zero native files |
| `audio`, `color`, `math`, `timeline` | [Core](../pkg/core/clock.blood), [Math](../pkg/math/package.blood), [Audio](../pkg/audio/package.blood), [Interop](../pkg/interop/package.blood), [Ink](../pkg/ink/package.blood), [Graph](../pkg/graph/package.blood), [Rig](../pkg/rig/package.blood), [Render](../pkg/render/npr_pipeline.blood), [Engine2D](../pkg/engine2d/package.blood), [Deformable](../pkg/deformable/package.blood) | PCM/AAC without `.Fs`, sRGB decode, vector math, checked frame-to-ns (`f64` cameras/rigs, wide integer/`std.bigint` clocks, studio 48 kHz mixer, and bounded PNG codecs stay local) |
| `gpu` | [Film Pass](../pkg/film_pass/package.blood) | Retained plate cache index (`LruIndex`, `CacheKey`, `FrameRing`), `caps: []`, zero FFI |
| `verify`, `zip` | Test targets ([Verify](../pkg/verify/package.blood), [GPU](../pkg/gpu/dx/compute/properties_tests.blood), [Companion](../pkg/companion/package.blood), [CLI archive tests](../pkg/cli/game/archive_tests.blood)) | Property checks and ZIP cross-check for streaming 64 KiB [archive writer](../pkg/cli/game/archive.blood); test-only |
| `html`, `crypto`, `jwt`, `ratelimit`, `image` | [Companion](../pkg/companion/package.blood) | Sealed HTML, grants, budgets, PNG decode (`caps: []`; grant issuer supplies `crypto.Unaudited`) |
| `jsonrpc`, `mcp` | [CLI](../pkg/cli/package.blood) | Modern MCP `2026-07-28` stdio surface (`caps: []`) |
| `http`, `http.tls`, `tls`, `tls.io`, `schedule` | [Companion](../pkg/companion/package.blood) | Loopback server and optional TLS 1.3 (`tls.Unaudited` at CLI preview root); zero daemon subprocesses |
| `watch`, `walk`, `git.config` | Companion (`watch -> walk` is the sole transitive grant) | Upstream FFI with zero C sources (`watch`: `Clock/Env/Fs`; `walk`: `Env/Fs`; `git.config`: `[]`) |

[`dag_manifest.blood`](../pkg/cli/dag_manifest.blood) restricts `.Process` to `http`/`http.tls` and `floki_cli -> floki_companion`. Blood `0.0.30` TLS, WebSocket handshake, and JWT crypto are pre-alpha unaudited facilities for private loopback use.

## Runtime, host, and film boundaries

- **Game player and desktop stream:** [`floki_player`](../pkg/player/package.blood) (`[.Env, .Fs, .Stdio]`) depends only on `floki_core` and `floki_title`; generated `rules` stays `caps: []`. [CLI game commands](../pkg/cli/game/commands.blood) hash the compiler ([`compiler.blood`](../pkg/cli/game/compiler.blood)) into [v3 build receipts](../pkg/cli/game/build_receipt.blood) (`BLOOD_TOOLCHAIN=local`). The [desktop stream](../pkg/cli/game/stream.blood) drives verified `--agent` records (`ready ... bindings_hex=`, `frame`, `step_frame`, `done`, `quit`) decoded by [`floki_player`](../pkg/player/bindings.blood), checking 200-frame stereo ticks ([`timeline.blood`](../pkg/cli/game/timing/timeline.blood)) while keeping window/GPU/audio handles in the host. The [generated bridge](../pkg/cli/game/native/bridge.blood) exports only `floki_game_open`, `floki_game_advance`, `floki_game_frame`, `floki_game_bindings`, and `floki_game_close`. [Offline jobs](../pkg/cli/game/job_policy.blood) admit only `new`, `cook`, `import`, `package`, `deck-audit`, and `frame-diff` via explicit `game job run`.
- **Generic host and standalone runtime:** [`floki_host`](../pkg/host/package.blood) (`[.Env, .Fs, .Stdio]`, zero FFI) hosts `TitleRuntime`, `DesktopHost`, `DesktopScene`, `.fpak`, and `FpsHost` ([pkg/host/README.md](../pkg/host/README.md)). [`floki_runtime`](../pkg/runtime/package.blood) (`[.Env, .Fs, .Stdio]`, zero `.Process`/`.Net`) is the slim single-binary Layer 5 standalone shipping runtime with Windows PE `VERSIONINFO`, `-Wl,/SUBSYSTEM:WINDOWS`, static `libvcruntime` (zero `VCRUNTIME140.dll`), and System32-pinned `SHGetKnownFolderPath` (`shell32.dll`), `CoTaskMemFree` (`ole32.dll`), and headless-guarded `MessageBoxW` (`user32.dll`) ([pkg/runtime/README.md](../pkg/runtime/README.md)).
- **Mobile, Web, and XR edges:** Generators emit [Android C/JNI/GLES3/AAudio](../pkg/mobile_web/android_host.blood), [iOS Objective-C/Metal/AVAudioEngine](../pkg/mobile_web/ios_host.blood), and [Web WASI JS](../pkg/mobile_web/wasi_web_host.blood) into downstream app workspaces (audit and build emitted platform apps separately). [`floki_xr`](../pkg/xr/package.blood) (`[.Env, .Fs, .Stdio]`) links `kernel32`/`dl` + `@indirect` for Windows x64 OpenXR 1.1 (`XR_KHR_D3D11_enable` swapchains).
- **Film stack:** [`floki_film`](../pkg/film/package.blood) and [`floki_film_show`](../pkg/film_show/package.blood) carry `caps: []` and zero FFI. [`floki_film_gpu`](../pkg/film_gpu/package.blood) (`caps: []`, Windows `kernel32` + `@indirect`, `std.os.target() is .Windows`) owns Windows F1-F5 D3D12/DXR/compute/6-slot NVENC execution and live host layers ([pkg/film_gpu/README.md](../pkg/film_gpu/README.md)). [`floki_mtl`](../pkg/internal/mtl/package.blood) (repo-private) and [`floki_metal`](../pkg/metal/package.blood) (`objc`/`Foundation`/`Metal`, zero `@indirect`/callbacks) back [`floki_film_metal`](../pkg/film_metal/README.md). [`floki_film_host`](../pkg/film_host/package.blood) (`[.Fs, .Stdio]`, empty FFI root) stages via [`pkg/cli/film/sdk.blood`](../pkg/cli/film/sdk.blood) (`std.Unsafe`, `GpuHost`, [`FilmDeviceLive`](../pkg/film_host/deliver/device.blood)) for Windows DXR/NVENC and Apple Silicon Metal 3 + zero-copy `420v` NV12 VideoToolbox delivery ([pkg/film_host/README.md](../pkg/film_host/README.md)).

## Platform driver and host FFI boundaries

### Windows Direct3D 12 presenter, compute, and audio

CLI player modes (`floki game view`/`play`) and offscreen inspection run exclusively on Direct3D 12 [`DxWorldPresenter`](../pkg/gpu/dx/present/presenter.blood) (`DesktopGpuHost` in [`../pkg/gpu/desktop/calls.blood`](../pkg/gpu/desktop/calls.blood)). [`../pkg/gpu/desktop/canvas/pipeline.blood`](../pkg/gpu/desktop/canvas/pipeline.blood) lowers 3D worlds and 2D HUD frames onto canonical [`pkg/gpu/world/`](../pkg/gpu/world/hlsl.blood) HLSL compiled in memory (`dxcompiler.dll` SM 6.6 DXIL with `d3dcompiler_47.dll` SM 5.1 DXBC fallback). Offscreen [`DesktopReadback`](../pkg/gpu/desktop/readback.blood) waits on `ID3D12Fence` and strips 256-byte staging pitches into tight RGBA8 rows.

Windows DLL loading routes through [`../pkg/gpu/win_loader/system.blood`](../pkg/gpu/win_loader/system.blood) (`LoadLibraryExW` + `LOAD_LIBRARY_SEARCH_SYSTEM32`) over 9 allowlisted System32 DLLs (`kernel32.dll`, `dxgi.dll`, `d3d12.dll`, `d3dcompiler_47.dll`, `nvEncodeAPI64.dll`, `user32.dll`, `ole32.dll`, `advapi32.dll`, `xinput1_4.dll`). [DirectCompute queues](direct-compute.md) ([`device.blood`](../pkg/gpu/dx/compute/device.blood), [`pins.blood`](../pkg/gpu/dx/compute/pins.blood)) and WASAPI stereo audio ([`audio.blood`](../pkg/gpu/desktop/sound/audio.blood), [`audio_calls.blood`](../pkg/gpu/desktop/sound/audio_calls.blood), `CoInitializeEx`/`CoUninitialize`/`CoCreateInstance` from `ole32.dll`) share this `@indirect` grant.

### Vulkan 1.4 and POSIX Linux dynamic loader

[`../pkg/gpu/package.blood`](../pkg/gpu/package.blood) links `dl` on Linux and admits POSIX `dlopen`/`dlsym`/`dlclose`/`dlerror` ([`dynamic_loader.blood`](../pkg/gpu/desktop/dynamic_loader.blood)). [`VkWorldPresenter`](../pkg/gpu/vk/present/presenter.blood) and [`wsi.blood`](../pkg/gpu/vk/present/wsi.blood) load `libvulkan.so.1` dynamically; Linux hosts ([`display_live.blood`](../pkg/gpu/desktop/linux/display_live.blood), [`audio_live.blood`](../pkg/gpu/desktop/linux/audio_live.blood), [`evdev_live.blood`](../pkg/gpu/desktop/linux/evdev_live.blood)) resolve Wayland/XCB/xkbcommon/PipeWire/ALSA via `dlopen` and `/dev/input/event*` via `std.os.Libc`. [Vulkan compute](vulkan-compute.md) ([`execute.blood`](../pkg/gpu/vk/compute/execute.blood), [`artifact.blood`](../pkg/gpu/vk/compute/artifact.blood)) pins Slang source, reflection, and SPIR-V 1.6 built by [`scripts/compile_slang.blood`](../scripts/compile_slang.blood).

### Apple host calls

[`../pkg/gpu/package.blood`](../pkg/gpu/package.blood) links `objc` and 11 Apple frameworks (`Foundation`, `AppKit`, `QuartzCore`, `Metal`, `CoreVideo`, `CoreMedia`, `IOSurface`, `VideoToolbox`, `AudioToolbox`, `CoreFoundation`, `CoreGraphics`), splitting selectors with [`../pkg/internal/mtl/package.blood`](../pkg/internal/mtl/package.blood) (zero Objective-C files, blocks, or runtime class registrations):

- **AppKit and Metal 3.1 TBDR (`AppleWorldPresenter`):** [`appkit.blood`](../pkg/gpu/apple/present/appkit.blood) and [`presenter.blood`](../pkg/gpu/apple/present/presenter.blood) drive `NSApplication`, `NSWindow`, retained `CAMetalLayer`, and fused memoryless `R32Uint`/`Depth32Float` TBDR passes via typed Objective-C sends.
- **Counters, VideoToolbox, AudioToolbox:** Shared events, `MTLCounterSampleBuffer` timestamps (verify [device counter support](https://developer.apple.com/documentation/metal/confirming-which-counters-and-counter-sets-a-gpu-supports) separately from command completion), Mach timebase pairing, [`apple_probe.Renderer`](../pkg/gpu/apple/render/renderer.blood) (`MTLDevice.name` 255 B copy), [BGRA / zero-copy `420v` NV12 VideoToolbox](videotoolbox.md) ([`abi.blood`](../pkg/gpu/apple/encode/abi.blood), [`nv12_surface.blood`](../pkg/gpu/apple/encode/nv12_surface.blood)), and AudioToolbox `AudioQueue` ([`apple_audio.blood`](../pkg/gpu/desktop/sound/apple_audio.blood), callback signals dispatch semaphore only).

## Licenses and pure Blood source boundary

Dual-licensed under [MIT](../LICENSE-MIT) or [Apache-2.0](../LICENSE-APACHE). All 12 historical native C, Objective-C, header, HLSL, and Slang files (`floki_metal.{h,m}`, `floki_d3d12.c`, `floki_nvenc_abi.h`, `floki_shaders.hlsl`, `floki_vk_rt.{c,h}`, `floki_vk_abi.h`, `vk_device.h`, `vk_geometry.h`, `vk_rt_selftest.c`, `floki_npr.slang`) were retired after the 107-case parity review across Vulkan (41), D3D12 (33), and Metal (33).

[`floki audit-source`](../pkg/cli/README.md#audit-source-types-and-package-grants) ([`source_audit.blood`](../pkg/cli/source_audit.blood)) enforces `only_blood_sources: true`, `native_source_files: []`, **59 exact Git blob pins** (50 package manifests, `workspace.blood`, `package.lock`, `blood-lint.json` with `allow: []` / `lexicon: true` / explicit `affine` handles, `LICENSE-APACHE`, `LICENSE-MIT`, [`scripts/compile_slang.blood`](../scripts/compile_slang.blood), [`scripts/metal_client.blood`](../scripts/metal_client.blood), [`scripts/metal/main.blood`](../scripts/metal/main.blood), [`scripts/metal/frame_tests.blood`](../scripts/metal/frame_tests.blood)), and **18 pinned artwork blobs** (4 [Helio](helio.md) PNGs, 2 wordmarks [dark](assets/floki-dark.svg)/[light](assets/floki-light.svg), 3 [film study](film-studies.md) DXR PNGs [Spindrift](assets/spindrift.png)/[Cinder](assets/cinder.png)/[Patina](assets/patina.png), and 9 [showcase](showcase.md#continuous-loops) WebPs: [signal](assets/floki-signal.webp), [warden](assets/floki-warden.webp), [press](assets/floki-press.webp), and 6 [physics studies](showcase.md#physics-studies); MP4s in [Releases](https://github.com/nakafaai/floki/releases/tag/v0.2.0)).

| Owner | Active Pure Blood implementation | Retired native files |
| --- | --- | --- |
| Core | [`pkg/core/ffi.blood`](../pkg/core/ffi.blood), [`frame_packet.blood`](../pkg/core/frame_packet.blood) | None |
| Windows GPU | [`DxWorldPresenter`](../pkg/gpu/dx/present/presenter.blood), [`DxFrameRenderer`](../pkg/gpu/dx/frame/renderer.blood), [`DxFrameEncoder`](../pkg/gpu/dx/video/encoder.blood), [`DxCompute`](../pkg/gpu/dx/compute/batch.blood), [`world/hlsl.blood`](../pkg/gpu/world/hlsl.blood) | `floki_d3d12.c`, `floki_nvenc_abi.h`, `floki_shaders.hlsl` |
| Apple GPU | [`AppleWorldPresenter`](../pkg/gpu/apple/present/presenter.blood), [`apple_probe.Renderer`](../pkg/gpu/apple/render/renderer.blood), [`FrameEncoder`](../pkg/gpu/apple/stream/encoder.blood), [`world/metal.blood`](../pkg/gpu/world/metal.blood) | `floki_metal.h`, `floki_metal.m` |
| Vulkan GPU | [`VkWorldPresenter`](../pkg/gpu/vk/present/presenter.blood), [`VkFrameRenderer`](../pkg/gpu/vk/render/renderer.blood), [`VkChain`](../pkg/gpu/vk/compute/execute.blood), [`scripts/compile_slang.blood`](../scripts/compile_slang.blood) | `floki_vk_rt.{c,h}`, `floki_vk_abi.h`, `vk_device.h`, `vk_geometry.h`, `vk_rt_selftest.c`, `floki_npr.slang` |

## Pure Blood v1 driver boundary

[`pkg/gpu/driver.blood`](../pkg/gpu/driver.blood) exposes `GpuSession` and `GpuHost` over Pure Blood D3D12/NVENC, Metal 3/VideoToolbox, and Vulkan 1.4. The historical 107-case comparator ([`parity_plan.blood`](../pkg/cli/parity_plan.blood), [`parity_check.blood`](../pkg/cli/parity_check.blood)) remains for pre-retirement books; on active trees (`only_blood_sources: true`), `floki parity-plan` emits zero sources and `floki audit-parity` rejects vacuous checks.

| Target | Cases | Verified scope before retirement |
| --- | ---: | --- |
| Vulkan | 41 | 16 host calls, 13 exports, 10 common controls, missing loader, video rejection |
| D3D12 | 33 | 16 host calls, 10 common controls, 5 video cases, COM ownership, failed `HRESULT` |
| Metal | 33 | 16 host calls, 10 common controls, 5 video cases, cross-thread callbacks, lifetimes |

### Compare a replacement

Historical 107-case procedure used before retiring the 12 native source files (active `main` ships `only_blood_sources: true`, `native_source_files: []`):

1. Preserve exact UTF-8 `git ls-tree` output and line endings; the plan digest hashes compact Blood JSON over tree digest, grants, and cases.
2. Run reference and candidate builds on identical inputs, keeping device/driver/toolchain/raw traces and normalized digests.
3. Exercise every host/library entry, common controls (layout, stale handles, overflow, memory bounds, device loss, barrier order, hit/miss, wide/portrait sequences), and video controls (H.264/HEVC, dual drain, failure, cancellation).
4. Freeze the reference book (`version: 1`, `role`, `plan_sha256`, `runs` carrying `backend`/`device_sha256`/`environment_sha256`/`binary_sha256`/`observations` with unique `name`/`input_sha256`/`result_sha256`/`trace_sha256` lowercase SHA-256 digests; [`parity_check.blood`](../pkg/cli/parity_check.blood)) before retiring sources (`--backend` sets `complete_plan: false`).

## Release review

Audit commit SHA, Blood `0.0.30` compiler/stdlib, `package.lock`, `floki audit-source`, `floki check-arch`, `floki provenance`, generated mobile/web outputs, device evidence, and vendor SDK rights independently.
