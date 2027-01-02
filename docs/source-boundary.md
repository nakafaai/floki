# Source and ABI inventory

## What the repository ships

The film application depends directly on the GPU driver. Blood [checks each path that forwards FFI authority](https://github.com/anomalyco/blood/blob/v0.0.30/compiler/drive/packages/cli/authority.blood#L838-L857), including the path through the renderer. The verifier (`floki_verify`) depends on neither `floki_render` nor any FFI edge and declares only file and terminal access to read and report evidence. The driver owns the hardware operations. The staged application grants native access to `floki_gpu` and `floki_film_host`. Both packages use the internal Metal bindings. Independent [Metal film clients](../pkg/film_metal/README.md) use the typed executor and grant it through `floki_metal` instead.

Floki's [workspace](../workspace.blood) pins Blood 0.0.30. The [lock](../package.lock) fixes the Git revision and content digest of 23 official packages from this release at `c28f09053cb2fdabfd3bd6ee6aa8222ad3614309`. Direct imports use `source: .Blood`. Of the 50 workspace packages, 40 declare empty host capabilities. The film host and verifier declare only file and terminal access. The [DAG check](../pkg/cli/dag.blood) enforces 227 direct dependency grants and runs 19 negative controls, and [`floki check-arch`](../pkg/cli/arch/audit.blood) verifies zero drift between [ARCHITECTURE.md](../ARCHITECTURE.md), `workspace.blood`, every package manifest's capability set, and the 6-layer topological dependency graph.

| Package | Consumer | Contract |
| --- | --- | --- |
| `abi` | [Core](../pkg/core/package.blood), [Ink](../pkg/ink/package.blood), [Graph](../pkg/graph/package.blood), [Deformable](../pkg/deformable/package.blood), [Visibility](../pkg/visibility/package.blood), [Cloth XPBD](../pkg/cloth_xpbd/package.blood) and [GPU](../pkg/gpu/package.blood) | Derive declarations from the scalar records shared with native code. The standalone [visibility shaders](../pkg/visibility/README.md) and [cloth XPBD shaders](../pkg/cloth_xpbd/shaders.blood) live in Pure Blood and add zero native files. |
| `audio` | [Audio](../pkg/audio/package.blood) and [Interop](../pkg/interop/package.blood) | Mix PCM and encode AAC packets without giving the codec filesystem access. |
| `math` | [Math](../pkg/math/package.blood), [Ink](../pkg/ink/package.blood), [Engine2D](../pkg/engine2d/package.blood), [Graph](../pkg/graph/package.blood), [Rig](../pkg/rig/package.blood), [Deformable](../pkg/deformable/package.blood) and [Audio](../pkg/audio/package.blood) | Evaluate camera transforms, vector geometry, glyph curves and signal processing. |
| `timeline` | [Core](../pkg/core/clock.blood) | Convert between frame boundaries and nanoseconds with checked arithmetic. Preserve direct frame-to-sample conversions to avoid rounding twice. |
| `color` | [Core](../pkg/core/package.blood), [Ink](../pkg/ink/package.blood) and [Renderer](../pkg/render/npr_pipeline.blood) | Decode sRGB samples to linear light while matching the shader breakpoint for floating-point inputs. |
| `gpu` | [Film Pass](../pkg/film_pass/package.blood) | Retained plate cache index (`LruIndex`, `CacheKey`, `FrameRing`, `CacheHeader`) with `caps: []` and zero FFI. |
| `verify` | [Clock tests](../pkg/verify/package.blood) and [GPU tests](../pkg/gpu/dx/compute/properties_tests.blood) | Exercise clock arithmetic, FLIP group indexing, and rounded buffer budgets across arbitrary epoch offsets. Only test targets depend on this package. |
| `html`, `crypto`, `jwt`, `ratelimit`, `image` | [Companion](../pkg/companion/package.blood) | Sealed markup, grants, budgets and pixel validation. Empty package grants. `jwt` depends on `crypto`; its signing and verification functions need the `crypto.Crypto` capability, and the Companion grant issuer supplies the `crypto.Unaudited` layer. |
| `jsonrpc`, `mcp` | [CLI](../pkg/cli/package.blood) | Agent messages and catalog. Empty grants. The stdio MCP surface serves only the modern 2026-07-28 profile. |
| `http`, `http.tls` | Companion | Clock, Fs, Net, Process, Random and Scheduler match the tagged manifests. TLS entry points also name the `tls.Tls` capability. CLI passes these capabilities plus Env and Stdio to Companion. The daemon runs no subprocesses. |
| `tls`, `tls.io`, `schedule` | Companion | Fs for trust roots, Fs and Net for records, Clock for schedules. TLS server, handshake and stream operations need the `tls.Tls` capability. The CLI preview root supplies the `tls.Unaudited` layer and Companion opens `tls.Server` values through it. |
| `watch`, `walk`, `git.config` | Companion via watch | Clock, Env and Fs for watch. Only Env and Fs reach walk. Both have upstream FFI declarations and zero C sources. The Git config parser has no capabilities. |
| `zip` | [Game archive checks](../pkg/cli/game/archive_tests.blood) | Independently encodes and decodes the reference ZIP in tests. The [distribution writer](../pkg/cli/game/archive.blood) streams stored entries in 64 KiB chunks and verifies the stored bytes in a second bounded pass before reporting its digest. |

Companion also imports `verify` only in tests. The only transitive workspace grant is `watch -> walk`. The [DAG check](../pkg/cli/dag_manifest.blood) rejects Process propagation beyond the two HTTP packages and CLI's Companion edge. The [source inventory](../pkg/cli/source_audit.blood) pins the exact manifests and lock. Blood 0.0.30 gates TLS through `tls.Tls` and JWT cryptography through `crypto.Crypto`. Floki supplies the pre-alpha `tls.Unaudited` layer at the CLI preview root and `crypto.Unaudited` in the Companion grant issuer. Blood's cryptography, WebSocket handshake and TLS remain unaudited pre-alpha facilities for private experiments.

[Ink](../pkg/ink/README.md) binds both words of a scoped [core](../pkg/core/README.md) identifier to a [visibility](../pkg/visibility/README.md) chart. Its [manifest](../pkg/ink/package.blood) grants no host capabilities. Visibility remains independent of core, and the surface binding uses the existing 32-byte depth tag.

### Why some operations stay local

- **Image interchange.** Interop keeps its [PNG profile](../pkg/interop/README.md) with bounded decompression and no new imports. Companion can compare lossless output with the independent Blood `image` decoder.
- **Geometry and timing.** The public [camera](../pkg/math/README.md) and rig calculations use `f64`. Substituting the single-precision vectors and curves in `math` and `motion` would change rounding. Scalar interpolation uses `std.f64`. Clock intervals include a zero numerator and sometimes require products wider than 128 bits. The [clock](../pkg/core/clock.blood) uses wide integer operations with a `std.bigint` fallback.
- **Rendering.** Replacing the authored noise and material equations with `noise` and `materials` would change the reference shading. The generic `gpu` contracts and the WGSL fragment front end in `shader` do not describe the current Slang compute bindings or native device lifetimes. A device session owns in-flight commands and readback. A general idle resource `pool` cannot decide when a fence has completed.
- **Data and tests.** Floki's audio mixer stays local for 48 kHz studio mixes, BS.1770 metering and zero-I/O memory operation, leaving file access to host entries. The engine's graphs retain ordered inputs and scene identities beyond generic `graph` traversal. The `verify` library supports model testing. The checks in [Floki verify](../pkg/verify) measure framing, motion and media directly.

### Game player and trusted projects

The [player](../pkg/player/package.blood) depends only on `floki_core` and `floki_title`. Its `Fs`, `Stdio` and `Env` grants cover arguments, terminal input, action logs and state traces. The title package and generated `rules` package have empty host capabilities. In the [starter](../pkg/cli/game/scaffold.blood), `rules` owns the level and collision boundary. The `playable` package supplies the physical bindings, picture and audio for both the executable and native session.

Run [project commands](../pkg/cli/game/commands.blood) only on trusted sources. The CLI uses `Env` and `Fs` to [resolve and hash the Blood executable](../pkg/cli/game/compiler.blood). It uses `Process` to check a project, [run its plan entry](../pkg/cli/game/source.blood), [compile the target](../pkg/cli/game/publish.blood) and [launch a verified desktop build](../pkg/cli/game/run.blood). Compiler children receive `BLOOD_TOOLCHAIN=local`. The [v3 build receipt](../pkg/cli/game/build_receipt.blood) records the compiler's byte count and SHA-256 separately from the version output digest. Rechecking the file between commands detects persistent changes. These checks do not authenticate the compiler or sandbox title code.

The [desktop stream](../pkg/cli/game/stream.blood) validates protocol 2 and decodes the title's [control bindings](../pkg/player/bindings.blood). The CLI maps host events to ordered actions. Only the host owns window and audio handles. Its [timeline](../pkg/cli/game/timing/timeline.blood) checks each 200-frame stereo interval against the title clock and tracks WASAPI lead and padding separately. Inspection requires no device. The Windows device modes use the existing D3D11 and WASAPI grants.

The [generated bridge](../pkg/cli/game/native/bridge.blood) declares only `floki_game_open`, `floki_game_advance`, `floki_game_frame`, `floki_game_bindings` and `floki_game_close`. The source check compares the manifest and module with the templates after normalizing CRLF. The project digest covers the original bytes. The app keeps the token on the creating thread and supplies the output buffer. The [session](../pkg/player/playback.blood) requires a complete frame copy before each advance. No pointer to title state crosses this boundary. The optional binding copy leases the same token without changing delivery state.

The generated [Android](../pkg/mobile_web/android_host.blood) and [iOS](../pkg/mobile_web/ios_host.blood) adapters share a [`FLKW`/`S3DC`/`S3DF` world decoder and scene validator](../pkg/mobile_web/android/world.blood), [BLAKE3 verification](../pkg/mobile_web/android/digest.blood) and [shader arithmetic](../pkg/mobile_web/android/shading.blood). The generators emit C with JNI, GLES 3 and AAudio or Objective-C with GameController, Metal and AVAudioEngine into the app workspace. Native OS bindings and shaders stay outside title packages. The APK and AAB inspectors report structural signing evidence only.

The [offline job policy](../pkg/cli/game/job_policy.blood) admits only `new`, `cook`, `import`, `package`, `deck-audit` and `frame-diff`. The [job CLI](../pkg/cli/game/jobs_cmd.blood) exposes its schema and operates on bounded [binary records](../pkg/cli/game/job_record.blood) with `Fs` and `Stdio`. Only an explicit `game job run` executes a queued operation. The game queue has no MCP endpoint, shell, compiler or device access.

### Generic host and slim standalone runtime libraries

The [host package](../pkg/host/package.blood) is the generic title runtime and desktop-host library with Fs, Stdio and Env capabilities. It declares no FFI symbols of its own, consumes the GPU platform-host contract, and opens no window or GPU frame. It hosts `TitleRuntime`, `DesktopHost`, `DesktopScene`, the HUD command stream, the 48 kHz audio ring, the verified `.fpak` loader, settings/save slots, telemetry, and the package-internal cross-OS `FpsHost`/`FpsControls` model. See [pkg/host/README.md](../pkg/host/README.md).

The [standalone runtime package](../pkg/runtime/package.blood) (`floki_runtime`) is the slim single-binary Layer 5 in-process game shipping host with `[.Env, .Fs, .Stdio]` capabilities and zero `.Process` or `.Net` grants. On Windows it sets native PE `VERSIONINFO` metadata (`windows: Windows { ... }`), `-Wl,/SUBSYSTEM:WINDOWS` (no console window flash), and static `libvcruntime` linking (eliminating `VCRUNTIME140.dll` from the PE import table so only OS-built-in Windows 10/11 system DLLs and UCRT remain). Its reviewed System32-pinned FFI boundary resolves only `SHGetKnownFolderPath(FOLDERID_LocalAppData)` (`shell32.dll`), `CoTaskMemFree` (`ole32.dll`), and headless-guarded `MessageBoxW` (`user32.dll`) via `LoadLibraryExW(..., LOAD_LIBRARY_SEARCH_SYSTEM32)`. See [pkg/runtime/README.md](../pkg/runtime/README.md).

### NPR rendering

The [renderer](../pkg/render/package.blood) imports GPU record types. Blood checks the GPU package's declared FFI when locking a Git consumer, so the renderer grants that dependency its binding access. Render itself exports no FFI and requires no raw memory. [Frame preparation](../pkg/render/npr_pipeline.blood) validates the backend, extent and parallel draw arrays and repairs edited streams without device access. [CLI production](../pkg/cli/production.blood) owns the linear GPU session and the [Windows parity test](../pkg/cli/production_tests.blood) exercises its submission and readback path.

### Physical film model

The [film package](../pkg/film/package.blood) depends only on `floki_core` with `caps: []`. It owns the [scene, lens, volume and lighting](../pkg/film/scene.blood) and [material definitions](../pkg/film/material.blood). The [renderer](../pkg/render/package.blood) and [GPU package](../pkg/gpu/package.blood) both import it directly. These edges grant no FFI or host capabilities. The GPU package owns [strip and transfer planning](../pkg/gpu/film/host/camera.blood) and [buffer packing](../pkg/gpu/film/host/rows.blood).

### Film GPU library

The [film_gpu package](../pkg/film_gpu/package.blood) is the Pure Blood generic film GPU session with `caps: []`. It provides the render-only `FilmGpuSession` and `FilmGpuHost` for `floki_ink.CompiledScene` opcode execution and RGBA8 readback (F1) plus visibility 3D BLAS/TLAS build, dispatch, sample and count readback and timing (F2) on Windows Direct3D 12. The generic HLSL kernels carry no show names or show-only passes, and the Metal ray-query visibility source is exposed through `floki_visibility`. The [Metal film package](../pkg/film_metal/README.md) records complete exposures through the [typed executor](../pkg/metal/README.md) and [pass contracts](../pkg/pass/README.md). Its Git dependency graph excludes both raw drivers. The Windows package uses Metal only in integration tests. Both backends use [shared film pass logic](../pkg/film_pass/README.md) for scene math, shader entries, timings, witness validation and retained plate indexing. See [pkg/film_gpu/README.md](../pkg/film_gpu/README.md).

The [VFX package](../pkg/vfx/package.blood) imports solver packets and indirect dispatch records from the GPU driver. Blood requires the FFI grant on that upstream edge for Git dependency resolution. No VFX code declares foreign calls.

The [typed pass manifest](../pkg/metal/package.blood) grants reflection, copied uploads, bounded texture reads and command timestamps. The [internal device manifest](../pkg/internal/mtl/package.blood) owns the operations shared with the platform driver. Both declare empty host capabilities and link only the Objective-C runtime, Foundation and Metal. Neither package imports the raw GPU driver, maps device memory, calls an indirect function or installs callbacks. Blood limits direct access to the internal dependency to the same repository and revision. The [external client guide](../pkg/metal/README.md#use-a-frozen-git-dependency) shows the required transitive grant.

### Film direction library

The [show package](../pkg/film_show/package.blood) has no host capabilities or FFI declarations. It depends only on the core, film, color and audio libraries. Scene descriptions and shutter instants cross this interface as typed values. The host owns the device lifecycle.

### Film host library

The [film host](../pkg/film_host/README.md) consumes `FilmShow`, `FilmParams` and exact shutter clocks from the direction library. It owns frame selection, the Windows DXR painter, the Apple Silicon Metal 3 capture and VideoToolbox delivery host (`metal_host.blood`, `metal/scene.blood`, `deliver/metal.blood`), capture, cache identity, receipts and delivery. Its [manifest](../pkg/film_host/package.blood) imports `floki_visibility`, `floki_ink`, `floki_pass`, `floki_mtl`, `floki_metal`, `floki_film_pass` and `floki_film_metal` alongside `floki_gpu`, `floki_render` and `floki_verify` so Apple Silicon Metal 3 still/sequence capture, shared-IOSurface `.MetalPair` VideoToolbox delivery and AudioToolbox probing run directly in Pure Blood without native C or Objective-C files. The host and the [verifier](../pkg/verify/README.md) declare `caps: [.Fs, .Stdio]`. Both read artifacts and emit reports. Only their tests request environment access. A consuming project grants the host file and terminal access directly and grants the verifier the same access through the host. This does not grant capabilities to the show.

The generated show and [direction library](../pkg/film_show/package.blood) have `caps: []`, no FFI grants and no `std.Unsafe`. The [generated application root](../pkg/cli/film/sdk.blood) supplies `std.Unsafe`, `floki_gpu.GpuHost` and the [FilmDeviceLive services](../pkg/film_host/deliver/device.blood). The film host's empty FFI symbol list declares no new foreign symbols. Its native adapters explicitly require raw memory authority for Windows DXR and NVENC and for Apple Silicon Metal, VideoToolbox and AudioToolbox operations. Blood checks this authority separately from file and terminal capabilities. Show code supplies scene, audio and proof values through `FilmShow`. It cannot open a device.

The CLI stages the host as a local workspace member. A fetched show can be checked independently. The [MOV muxer](../pkg/interop/README.md) and offline frame and delivery verifiers run without device access.

### Windows desktop player canvas and audio

The CLI player modes (`floki game view` / `floki game play`) consume the [GPU desktop canvas service](../pkg/gpu/desktop/calls.blood) with fixed DLL names and the System32 search flag. The Win32 and D3D11 calls use the reviewed indirect-call grant. No C or C++ source, import library, third-party SDK or external shader file is required. The [canvas pipeline](../pkg/gpu/desktop/canvas/pipeline.blood) and [3D raster pass](../pkg/gpu/desktop/scene3d/shader.blood) compile their SM5 stages in memory.

A [windowless inspection](../pkg/gpu/desktop/readback.blood) uses the same device, pipeline and canvas shaders. Its additional context call is [CopyResource](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11devicecontext-copyresource), slot 47 in the Win64 D3D11 context. Only an explicit inspection creates a staging texture with CPU read access. Check the [mapped row pitch](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ns-d3d11-d3d11_mapped_subresource) before consuming the rows.

The [optional WASAPI output](../pkg/gpu/desktop/sound/audio.blood) resolves only `CoInitializeEx`, `CoUninitialize` and `CoCreateInstance` from the system copy of `ole32.dll`. The [typed calls](../pkg/gpu/desktop/sound/audio_calls.blood) use the existing indirect-call grant. A thread owns its [COM initialization](https://learn.microsoft.com/en-us/windows/win32/api/combaseapi/nf-combaseapi-coinitializeex), endpoint, client and render service for the entire session. Release them in reverse order. The [packet checks](../pkg/gpu/desktop/sound/audio_tests.blood) cover CPU memory and rejection paths. Endpoint behavior and audible synchronization still require a device test.

On macOS, the same audio host uses AudioToolbox AudioQueue output through [apple_audio_abi.blood](../pkg/gpu/desktop/sound/apple_audio_abi.blood) and [apple_audio.blood](../pkg/gpu/desktop/sound/apple_audio.blood). The [GPU manifest](../pkg/gpu/package.blood) links AudioToolbox and names the AudioQueue and dispatch semaphore symbols. The callback signals only a dispatch semaphore while the owner thread controls buffers, reset and close. The [checks](../pkg/gpu/desktop/sound/audio_tests.blood) use an injected fake service for the streaming engine. The [macOS device test](../pkg/gpu/desktop/sound/apple_audio_device_tests.blood) checks queue allocation, buffer release and disposal without playback. Audible synchronization requires a separate check.

### Vulkan compute calls

The [Vulkan compute executor](../pkg/gpu/vk/compute/execute.blood) reuses the query device and its checked budgets. [Transfer commands](../pkg/gpu/vk/compute/commands.blood) use the existing indirect-call capability. The [reviewed identities](../pkg/gpu/vk/compute/artifact.blood) cover the Slang source, reflection bytes and complete SPIR-V module. Rebuild and compare all three whenever a generator or compiler changes. The device check and its comparison limits are in the [compute guide](vulkan-compute.md).

### Windows compute calls

The [DirectCompute queue](direct-compute.md) uses Blood COM bindings, the existing loader and the existing indirect-call grant. The [device module](../pkg/gpu/dx/compute/device.blood) adds typed calls for pipeline binding, root constants and predication. The [shader pins](../pkg/gpu/dx/compute/pins.blood) cover the emitted source, Slang reflection and DXIL. Validate offline and inspect final readbacks separately before adopting a changed program.

### Apple host calls

The [GPU manifest](../pkg/gpu/package.blood) names the Metal shared-event signal, counter discovery, sample buffer allocation, compute-pass attachments and timestamp resolution calls used for solver measurements. The paired CPU and GPU timestamps plus the Mach timebase tie the two clocks together. The same Apple frameworks supply these calls. No new framework, callback or process permission is required.

Check [counter support](https://developer.apple.com/documentation/metal/confirming-which-counters-and-counter-sets-a-gpu-supports) on the selected device. A command buffer completing successfully does not establish that timestamp counters were available.

The [Apple diagnostic](apple-probe.md), [Metal queries](metal-query.md) and [Apple renderer](../pkg/gpu/apple/render/renderer.blood) use typed Objective-C messages (including `MTLDevice.name` and `NSString.UTF8String` for bounded 255-byte adapter-name copies), Core Foundation ownership, dispatch groups and VideoToolbox callbacks. The [GPU](../pkg/gpu/package.blood) and [shared device](../pkg/internal/mtl/package.blood) manifests split the selector and symbol permissions by owner. The official `objc` package offers general object lifetimes, blocks and main-queue helpers. These services need typed Metal sends, selectors checked against the selected device, aggregate returns and C callbacks. Command completion uses a retained command and a dispatch group. The implementation uses no Objective-C blocks or runtime class registration.

Check the emitted arm64 signatures, SDK linkage and real device behavior separately.

## Licenses and pure Blood source boundary

The root grants a choice of [MIT](../LICENSE-MIT) or [Apache-2.0](../LICENSE-APACHE) for Floki code. All twelve historical native C, Objective-C, header, HLSL and Slang files (`pkg/gpu/mac/floki_metal.{h,m}`, `pkg/gpu/win/floki_d3d12.c`, `pkg/gpu/win/floki_nvenc_abi.h`, `pkg/gpu/win/floki_shaders.hlsl`, `pkg/gpu/vulkan/floki_vk_rt.{c,h}`, `pkg/gpu/vulkan/floki_vk_abi.h`, `pkg/gpu/vulkan/vk_device.h`, `pkg/gpu/vulkan/vk_geometry.h`, `pkg/gpu/vulkan/vk_rt_selftest.c` and `pkg/gpu/vulkan/floki_npr.slang`) have been retired from Git after completing the 107-case parity review across Vulkan (41), D3D12 (33) and Metal (33).

Run the [source inventory](../pkg/cli/README.md#audit-source-types-and-package-grants) on each candidate tree. The [source policy](../pkg/cli/source_audit.blood) checks 59 Git blob pins covering 50 package manifests, `workspace.blood`, `package.lock`, `blood-lint.json` (`allow: []`, `lexicon: true`, and explicit `affine` GPU/session/encoder/reader handle declarations), two licenses, the standalone shader builder, the [Metal project generator](../scripts/metal_client.blood) and both external client files ([entry](../scripts/metal/main.blood) and [tests](../scripts/metal/frame_tests.blood)). It checks documentation artwork separately and requires `only_blood_sources: true` with zero `native_source_files`. Any reintroduced `.c`, `.m`, `.h`, `.hlsl`, `.metal` or `.slang` file fails `floki audit-source`. Generated device binaries and private SDKs stay outside the source tree.

`only_blood_sources: true` describes the tracked source files. The repository contains zero separate C, Objective-C or JavaScript source files. Pure Blood generators emit [Android NativeActivity C](../pkg/mobile_web/android_host.blood), [iOS Objective-C and Metal](../pkg/mobile_web/ios_host.blood) and [Web WASI JavaScript](../pkg/mobile_web/wasi_web_host.blood). Include the generated programs in the platform build and review gates. Check the emitted source, native or browser build and platform behavior alongside the generator changes. The Git inventory alone cannot verify generated code.

| Owner | Active Pure Blood implementation | Retired native files |
| --- | --- | --- |
| Core | [Scalar declarations](../pkg/core/ffi.blood) and [frame codec](../pkg/core/frame_packet.blood) | None (always Pure Blood) |
| Windows GPU | [DxFrameRenderer](../pkg/gpu/dx/frame/renderer.blood), [DxFrameEncoder](../pkg/gpu/dx/video/encoder.blood), [DxCompute](../pkg/gpu/dx/compute/batch.blood), [in-memory HLSL](../pkg/gpu/dx/frame/shader.blood) | `floki_d3d12.c`, `floki_nvenc_abi.h`, `floki_shaders.hlsl` |
| Apple GPU | [apple_probe.Renderer](../pkg/gpu/apple/render/renderer.blood), [apple_probe.FrameEncoder](../pkg/gpu/apple/stream/encoder.blood), [in-memory MSL](../pkg/gpu/apple/render/program.blood) | `floki_metal.h`, `floki_metal.m` |
| Vulkan GPU | [VkFrameRenderer](../pkg/gpu/vk/render/renderer.blood), [VkChain](../pkg/gpu/vk/compute/execute.blood), [Vulkan shader generator](../pkg/gpu/vk/render/shader.blood), [Blood build program](../scripts/compile_slang.blood) | `floki_vk_rt.c`, `floki_vk_rt.h`, `floki_vk_abi.h`, `vk_device.h`, `vk_geometry.h`, `vk_rt_selftest.c`, `floki_npr.slang` |

The [Helio run record](helio.md) identifies four CLI-generated PNGs and their SHA-256 digests. The source inventory checks each exact path and Git blob as documentation. Changes require new render evidence and a review of the corresponding pin.

The two original Floki wordmarks for [dark](assets/floki-dark.svg) and [light](assets/floki-light.svg) backgrounds use vector paths and local gradients. They contain no fonts, embedded images, scripts or external resources. Check each theme at small sizes and review both the XML and the corresponding blob pin when editing the artwork.

The three film study stills ([Spindrift](assets/spindrift.png), [Cinder](assets/cinder.png), and [Patina](assets/patina.png)) are Windows DXR frames produced by the [film study pipeline](film-studies.md). Each PNG has an exact path and Git blob pin in the source inventory; updates require fresh render evidence and pin review.

The [rescue](assets/floki-signal.webp) and [harbor](assets/floki-warden.webp) previews show the 80 frames of each [continuous loop](showcase.md#continuous-loops) at 15 fps. The original [press](assets/floki-press.webp) remains a reference for the bonded specimen. The six [physics studies](showcase.md#physics-studies) each have 60 forward frames. Every WebP has its own path and Git blob pin. Check the motion and the restart before updating a pin. The full-speed MP4s and their checksums live in [Releases](https://github.com/nakafaai/floki/releases/tag/v0.2.0).

The [paired VideoToolbox encoder](videotoolbox.md) uses Core Video, Core Media and VideoToolbox. Metal writes one shared BGRA IOSurface from a renderer-owned GPU image for paired encoding. The independent camera path uploads NV12 planes. The [typed service](../pkg/gpu/apple/encode/abi.blood) uses the GPU manifest for video operations and the shared device manifest for texture operations. The existing callback grant covers the completion entry. Verify framework linkage, callback retention, color and full decoding on an authorized Apple silicon device.

## Pure Blood v1 driver boundary

The [Blood driver](../pkg/gpu/driver.blood) exposes `GpuSession` and `GpuHost` directly over Pure Blood D3D12/NVENC, Metal/VideoToolbox and Vulkan 1.4 backends. No C or Objective-C source files are compiled by `pkg/gpu/package.blood`; only OS system libraries (`kernel32` on Windows, `objc` and Apple system frameworks on macOS) and reviewed `@indirect` / callback symbols are linked.

The historical 107-case parity comparator ([parity_plan.blood](../pkg/cli/parity_plan.blood), [parity_check.blood](../pkg/cli/parity_check.blood)) remains in the CLI to validate pre-retirement 12-source evidence books. On post-retirement Pure Blood trees (`only_blood_sources: true`), `floki parity-plan` emits zero sources and zero targets, and `floki audit-parity` refuses vacuous comparisons against empty plans.

| Target | Historical observations | Verified scope before retirement |
| --- | ---: | --- |
| Vulkan | 41 | Sixteen host calls, thirteen library exports, ten common controls, missing loader and rejection of video on this backend. |
| D3D12 | 33 | Sixteen host calls, ten common controls, five video cases, balanced COM ownership and failed HRESULT handling. |
| Metal | 33 | Sixteen host calls, ten common controls, five video cases, callback execution on another thread and balanced object lifetimes. |

### Compare a replacement

This historical procedure covered 107 cases before Floki retired its twelve native source files. Active `main` trees ship with `only_blood_sources: true` and `native_source_files: []`.

1. Keep the full UTF-8 output of `git ls-tree` byte for byte. Preserve line endings when transferring it between machines. The plan digest covers the compact Blood JSON encoding of the plan, including the listing digest, ordered source grants and cases. Use the printed digest directly.
2. Run the existing binary and a distinct replacement build from the same reviewed inputs. Capture device identity, driver, runtime, toolchain, build flags, compiler output and relevant validation messages. Keep the fixed environment separate from the binary and the selected implementation.
3. For each host and library entry exercise its return value, writes and failure contract. The common controls cover a clean build, layout, stale handles, overflow, memory bounds, device loss, barrier order, hit and miss, then separate decoded wide and portrait sequences. For video exercise H.264 and HEVC, drain two different streams, fail one session and cancel with work outstanding.
4. Define the expected observations with the reviewer before testing. Include the case name in each input envelope. Capture ordered frame identities, timestamps, plane layout, decoded pixels and terminal status where applicable. Keep the raw traces for review. Normalize volatile handles and timestamps by a fixed rule agreed up front. Never replace a measured result with a success flag. A different normalized digest blocks this exact comparison. Assess visual quality and performance separately.
5. Freeze the reviewed reference book and compare the candidate against that book using the independently recorded SHA-256 before removing the pre-retirement inventory.

Both books use [the same JSON records](../pkg/cli/parity_check.blood). Use the exact target and case order in the plan. Digests are lowercase SHA-256 values.

| Record | Fields |
| --- | --- |
| Book | `version` is 1. Set `role` to `reference` or `candidate`. Include `plan_sha256` and the three `runs` (or one named run when checking a single host with `--backend`). |
| Run | `backend`, `device_sha256`, `environment_sha256`, `binary_sha256` and `observations`. Both sides must agree on device and environment. |
| Observation | `name`, `input_sha256`, `result_sha256`, `trace_sha256`. Inputs are unique per target. Include the role, backend and case in the trace envelope. Each trace must be unique across both books. |

When auditing a historical pre-retirement checkout, a single-backend check (`--backend vulkan`, `d3d12` or `metal`) verifies one host's observations under the same full 107-case `plan_sha256` and reports `complete_plan: false`; retiring the twelve native files required the complete 107-case comparison across all three backends.

This check compares recorded identities. It cannot authenticate their producer, recover missing raw data or establish that a run used hardware. Independently examine the retained traces and source changes. After an approved change, build the new tree from scratch, rerun the device tests and inspect `audit-source` on the new commit. Require `only_blood_sources` before declaring the migration complete.

## Release review

Inspect the exact commit, compiler and standard library, locked packages, generated binaries, device libraries, assets and license notices together. Keep the source audit, file provenance and device evidence separate. A clean file inventory alone cannot establish the origin of an asset, the behavior of a driver or the rights to redistribute a vendor SDK.
