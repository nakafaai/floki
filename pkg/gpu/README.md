# GPU programs and devices

## Windows player canvas

Open `with_canvas_desktop(.Local, ...)` for a native player window or
`with_canvas_readback(true, extent, ...)` for an explicitly authorized offscreen
inspection. Both run on the single canonical Direct3D 12
[`DxWorldPresenter`](dx/present/presenter.blood) pipeline (`DesktopGpuHost`),
supporting dynamic resize, one-time resident catalog uploads via
`sync_world_catalog`, `display_canvas` for a non-blocking Flip-Model present,
and `render_canvas` for tightly packed RGBA8 rows.

When `DesktopCanvas.world` is present (`has_3d_scene: true`), `DxWorldPresenter`
executes the full canonical [`GpuWorld`](world/hlsl.blood) Visibility Buffer
pipeline (Shadow Atlas, 25+7 Visibility Buffer, XeGTAO, `CalcFullBary` +
`SampleGrad` compute resolve, Karis Bloom, and AgX/RetroVhs post-present)
before compositing 2D/HUD quads. When `DesktopCanvas.world` is `.None`
(2D-only frames), it clears the RGBA8 target directly to `canvas.clear` and
composites straight-alpha rectangles and HUD labels through canonical
[`vsHud` and `psHud`](world/post_hlsl.blood) with zero duplicate shaders.

Run `blood --frozen test pkg/gpu/desktop/canvas_tests.blood pkg/gpu/dx/present --engine native --skip-tag hardware`
on Windows to compile the canonical `GpuWorld` HLSL shader stages offline via
`DxShaderCache` without creating a device. Use the
[room probe](../cli/game/presentation/parity_tests.blood) on a reserved
adapter to verify live D3D12 readback. `DesktopDevice` records adapter IDs,
D3D12 feature level `0xc000`, and SHA-256 digests of the canonical HLSL source
and compiled vertex/resolve stages.

`DesktopCanvas` clears the target and composites normalized top-left rectangles
in order using straight 0xRRGGBBAA colors (streaming large batches up to 65,536
quads through a per-ring-slot upload buffer). The optional [label](desktop/canvas/label.blood)
adds a single line of white small capitals for printable ASCII. Unsupported
characters and oversized lines fail before any glyph is appended.

Run the [canvas tests](desktop/canvas_tests.blood) on Windows with
`blood --frozen test pkg/gpu/desktop/canvas_tests.blood --engine native --skip-tag hardware`.
On a reserved adapter, replace `--skip-tag hardware` with `--tag hardware` to
check an ordered batch boundary, straight-alpha compositing, label coverage,
and a fresh clear on Direct3D 12.

The [report checks](dx/encode/receipt.blood) bind each completed pair to its request before [MOV packaging](../../docs/mux.md#consume-a-paired-encoder-report). Preserve the diagnostic metadata separately from the compressed payload.

`DxEncodeRequest`, `encode_windows` and `DxEncodeSource` drive the two-stream Windows NVENC path in [dx_encode.blood](dx/encode/request.blood) and [dx/encode/windows.blood](dx/encode/windows.blood): each request encodes two streams with independent codecs, extents, GOP, QP, rate and packed packet metadata (`DxStreamMetadata`). `encode_windows_from` accepts a synchronous callback for [on-demand RGBA8 views](../../docs/nvenc.md). It shares one temporary vector between the two callbacks for a picture. The film host validates one decoded picture for both codecs. `DxEncodeFrames` remains available for owned inputs. It validates the extent and exact pixel byte length, serves stream 0 then stream 1 for each frame in strict order (clone then move), and reports remaining callbacks. Single-codec callers set both stream codecs to the requested codec and consume stream 0; paired callers can mix codecs and consume both. `DxEncodeReport.matches` checks the completed session, packet fences and metadata against the request.

The [GPU manifest](package.blood) compiles zero C or Objective-C sources (`only_blood_sources: true`), uses the Blood `abi` package to derive HLSL declarations for the scalar scene, surface and light records, and imports [`floki_visibility`](../visibility/README.md) for the Pass 1 3D per-pixel visibility ABI ([visibility bridge](visibility_bridge.blood) and [parity checks](visibility_parity_tests.blood)). The [active Pure Blood driver](driver.blood) (`GpuSession`, `GpuMemoryInfo` and `GpuHost`) dispatches directly to Pure Blood D3D12/NVENC (`DxFrameRenderer` and `DxFrameEncoder`), Apple Metal/VideoToolbox (`apple_probe.Renderer` and `apple_probe.FrameEncoder`, whose methods guard `std.os.target() is .MacOs` so non-macOS native builds prune unreachable macOS FFI symbols), and Vulkan 1.4 (`vk_probe.VkFrameRenderer`). `GpuSession.close_checked`, `memory_info`, `try_dedicated_bytes`, `try_budget`, `vram_usage_bytes` and `vram_budget_bytes` propagate live driver, device-removed (`-73`), timeout (`-72`), wait (`-71`), unresolved-drain (`-74`) and memory-query failures instead of converting errors to fake zero readings or false `.OverBudget` results. `DxFrameRenderer` exposes readback staging and per-frame readback byte observation accessors (`readback_staging_active`, `completed_readbacks_for_frame`, `completed_readback_bytes`). The [Vulkan backend guide](vulkan/README.md) describes offline SPIR-V shader preparation and runtime requirements. The APIs below generate new programs offline. Device execution requires a separate integration test.

## Package layout and unified Windows loader

All Direct3D 12, DXGI, NVENC, Vulkan, desktop, shader-compiler and solver modules route Windows system DLL loading and proc resolution through the single [`win_loader/`](win_loader/system.blood) leaf ([`system.blood`](win_loader/system.blood) and [`vulkan.blood`](win_loader/vulkan.blood)), preserving the exact FFI symbol allowlist in [`package.blood`](package.blood) while gating Windows-only FFI behind `std.os.target() is .Windows`. Backend implementations live in acyclic domain subfolders (`contract/`, `win_loader/`, `encode/`, `frame/`, `ir/`, `vop/`, `npr/`, `visbuf/`, `dx/{probe,query,compute,encode,frame,video}/`, `vk/{core,query,compute,render,calibration}/`, `apple/{core,query,encode,render,stream}/`, `film/{program,shaders,host}/`) alongside the existing subsystem folders, with each folder kept at or under 25 non-test `.blood` files and each file at or under 800 non-doc lines.

## Light a surface from an environment map

Use [floki_gpu.lighting](lighting/hdri_ibl.blood) for standalone reference
integrals and compute passes. Decode one Radiance RGBE picture with
`Hdri.decode(bytes, max_pixels)` or pass packed, nonnegative linear RGB to
`Hdri.from_linear(width, height, rgb)`. The decoder retains the file exposure
and primaries. The north pole is +Y and longitude runs from +X towards +Z.
Each texel has constant radiance. `sample_hdri(u1, u2)` draws a row and
column by luminance times solid angle, then samples longitude and cosine of
colatitude inside the cell. Use `pdf_hdri(direction)` per steradian for
the other MIS proposal. `mis_weight` accepts sample count times density.

Call [project_sh](lighting/irradiance.blood) once and evaluate the nine
RGB coefficients at a unit normal. Multiply irradiance by diffuse albedo
divided by pi. For [GGX](lighting/specular.blood), bake `mip_chain(samples)`
per environment and share `dfg_lut(size, samples)` across environments.
Interpolate the mips at perceptual roughness times the last level and
the LUT at (N dot V, roughness). Combine as `filtered * (F0 * scale + bias)`.
The single-scatter model loses energy at high roughness.

Use [contact_shadow](lighting/contact_shadows.blood) with positive linear
view Z in metres, a top-left origin, square pixels, a centred principal
point and an external blue-noise sample in [0, 1). One means blocked.
Use `contact_ray` against local triangles for a closed world-space segment
when the blocker may be off screen. [gtao](lighting/gtao.blood) returns
visibility and a bent normal. Use the bent direction for diffuse lookup
and `multi_bounce_ao` for the RGB visibility factor. The depth passes see
only the nearest recorded surface.

Emit [shaders](lighting/shaders.blood) with `.Metal` or `.Hlsl`. Dispatch
8 by 8 groups over the destination with the 64-byte `Parameters` at slot
0. Use positive sizes and sample, slice and step counts. Bind packed RGB
or depth at 1 and `gpu_cdf()` at 2. Slots 3 through 6 hold float4 records.
For Vulkan use set zero with zero register shifts for b, t and u.

| Entry | Query 3 | Auxiliary 4 | Output 5 | Output 6 |
| --- | --- | --- | --- | --- |
| `sampleHdri` | Uniform XY | | Direction and PDF | Radiance |
| `evaluateHdri` | Direction and BSDF PDF | | Radiance and PDF | Balance and power pairs, environment first |
| `diffuseSh` | Unit normal | `Irradiance.upload()` | Irradiance | |
| `prefilterGgx` | | | Filtered RGB for one roughness level | |
| `integrateDfg` | | | Scale and bias, at least 2 by 2 | |
| `contactShadow` | View normal | Blue noise in W | Occlusion in X | |
| `gtao` | View normal | Albedo and blue noise | Bent normal and visibility | Multi-bounce visibility |

Run `blood --frozen test pkg/gpu/lighting --engine native --show-output`
for the deterministic estimators, allocation budgets and ABI checks.
The host selects and dispatches passes separately.

## Reorder a bounce and resample lighting

The [integrator](integrator/shaders.blood) exposes standalone compute programs
and CPU reference operations in `floki_gpu.integrator`. The film renderer
does not dispatch them automatically. Run
`blood --frozen test --release pkg/gpu/integrator --engine native`
for deterministic release checks without opening an adapter.

### Coherent ray batches

Use [`Bounce.key`](integrator/ser_reorder.blood) with a 16-bit material,
4-bit BSDF, 3-bit lobe, 8-bit roughness bucket, nonzero direction and
two 8-bit screen cell coordinates. The hit bit separates the environment.
Directions use octahedral projection and cells use Morton order. Call
`reorder` with two distinct, equal-length index buffers. Keep payloads
and random streams indexed by the original ray ID. The CPU sort makes
eight stable byte passes and needs 8 bytes of key and 8 bytes of index
storage per ray, plus a 1,024-byte histogram. [Warp tests](integrator/ser_reorder_tests.blood)
count distinct shader tuples per 32 active lanes. That metric cannot
predict device occupancy or execution time.

For the [portable GPU sort](integrator/radix_kernels.blood), start with
`serEncode` or supply keys directly. Encoding reads a 32-byte record
with four uint fields (material, BSDF, lobe, roughness), three direction
floats and one uint with cell X and Y in the lowest two bytes and hit
in bit 31. It writes one 8-byte key. Bind this output as the keys input
after a barrier. For each radix digit dispatch
`serHistogram`, `serPrefix`, then `serScatter` for shifts 0 through 60
in increments of four. Use 128 lanes and round up to full groups. Prefix
uses **one** group. Insert a buffer barrier between dispatches, then swap
index buffers after each scatter. Shift zero uses identity order. Reserve
64 bytes of bin storage per group. For each digit the two ray passes read
two keys, read two indices (zero on the first digit), read one bin offset
and write one index per ray. That is 504 logical bytes per ray over 16
digits plus 256 bytes per group per digit for histogram and prefix traffic.
Actual cache and DRAM traffic depends on the device.

On DXR 1.2 with Shader Model 6.9, [`dxr_ser_library()`](integrator/radix_kernels.blood)
emits a separate ray-generation shader with a hit object and a coherence
hint. Bind the acceleration structure, rays and low/high keys at t0 to t2,
and radiance at u0. Supply matching hit and miss shaders with a float4
payload. The driver may ignore the reorder hint.

### Direct and indirect reservoirs

1. For [direct light](integrator/restir_di.blood), call `DiReservoir.initial`
   with the light count and a visible target evaluator. It draws 32 uniform
   light and UV proposals and retains one sample. For [indirect light](integrator/restir_gi.blood),
   initialize `GiReservoir` from one traced bounce and its solid-angle PDF.
   The secondary radiance must be valid in each reconnected direction.
2. Select [`Neighborhood.temporal`](integrator/neighborhood.blood) with
   previous minus current motion in pixels, then call `reuse` on the fresh
   reservoir. Use unit geometric normals and positive linear depth. A
   normal dot product below 0.9 or relative depth change above 5% rejects
   history. Temporal confidence saturates at 20. Retain the temporal result
   as next frame's history.
3. Use `Neighborhood.spatial` with three to five rotated disk taps and
   immutable temporal buffers for both local and neighboring inputs.
   Write to a separate destination. Multiply the selected RGB integrand
   by `final_weight`. A zero weight denotes no usable sample.

Pairwise MIS averages one balance estimate per accepted neighbor. At
sample x, the two densities are proportional to `M_r p_r(x) J` and
`K M_q p_q(x)` for K pairs. Evaluate both directions, including occlusion.
Black draws retain confidence. Invalid shifts give the receiver the entire
pair weight at that point. The GI determinant is the receiver-to-source
ratio of projected solid angle per unit secondary area, accepted in
[1/32, 32]. Reset history on changes to light identities, occluders or
secondary radiance unless the evaluator can reconstruct both domains.
Keep the canonical proposal's support complete.

| Structured record | Stride | Temporal read + write | Spatial read + write, K = 4 |
| --- | ---: | ---: | ---: |
| SerRayKey | 8 B | n/a | n/a |
| DiReservoir | 32 B | 96 B | 192 B |
| GiReservoir | 64 B | 192 B | 384 B |

Use 64-byte-aligned buffer starts. These scalar layouts have 4-byte ABI
alignment. Including the initial write gives 320 and 640 logical reservoir
bytes per pixel respectively, excluding surfaces, light data, visibility
queries and final shading. The [ABI tests](integrator/shaders_tests.blood)
check scalar order and array strides.

### Compile and bind the compute passes

Use `shaders(.Hlsl)` with Shader Model 6.6 and DXR 1.1 inline queries or
`shaders(.Metal)` with Metal 3.1. The [lighting kernels](integrator/reservoir_kernels.blood)
use 64 lanes, one pixel per thread. Dispatch `diInitial`, `diTemporal` and
`diSpatial` in order. Supply first-bounce records for `giTemporal`, then run
`giSpatial`. Synchronize each producer before its consumers. Use a fresh
frame seed and stable opaque triangle geometry. These kernels use unit
Lambertian reflectance. Emitters have a corner position, scalar power and
two spanning vectors. Zero vectors denote a point intensity. Otherwise
power is emitted radiance and the cross product gives oriented area.

| Inputs | HLSL | Metal buffer |
| --- | --- | --- |
| Frame words (width, height, seed, taps, lights, rays, shift, reserved) | b0 | 0 |
| SER features, encoded keys | t11, u4 | 1, 2 |
| SER keys, input indices, output indices, bins | t0, t1, u0, u1 | 1, 2, 3, 4 |
| Scene, receivers, source surfaces, backward motion | t2 to t5 | 1 to 4 |
| Emitters | t6 | 9 |
| DI local, sources, output | t7, t8, u2 | 6, 7, 8 |
| GI local, sources, output | t9, t10, u3 | 6, 7, 8 |

[Direct tests](integrator/restir_di_tests.blood) enumerate disjoint visibility
and compare 128 point lights with uniform, power and mixture sampling.
[Indirect tests](integrator/restir_gi_tests.blood) compare cosine path tracing
with reuse against a half-disk integral. One retained sample still costs
multiple proposals and visibility queries. Report MSE independently of
frame time and compare initial RIS as well as the one-draw baselines.

## Bind a blue-noise volume

The [sampling prelude](sampling/blue_noise.blood) is opt-in. The host supplies the resource and frame index. The existing film programs keep their bindings and sequences.

1. Generate a 128 by 128 by 64 [rank volume](../math/README.md#generate-a-spatiotemporal-rank-mask) in the caller. Use `.R8Unorm` for scalar bytes, `.R16Unorm` for little-endian words or `.Rg8Unorm` for two interleaved byte masks. The GPU package accepts these bytes without importing the generator.
2. Construct `floki_gpu.sampling.BlueNoiseVolumeDesc.new(format, layout)?`. Choose `.Packed` for tight rows, `.D3D12` for 256-byte row pitches and 512-byte placed offsets, or `.Metal { alignment }` with the device's byte alignment. Metal accepts powers of two through 4096 here. Respect `offset_alignment()` and copy the result of `upload(packed)?` with `row_pitch()` and `slice_pitch()`. The returned buffer includes zero padding in `byte_length()`. For a structured view, bind that same buffer as little-endian 32-bit words with stride four.
3. Append `descriptor.prelude(language, binding)` after standard imports. Select `.Hlsl` for Slang or HLSL, or `.Metal` for MSL with the Metal namespace in scope. Use `.Texture` for one read-only 3D UNORM texture, or `.Words` for a structured buffer. Declare the input at the caller's slot. Construct `FlokiSampling samples = { volume, frame_index };` in the entry point.
4. Call `samples.floki_stbn_fetch(px, frame, dim)` for a rank in [0, 1) or `samples.floki_owen_sobol_sample(px, sample_idx, dim, seed)` for a digitally shifted [scrambled coordinate](sampling/sobol.blood). Use full-image pixel positions. X and Y wrap at 128 and time wraps at 64. RG uses adjacent dimensions as a pair. Higher pairs and scalar dimensions translate the tile. The first ten Sobol coordinates use distinct direction rows. Later dimensions reuse those rows with different scramble seeds. Keep frame and seed fixed across a sample prefix.

Run `blood --frozen test pkg/gpu/sampling --engine native` for the [CPU checks](sampling/blue_noise_tests.blood). The reference reads bytes directly, recovers left-aligned integer ranks with `fetch_bits`, and compares `sample_bits` before the final 24-bit float conversion. These tests cover the generated source and ABI. Hardware dispatch requires a separate device check.

## Run a solver on Direct3D 12

On Win64, pass a sealed DXIL [solver plan](solver/dispatch.blood) and a [`DxQueryRequest`](dx/query/types.blood) to [`solver_windows(request, plan)`](solver/direct3d/dispatch.blood). Select the reserved hardware adapter by index, set a buffer budget and a timeout from 1 to 60,000 milliseconds, and explicitly set `allow_hardware`. The default request refuses execution. The compute device must support Shader Model 6.6.

The [compiler](solver/direct3d/compiler.blood) loads the x64 DXC and validator from Windows SDK 10.0.22621.0 under the registered Windows Kits root. It compiles each selected entry in memory with `-T cs_6_6 -O3 -WX` and no include handler. [Reflection](solver/direct3d/reflection.blood) checks the group dimensions, resource names, registers, constant sizes and structured strides before device creation. The completion records BLAKE3 digests of the source, DXIL and reflection bytes.

Sentinel and particle kernels use `-Ges` and 64 by 1 by 1 groups. Their [descriptor tables](solver/direct3d/views.blood) map slots 0 through 2 to b0 through b2, 3 through 5 to t0 through t2 and 6 through 13 to u0 through u7. Constant views start on 256-byte boundaries and round up to a multiple of 256 bytes. Structured views expose only their selected elements.

For [resident cloth](solver/cloth.blood), supply [`sphere_hlsl_source()`](../cloth_xpbd/sphere.blood) to `solver_cloth` in the input packet. DXC uses `-Gis` for IEEE strictness. Each tick dispatches one 128 by 1 by 1 group. Slots 0 through 9 bind t0 through t9 and slots 10 through 12 bind u0 through u2. Only t0 changes each tick, selecting one 128-byte job. The remaining buffers stay resident so the next tick can read the previous vertices and fault status. The [command list](solver/direct3d/commands.blood) orders every dispatch with a global UAV barrier. After the last barrier it copies the complete histories of vertices, metadata and contact flags in that order.

[`DxSolverCalibration`](solver/direct3d/timing.blood) pairs the queue counter with the CPU performance counter and records both frequencies. Each dispatch stores GPU ticks around the dispatch and its barrier. Divide the tick difference by the queue frequency for seconds. Checkpoint copies fall outside these intervals. The committed buffer count in bytes includes the aligned timestamp tail, which is removed from the returned readback after fence completion. Run in an isolated process and exit if a device failure reports `retained_in_flight`. The device may still reference those resources.

Reserve adapter 0 before running the [sentinel test](solver/direct3d/dispatch_tests.blood). It executes both kernels, checks all 67 words of each readback and requires the original reference to reject the altered result. The [cycle test](solver/cycle_tests.blood) binds two distinct input ranges to the same entry in one tick. Both backends must reproduce the combined 67-word reference.

```text
blood --frozen --read-only-store test --release --engine native pkg/gpu/solver/direct3d/dispatch_tests.blood pkg/gpu/solver/cycle_tests.blood --tag hardware
```

For CPU checks, use `--skip-tag hardware` with the dispatch tests and the [compiler](solver/direct3d/compiler_tests.blood), [reflection](solver/direct3d/reflection_tests.blood), [descriptor](solver/direct3d/views_tests.blood), [recording](solver/direct3d/commands_tests.blood) and [timestamp](solver/direct3d/timing_tests.blood) tests. Windows compiler checks require the SDK and open no adapter.

## Play recorded desktop audio

The [Windows and macOS audio host](desktop/sound/audio.blood) shares the desktop platform boundary. It accepts explicit local playback only. On Windows, the [typed calls](desktop/sound/audio_calls.blood) use the default console render endpoint, shared mode and a packed 48 kHz stereo float format. The [stream flags](https://learn.microsoft.com/en-us/windows/win32/coreaudio/audclnt-streamflags-xxx-constants) allow Windows to convert the format for the device.

On Windows, `DesktopAudio.pending_windows()` returns the sum of the host queue and the endpoint's [current padding](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudioclient-getcurrentpadding), measured in stereo frames. The [game viewer](../cli/README.md#inspect-or-display-a-verified-player) services remaining packets with empty submissions until this count reaches zero or its deadline expires. Zero confirms consumption by the audio engine. The device volume and physical speakers remain outside this check.

`DesktopAudio.clock_windows()` separates submitted, committed, queued, leading and pending stereo frames since the last reset. A failed driver transfer invalidates the counters until reset. For silent diagnostics, call `silence_windows_stream()` before submitting samples. It sets and verifies both channel gains through [IAudioStreamVolume](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nn-audioclient-iaudiostreamvolume) on this stream alone.

`with_hidden_canvas` creates a fixed-size D3D12 Flip-Model swapchain through `DxWorldPresenter` without activating or showing its window. `HiddenCanvas.present` renders once, copies to both the readback buffer and backbuffer before [Present](https://learn.microsoft.com/en-us/windows/win32/api/dxgi/nf-dxgi-idxgiswapchain-present) (`DXGI_PRESENT_DO_NOT_WAIT`), and reports the submission status. The hidden host exposes no input capture or display statistics. Use `with_canvas_desktop` for interactive playback.

The [queue](desktop/sound/audio_queue.blood) holds at most 9,600 stereo pairs. Each pump submits up to 4,800 pairs, limited by [current padding](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudioclient-getcurrentpadding). When the endpoint buffer is empty, the player uses spare packet space for up to 1,600 leading zero pairs. A full batch always takes priority. The application writes into the buffer returned by [GetBuffer](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudiorenderclient-getbuffer) and calls [ReleaseBuffer](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudiorenderclient-releasebuffer) on the same thread. A refused mapping releases zero frames. Consume queued data only after a successful release.

On macOS the same `DesktopAudio` and `with_desktop_audio` entry dispatches to AudioToolbox AudioQueue output, guarded by the macOS target. [apple_audio_abi.blood](desktop/sound/apple_audio_abi.blood) defines the 40-byte `AudioStreamBasicDescription` (48 kHz, packed linear PCM float `0x6c70636d`, flags `0x9`, two channels, 32 bits per channel, 8 bytes per frame and packet) and the 24-byte `AudioQueueBuffer` prefix. [apple_audio.blood](desktop/sound/apple_audio.blood) owns three bounded streaming buffers of 4,800 stereo frames each (38,400 bytes) and the same 9,600-pair ring, sample validation and backpressure rules as Windows. All queue work runs on the owner thread. The AudioQueue callback only signals a dispatch semaphore; the owner thread reaps completion signals in FIFO order, refills free buffers and starts playback on the first enqueue. `reset` stops the queue synchronously, drains pending completion signals, clears the ring and marks every buffer free. `close` stops when needed, disposes the queue and releases the semaphore. Failed opens free already allocated buffers in reverse order, dispose the queue, then release the semaphore. `with_desktop_audio` checks `.Local` and `enabled` before opening the macOS port or loading the Windows library. The [GPU manifest](package.blood) links the AudioToolbox framework and names the AudioQueue and dispatch semaphore symbols.

Run `blood --frozen test pkg/gpu/desktop/sound/audio_tests.blood` for [CPU checks](desktop/sound/audio_tests.blood) of opt-in gating, ASBD and buffer layout, status codes, Windows padding, ring wrap and packet ownership, and the macOS streaming engine through an injected fake AudioQueue service. The macOS checks cover non-macOS rejection, ring validation and backpressure, completion reaping, reset, start failure rollback, off-owner rejection and reverse-order cleanup. These checks use private memory.

With permission to open the default macOS output, run `blood --frozen test pkg/gpu/desktop/sound/apple_audio_device_tests.blood --engine native --tag hardware`. The [AudioQueue device test](desktop/sound/apple_audio_device_tests.blood) creates the real stereo queue twice, checks three distinct buffers per open, frees them in reverse order and checks synchronous disposal. It never starts playback. Streaming callback timing and audible synchronization need separate verification.

## Raw FPS pointer capture, mic stealth, and cross-OS window host

- **Raw FPS input (`desktop/raw_input.blood`, `desktop/input.blood`, `desktop/calls.blood`):** `PointerMode.RightDrag` preserves right-drag look behavior across generic desktop hosts. `PointerMode.FpsRawLock` adds Pure Blood Win64 `WM_INPUT` (`0x00FF`) `RAWINPUT` / `RAWMOUSE` ABI parsing, optional `DesktopCalls` cursor clip/hide/registration slots (`ClipCursor`, `ShowCursor`, `RegisterRawInputDevices`, `GetRawInputData`, `ClientToScreen`), fractional sensitivity scaling, `DesktopEvent.RawLook`, and Escape/focus-loss auto-release safety.
- **Microphone stealth capture (`desktop/mic_capture.blood`):** `MicCapture` supports `MicBackend` (`WasapiLoopbackOrCapture`, `CoreAudio`, `PulsePipeWire`, `OfflineFixture`), computing deterministic RMS and peak dBFS, ambient noise-floor calibration, mute silencing, and stealth `MicAlertLevel` alerts (`Silent`, `Whisper`, `Audible`, `Loud`) verified with offline PCM fixtures and zero microphone hardware in CI.
- **Cross-OS window host contract (`desktop/platform_host.blood`, `desktop/linux/`):** `PlatformHostState` exposes the unified three-OS (`windows-x64`, `macos-arm64`, `linux-x64`) capability, backend, timing (`HostTimingContract`, `HostTickPacer` at 240 Hz / 48 kHz / 200 samples per tick), and recovery parity matrix (`host_parity_matrix`, `host_parity_verify`, swapchain suboptimal/out-of-date, minimization pause, device-loss, and audio-xrun transitions). The Linux desktop host modules under `desktop/linux/` provide Wayland `xdg-shell` / X11 fallback negotiation and Vulkan WSI swapchain recovery (`desktop/linux/host.blood`), deterministic `evdev` / X11 XKB (+8 offset) / XKB keysym and gamepad translation with macOS HIToolbox parity (`desktop/linux/input.blood`), and a 48 kHz low-latency PipeWire / ALSA stereo PCM ring with `-EPIPE` / `-ESTRPIPE` / `-ENODEV` recovery (`desktop/sound/linux_audio.blood`).

Run `blood --frozen test pkg/gpu/desktop/input_tests.blood pkg/gpu/desktop/raw_input_tests.blood pkg/gpu/desktop/mic_capture_tests.blood pkg/gpu/desktop/linux/host_tests.blood --engine native` to verify raw mouse ABI layouts, lock safety valves, offline mic stealth classification, Linux Wayland/X11/Vulkan/PipeWire-ALSA recovery contracts, and three-OS host parity.

## Present a desktop frame

For offscreen canvas inspection, `with_canvas_readback` uses the same D3D12 `DxWorldPresenter` pipeline with a single-sample RGBA8 target. The [readback host](desktop/readback.blood) signals and waits on the presenter's `ID3D12Fence` before stripping 256-byte aligned staging row pitches into tightly packed RGBA8 rows. This path has no swap chain or presentation counters.

The [layout and input tests](desktop/input_tests.blood) and [padded row checks](desktop/readback_tests.blood) run without a graphics device. Tests that link the Windows loader run only on Windows, including refusals that return before loading a library.

The [session entry](desktop/session.blood) and each direct [loader call](desktop/window.blood) guard the Windows target. `DxWorldPresenter` ([presenter.blood](dx/present/presenter.blood)) selects a hardware DXGI adapter (rejecting software adapters), compiles the canonical `GpuWorld` HLSL suite, and drives Flip-Model presentation through a non-blocking 3-frame `ID3D12Fence` ring. [Frame statistics](desktop/present.blood) confirm the submitted ID and identify whether the display time was sampled at that refresh. Device use is explicit. The offline entries never construct this session.

## Compile a typed shader graph

Build a [`ShaderGraph`](ir/graph.blood) with stable node IDs and ordered input ports. Call `compile(output)` to check every node and produce an immutable instruction sequence. Source order does not affect the result. Duplicate or missing IDs, cycles, dead nodes, type mismatches and invalid constant arithmetic fail before source generation.

- `program.reference(parameters, extent, samples)` computes a [CPU reference](ir/eval.blood). Use zero unused components and normalized directions.
- `program.uniforms(parameters, extent)` writes a [common layout](ir/layout.blood). A 16-byte header precedes 16-byte float4 slots and 64-byte row-major matrices. The constant buffer is limited to 64 KiB.
- `program.slang()` emits [Slang source](ir/slang.blood) and a line-to-node map for the `flokiCompute` entry. Bind constants at slot 0, optional linear float4 samples at slot 1 and float4 output at slot 2. Dispatch 8 by 8 threads per group, rounding both image dimensions up.

Run `blood test pkg/gpu/ir/ir_tests.blood` for arithmetic, layout and diagnostics without opening a device.

## Lower and inspect materials

[`VopGraph`](vop/graph.blood) adds sRGB decoding, linear mixing and diffuse lighting. [`DiffuseMaterial.program()`](vop/surface.blood) separates the generated code from the tint, incoming irradiance, surface normal and light direction. Changing valid uniform values reuses the same source.

Use [`floki_pass.ShaderTarget.slang_args`](../pass/targets.blood) in a fresh build directory. Check compiler success before calling [`program.inspect`](vop/artifact.blood) with the generated source, target, [reflection JSON](vop/reflection.blood) and artifact. This checks source consistency, entry point, bindings, layout and container structure. Retain the receipt with the compiler version and independent validator results. The receipt alone cannot establish that the compiler produced those bytes from that source.

SPIR-V uses version 1.6 and downstream validation. DXIL uses compute shader model 6.6 and also requires `dxv`. The Metal target emits MSL source. Run the Apple compiler and use real devices to verify shader execution and platform capabilities.

## Verify raw film planes offline

The [FilmPath AOV contract](film_path/aov.blood) exposes the readback bounds through `film_path_color_ok` and `film_path_moments_ok`. For a complete raster, initialize `info.plane_hasher("beauty")` or `info.plane_hasher("moments")` with the original `FilmPathFrameInfo`. Feed the packed little-endian components in raster order and compare `std.enc.hex_32(hash.finish())` to the corresponding receipt entry. The hasher includes the frame identity and pixel count. Check exact file length separately. The [linear comparison command](../cli/README.md#compare-a-linear-film-frame) performs both checks without allocating another frame.

For a captured frame, retain `report.receipt.digest()` before further processing. [FilmPathReport.check_raw](film_path/receipt.blood) checks this pin, the original [plan](film_path/plan.blood), shutter periods, submission accounting and every AOV, including optional guides. It rejects a report that has passed through a denoise hook. The [film host exporter](../film_host/README.md#export-a-raw-linear-candidate) uses the same `visit_beauty` and `visit_moments` block encoders as the plane digests. Both callbacks borrow up to 4096 packed pixels at a time and propagate sink failures.

## Plan coated glass on DXR

[FilmPath schema 2](film_path/contract.blood) keeps the opaque triangle, lighting and AOV layouts. A dielectric scene uses one closed, outward-wound convex solid in air. Supply shared positions in metres, indexed triangles, material index zero on every triangle, an empty normals vector, and one material with zero base color, roughness, metallic and emission. Set its `dielectric` to `.Some(FilmPathDielectric { ... })`. [Validation](film_path/optics.blood) checks winding, paired edges, face area, thickness, the exterior camera and separation from the lights. It admits up to 256 triangles and 130 vertices. The camera aperture must fit outside a supporting plane.

| Input | Meaning and range |
| --- | --- |
| `boundary` | One nonzero `u32` medium ID shared by all facets |
| `ior` | Substrate indices in [1, 3] at 610, 550 and 460 nm. For a Cauchy substrate, evaluate [CauchyIor.rgb](../render/cinema_core/rough_dielectric.blood) before narrowing each component to `f32` |
| `film_ior`, `film_thickness_nm` | Lossless coating index in [1, 3] and thickness in [0, 10000] nm. Zero thickness selects a bare interface |
| `absorption_m` | Three Beer absorption coefficients in [0, 1000000] per metre |
| `disks` | One to eight constant radiance disks. Each has a centre within ±10000 m on each axis, a unit normal, radius in [0.0001, 10000] m and RGB emission in [0, 100000000]. The back face occludes without emitting |

Supply disk normals rounded from unit vectors. The squared length may differ from one by at most two `f32` epsilons. The planner normalizes in double precision before projecting the disk onto each facet normal. The CPU adapter normalizes after widening. The original `f32` components remain in the scene digest and upload.

The planner checks dimensions at the actual world coordinates. Each facet needs more than 0.1 mm of depth and more than twice the shader's secondary ray offset along its normal. Each disk radius must exceed that offset plus the rounding margin at its centre. The gap from the solid must exceed both 0.1 mm and the combined margin on a separating plane. If precision limits admission, use a local origin near the scene and translate the camera, mesh and lamps together.

Use the environment for misses. Leave directional lights empty. Mixed opaque geometry, open shells, nested media, an internal camera and the Vulkan and Metal backends fail admission for these optical inputs. Keep the coplanar emissive chart separate. Its reference cannot attest to a glass workload.

The [planner](film_path/plan.blood) uses versioned SHA-256 domains for the scene and plan. Rebuild plans and receipts after an upgrade. The [packer](film_path/pack.blood) puts the disk count in header row 8, component w. A nonzero count selects facet rows with a boundary ID, outward normal and three positions. Two optical rows follow the ordinary material rows, then three rows per disk. Both planning and layout validation budget 37 queries per glass sample, one primary and up to 12 more per band. Opaque samples use one query.

The [shader](film_path/transport.blood) shares the primary hit and random draws across bands. It compares each mesh hit against the finite disks, samples reflection or Snell transmission using coherent s and p film power at the air-side angle, and preserves the current medium on reflection. Transmission carries the squared incident-to-transmitted index ratio. Absorption accumulates only along interior segments. A path still on glass after the last query contributes zero. The normal and depth guides describe the first mesh hit. A smooth dielectric contributes zero diffuse and albedo.

See the [small prism tests](film_path/optics_tests.blood) for procedural inputs and a Snell-law check on the packed exit facet. Run `blood --frozen test pkg/gpu/film_path/optics_tests.blood --engine native` offline. This checks inputs and the predicted separation at the disk. Device execution, high-sample comparison and benchmark acceptance require separate evidence.

## Plan subsurface scattering on DXR

Give each closed convex solid a separate `FilmPathSubsurface` material with a diffusion distance in metres and the interface IOR. Use the base color for apparent albedo. Keep the bounding boxes separated along at least one axis. The [skin and wax guide](../../docs/skin-wax.md) explains how the [shader](film_path/sss_shader.blood) traces light through each solid and how to inspect the results.

## Plan hair ribbons on DXR

Use [FilmPathHair](film_path/ribbons.blood) for a close-up of individual fibers. Give each curve a pair of triangles per span and one root-to-tip tangent per vertex. Set the ordinary surface parameters to zero and supply one to four directional lights. The planner checks the ribbon layout and pigment ranges before upload. This path currently supports DXR.

The [shader](film_path/hair_shader.blood) uses the hit position across each ribbon to separate reflection and transmission. The planner reserves one primary ray and up to four shadow rays per sample. Run the [offline packing tests](film_path/hair_tests.blood) before a capture. See the [CPU reference](../render/README.md#inspect-macro-hair-on-the-cpu) for the corresponding scattering model.

## Plan a heterogeneous volume on DXR

Build [FilmPathVolume](film_path/medium.blood) with `FilmPathVolume.new(move grid, albedo, g)?`. Supply a frozen [FilmVolume](../film/scene.blood), one directional light and diffuse opaque triangles with roughness 1 and metallic 0. Each axis holds 4 to 64 cells in multiples of four. Store AP1 emission and extinction per metre in X-fastest order. Each emitting cell needs positive extinction.

The [shader](film_path/volume_shader.blood) follows each ray through the smoke up to the nearest surface or the sky. It rejects incomplete walks if a ray exceeds the step or scattering budget. Run the [packing and admission tests](film_path/volume_tests.blood) offline.

## Admit film path shader artifacts offline

Use [film_path_dxr_identity](film_path/artifact.blood) to check which DXIL build the engine accepts. `inspect_film_path(reflection, dxil)` checks the [generated Slang source](film_path/shader.blood), the complete reflection record and the DXIL container against that build. Compile with Slang 2026.24.2 using the arguments from `film_path_dxr_emission()`.

[vulkan/artifact.blood](film_path/vulkan/artifact.blood) pins the Slang 2026.24.2 SPIR-V 1.6 ray-query module (11,540 bytes, BLAKE3 `a36d5408e23b9df42dee89bd799eb2554f46a4073b4cd2de564f17099cca64b7`) and reflection JSON (13,726 bytes, BLAKE3 `7bcac7800f32cfed2bdea294dd03f05245795d7cbd120a4baebe1df3905387fe`). `inspect_vulkan_film(source, reflection, spirv)` checks the generated source, reflection, exact module bytes and a closed SPIR-V envelope: version 1.6, one `flokiCompute` GLCompute entry with LocalSize 8 by 8 by 1, `SPV_KHR_ray_query`, capability 4472, ray query init and proceed instructions, and exactly one descriptor set zero binding for each of the seven slots; it returns a `ShaderReceipt` and `check_vulkan_film_artifact` delegates to it.

Raw reflection bytes retain the compiler CRLF line endings, so reformatting them invalidates the pins. Two fresh Slang 2026.24.2 builds on Windows x64 were byte-identical and each artifact passed DXV or downstream SPIR-V validation. Compiler binaries and artifact payloads are not committed. Refresh pins together only after repeating the fresh builds and validation. Admission is offline by default. [dxr_frame.blood](film_path/dxr_frame.blood) exposes `film_path_windows` and [vulkan/device.blood](film_path/vulkan/device.blood) exposes `vulkan_film_windows` for explicit hardware execution on a selected adapter after artifact admission; both reject a request without `allow_hardware` and never load a driver before the artifact checks pass.

[device.blood](denoise/device.blood) executes a validated denoise compute plan on an explicit Windows D3D12 adapter through `denoise_windows` and builds `DenoiseDevicePlan` directly from `floki_denoise.DenoiseGpuPlan` via `DenoiseDevicePlan.from_gpu_plan` using canonical `floki_denoise` header and dispatch constants. [film_path/denoise.blood](film_path/denoise.blood) adds `CanonicalFilmPathDenoise` (`impl FilmPathDenoise`) backed by `floki_denoise.resolve_denoise` so film-path AOVs run canonical spatial and temporal denoising directly. Hardware execution is opt-in through `DxQueryRequest.allow_hardware` and an explicit adapter index; invalid plans or missing consent fail before loading a driver library.

## Inspect liquid and gas passes offline

Use the [CLI build plans](../cli/README.md#prepare-and-audit-an-offline-compute-program) to export four [FLIP passes](../../docs/fluid.md) and three [Pyro passes](../../docs/volumes.md). The physics package generates Slang. The CLI compares the input file with freshly generated bytes. [FluidKernel](vop/fluid_layout.blood) checks the compute entry, group dimensions, descriptor slots, header fields, buffer elements and access modes in Slang's reflection. It also checks the artifact envelope and returns a receipt.

Use a new directory per compilation. Two distinct programs can share an interface. The receipt identifies the supplied bytes and cannot prove that a given compiler produced them together. Keep the toolchain version and independent validator results. DXIL needs DXV, and generated Metal source still needs an Apple build. No device is opened.

## Sparse continuum plans

Use [`solver_sparse`](solver/sparse.blood) with the matching [generated program and domain](../continuum/README.md#resident-sparse-continuum). Each tick has 126 dispatches for liquid, four for MLS-MPM or three for combustion. Liquid reuses 12 programs. [The recipe](continuum/recipe.blood) binds immutable tiles at slot 3, mutable state at 6 and a persistent fault word at 7. Slots 8 through 11 hold scratch and grid outputs. The [reader](continuum/observations.blood) checks the terminal field, identity, mass, exposed face velocities, shell weights and the relevant pressure or tracer budgets. Gas outputs must also reproduce the soot-weighted radiance. A nonzero fault word returns `SolverError.SparseFault` with the accumulated bits for missing support (1), scatter overflow (2), invalid deformation (4), missing pressure face (8), excessive outgoing flux (16) and invalid reaction (32). Only the DXIL and Metal source targets are admitted.

## Bake normals and occlusion offline

Use the [texture kernel](vop/bake_slang.blood) with `floki shader-plan bake TARGET`. The [CLI](../cli/README.md#prepare-and-audit-an-offline-compute-program) accepts `spirv`, `dxil` and `msl`. Its [layout checker](vop/kernel_layout.blood) requires the same constant record, row types, register numbers, access modes and 64 by 1 by 1 group in each target's reflection. The three targets share a single source. Always run DXV on DXIL. Metal source needs an Apple compiler and a device check.

| Binding | Type | Interpretation |
| --- | --- | --- |
| 0 | Constant `uint4` | Texel count, blocker count, ray count, invert green |
| 1 | Eight `float4` rows per texel | World hit and source slot, occlusion tangent with bias, bitangent with radius, geometric normal, resolved normal with roughness, receiver tangent with metalness, signed bitangent and receiver normal |
| 2 | Three `float4` rows per blocker | World vertices in metres, first W stores the source slot |
| 3 | One `float4` per ray | Cosine-weighted unit hemisphere direction in local coordinates |
| 4 | Writable `uint4` per texel | Packed RGBA8 tangent normal and ORM, source slot and blocked ray count |

Slots are exact positive integers in binary32. Zero denotes unused space. The [host packet](../render/bake/dispatch.blood) enforces the cell limits, prefilters blockers by coverage and mask, and supplies a dummy row for an empty blocker view while keeping its count zero. The kernel writes zero to unoccupied texels. Its signed subarea test assigns a shared edge to one triangle. Plane depth uses the supplied unit sample, with both bias and radius included. Rounding near edges and channel thresholds still needs explicit comparison with the CPU plate.

## Run resident DirectCompute passes

Use [`DxComputeBatch`](dx/compute/batch.blood) to plan a Windows compute list for FLIP, Pyro, skinning and baking. The [DirectCompute guide](../../docs/direct-compute.md) covers packet layouts, GPU pressure solving, skinned blockers, the final readback and the independent CPU oracle. The queue checks shader model 6.6 without requiring DXR. The existing [ray query](../../docs/dxr-query.md) still checks DXR separately.

## Submit custom compute passes on Direct3D 12

The generic pass backend implements the [pass contract](../pass/contract.blood) on Windows x64 Direct3D 12. It keeps show-neutral pass specifications, frame plans and receipts from the [frame plan](../pass/frame.blood) and [receipt](../pass/receipt.blood) modules and adds [`DxPassProgram`](pass/dx/compile.blood), the linear [`DxPassSession`](pass/dx/device.blood), request validation in [`pass/dx/request.blood`](pass/dx/request.blood), submission recording in [`pass/dx/execute.blood`](pass/dx/execute.blood) and the Win64 pass calls in [`pass/dx/abi.blood`](pass/dx/abi.blood).

Call `compile_dx_pass(spec, compiler)` to validate one `.Dxil` pass specification before opening an adapter. `.Dxc` compiles HLSL as `cs_6_6` with the Windows SDK 10.0.22621.0 x64 `dxcompiler.dll` and `dxil.dll`, strict IEEE math, `-O3` and `-WX`. `.Fxc` compiles as `cs_5_1` with `d3dcompiler_47.dll`. `.Auto` prefers DXC and falls back to FXC only when the DXC toolchain is unavailable. The entry point is selected with `-E`, so a missing entry fails compilation. Reflection validates the shader version, exact thread group dimensions, resource count, register, space, access kind, structured stride and constant buffer byte size. The DXC path checks the DXBC container, the DXIL program and the compute PSV0 part; the FXC path checks the DXBC parts and its `SHEX` or `SHDR` program part. `DxPassProgram.receipt()` returns a deterministic `DxPassProgramReceipt` that binds the F5a `PassReceipt` to the validated reflection summary, artifact digest, compiler and shader model.

Open a session with `DxPassSession.open(DxPassOptions { request, compiler })` using an explicit `DxQueryRequest` (`allow_hardware`, `adapter_index`, bounded timeout and `budget`). The session owns one Direct3D 12 device, one queue and fence, one event, a shader-visible CBV/SRV/UAV descriptor heap of 2,048 descriptors, a session-local pipeline cache keyed by the pass specification digest, and resident frame textures. `prepare(spec)` compiles and caches one pipeline, returns its program receipt and advances `cache_stats()` (`pipelines`, `hits`, `misses`). `run(request)` submits one run against a caller extent. `run_frame(request)` submits a `PassFramePlan` as one command list with one fence. Both return a `DxPassReport` with the adapter, deterministic `DxPassReceipt` (`plan_digest`, `input_digest`, `artifact_digests`, `runs`, `groups`, `fence_value`, `readback_digest`, `readback_bytes`), per-run program receipts, ordered readbacks and per-call cache counters. `close(move session)` drains and releases owned resources.

Each binding slot maps to register `bN`, `tN` or `uN` at space zero: uniform bindings are constant buffers, readable storage and textures use SRVs, writable storage and textures use UAVs. The session binds every slot through a one-descriptor root table, creates typed, structured and CBV descriptors per submission, and writes descriptors before submission. Uniform bytes are staged once per submission. Storage buffers are device-local structured buffers copied from one upload region; `DxPassRunInput` and `DxPassFrameRequest` bind them by buffer index and the descriptor exposes `bytes / stride` elements. Texture bindings use resident `PassRole` targets: `Color` and `ColorAlt` form a ping-pong pair whose logical mapping swaps when a run completes with `swap_after` true, `ThingId` and `Depth` are role-bound textures, and `Work(0..7)` are scratch textures. Frame targets persist for one session extent and are reallocated when the extent changes. Resource state transitions precede each access, a global UAV barrier follows every dispatch, and readback copies each requested target to one readback buffer. Buffer reads return the exact bytes; role reads return tightly packed rows in the format's native pixel size.

Validation rejects malformed specifications, plans and inputs before device submission: unique slot values, exact uniform lengths, storage buffer indices and stride divisibility, uniform and storage coverage, role format consistency across runs (including a shared `Color` and `ColorAlt` format when any run swaps), readable role and buffer targets, at most 4,096 runs and reads, at most 2,048 descriptors across one submission, and a source limit of 1 MiB. Errors use `floki_core.FlokiError`: `.Unsupported { feature }` for non-`.Dxil` targets, unsupported hosts, missing compilers, old shader models, software adapters or missing adapters; `.Invalid { field }` for contract, binding, reflection, container, device and retained-work failures; `.OutOfRange` for budget and capacity limits. The session charges the descriptor heap before allocation, computes exact texture allocation sizes with `GetResourceAllocationInfo`, and charges the resulting persistent frame targets plus temporary upload, storage and readback buffers against the request budget before creating any of them. Submissions are synchronous, so one fence completes before the next reset or allocation. An unresolved or timed-out fence retains the owner and temporary work, sets the session failed and requires closing in a disposable process; `close` returns `pass.close.retained` while work is pending.

The current support boundary is Windows x64 Direct3D 12 with shader model 6.6, using the reviewed Pure Blood `kernel32.dll`, `d3d12.dll`, `dxgi.dll` and `d3dcompiler_47.dll` calls only. All eight `PassFormat` values create and bind: writable formats use `ALLOW_UNORDERED_ACCESS`; `Rgba8UnormSrgb` is read-only sampled; `Depth32Float` uses a typeless `R32_TYPELESS` depth resource with an `R32_FLOAT` SRV. Host-provided texture uploads are not implemented, so read-only sampled and depth texture contents are uninitialized until a graphics or future upload path writes them. Each session supports one resident extent at a time. The Direct3D backend returns `.Unsupported` for `.MetalSource` and `.Spirv`.

Run the CPU checks for the contract, validation and receipts with `blood --frozen --read-only-store test pkg/pass/contract_tests.blood pkg/pass/frame_tests.blood pkg/pass/receipt_tests.blood pkg/gpu/pass/dx/pass_tests.blood --engine native`. The [compiler checks](pass/dx/compile_tests.blood) validate DXC and FXC artifacts, containers and negative reflection cases on Windows without opening an adapter: `blood --frozen --read-only-store test pkg/gpu/pass/dx/compile_tests.blood --engine native`. The [hardware checks](pass/dx/hardware_tests.blood) require an explicit tagged run on the selected RTX 4070 Ti and cover storage and uniform parity, pipeline cache reuse, resident color ping-pong, work texture read-after-write, all writable formats, sampled sRGB and depth inputs, consent and budget gates, and repeated clean close cycles: `blood --frozen --read-only-store test pkg/gpu/pass/dx/hardware_tests.blood --engine native --tag hardware`. Use `--skip-tag hardware` on hosts without a reserved device.

## Run a Metal compute pass

The [typed executor](../metal/README.md) owns compilation, reflection, command submission, GPU timestamps and readback. Use `floki_metal.PassHost` with `floki_pass.MetalOptions`. Applications fetching only the executor avoid the platform driver's callback and mapped-memory requirements. The [shared device implementation](../internal/mtl/README.md) also serves the renderer, worker probe and solver.

## Plan resident cloth contact

- Keep the [source pins](solver/cloth.blood) paired with the [sphere builders](../cloth_xpbd/sphere.blood). The shared kernel now resolves a snag by node. The fixed C01 template continues to require the no-snag sentinel.

Pass one packed `SolverCloth` template and a [sphere shader](../cloth_xpbd/sphere.blood) to [`solver_cloth`](solver/cloth.blood). The 15 by 20 sheet accepts 1 to 1,200 consecutive sphere records, starting one tick after the template's start tick. Record one group of 128 threads per tick. Rebind `t0` to its 128-byte job row, keep `t1` through `t9` and `u0` through `u2` resident and order storage writes after every dispatch. Metal uses indices 0 through 12 in the same order.

Copy all three histories after the final barrier. For zero-based tick row `i`, the vertex, metadata and contact byte offsets within their respective ranges are `9600 * i`, `32 * i` and `1200 * i`. Validate completion and compare every row with the independent CPU reference. The [planning tests](solver/cloth_tests.blood) check bindings, admission and record integrity without using a device.

## Chain Vulkan compute passes

Use [VkChain](vk/compute/plan.blood) to plan typed storage, dispatches and terminal reads. The [Vulkan compute guide](../../docs/vulkan-compute.md) explains how to compile the modules, check input generations and observe a compact gas field. The [executor](vk/compute/execute.blood) keeps one device-local allocation resident between passes.

## Prepare a Vulkan v1 frame

Use [VkFrame.prepare](vk/render/scene.blood) to validate a camera and its sidecars and pack hardware instances without a graphics device. Use [render_frames](vk/render/frame.blood) for a bounded batch or [VkFrameRenderer](vk/render/renderer.blood) for a stream of one extent. The [frame guide](../../docs/vulkan-frame.md) covers device ownership, [physical device identification](vk/render/identity.blood), decoded centre layers and tightly packed RGBA8. Hardware requires an explicitly selected Windows x64 adapter and a dedicated process.

## Check the Vulkan kernel offline

The [NPR inspector](npr/dxil.blood) checks a separate, fixed kernel. Both sets of [Slang reflection](npr/layout.blood) must agree with the HLSL declarations derived from Blood records. The inspector checks dispatch dimensions, resource bindings, [SPIR-V](npr/spirv.blood) member offsets, array strides and ray queries, plus the member names, scalar types, offsets and stride in each DXC resource listing. The [build program](../../scripts/compile_slang.blood) compiles the returned C assertions against the native header and runs DXV on the binary.

Run `blood --frozen test pkg/gpu/npr/npr_tests.blood` for parser tests with synthetic inputs. Follow the [Vulkan build guide](vulkan/README.md) to check actual compiler outputs on a Windows build host. Neither step opens a device.

## Run a solver on Apple silicon

On the main thread, provide `std.Unsafe`, then `floki_gpu.apple_probe.Runtime`, `Metal`, `RayMetal` and `SolverCounters` from that namespace. Call [`apple_probe.run_solver(options, plan)`](solver/metal/dispatch.blood) with a sealed `.MetalSource` [plan](solver/dispatch.blood). Use [`floki_pass.MetalOptions`](../pass/device.blood) to grant hardware access, select the expected registry ID of the default device and cap total Metal memory in bytes. Access defaults to disabled. The recorder checks Metal 3 support and the live budget, compiles the plan's in-memory source with safe math and creates one pipeline per entry. Each program identifies that source by digest and byte count. The reflection digest is empty.

The [recorder](solver/metal/commands.blood) checks each kernel's threadgroup width against the device and pipeline limits. Sentinel and particle kernels use 64 lanes and retain their original bindings, including 256-byte-aligned particle uniforms. [Shared buffers](solver/metal/storage.blood) stay resident across batches of up to 128 passes. For cloth, seam, island and ocean plans, the recorder ends each batch at a complete tick. A three-pass ocean tick leaves room for 42 whole ticks in one command buffer. Each pass after the first waits for the preceding fence, including across command buffers. The recorder stages each requested checkpoint before another pass can overwrite its source. A private shared event signals the cumulative dispatch count. Only a completed command with the expected event value permits readback.

For [resident cloth](solver/cloth.blood), supply the exact [`sphere_metal_source()`](../cloth_xpbd/sphere.blood) in `SolverCloth` and call `solver_cloth(.MetalSource, move input, budget)`. The [compiler](../internal/mtl/pipeline.blood) requests precise FP32 functions in addition to safe math. The pinned shader disables contraction. Each tick dispatches one 128-lane group. Slot 0 advances by one 128-byte job row, while slots 1 through 12 keep their full buffers. After the last tick, one blit encoder copies all vertex, metadata and contact histories in that order. Use `plan.outputs()` to locate the three ranges in the verified readback. A full 1,200-tick run occupies 12,998,400 readback bytes.

Use `report.completion` for the verified bytes, program identities and ordered dispatches. [Counter collection](solver/metal/counters.blood) prefers compute stage boundaries, then dispatch boundaries. Each available clock records raw GPU ticks and a frequency calibrated with paired CPU and GPU samples. Unsupported counters leave `clock` empty. A failed sample or command fails the run. [Host timings](solver/metal/timing.blood) report nanoseconds separately. The wait includes submission and GPU completion, so adding GPU time to it double counts work. `buffer_bytes` charges allocated Metal buffers and `peak_bytes` is sampled total usage including the baseline.

After `blood pkg fetch` and `blood --frozen check`, run the [dispatch controls](solver/metal/dispatch_tests.blood) and [clock controls](solver/metal/timing_tests.blood) with `BLOOD_NO_VERDICT_CACHE=1`. Use `--skip-tag hardware` for CPU-only runs. The second command requires an authorized Apple silicon device. It checks all 67 sentinel words, rejects the altered arithmetic against the original reference and checks a checkpoint followed by 128 overwrites. Run it in a dedicated process. The storage test compares live Metal allocations against a warmed baseline after successful releases and late budget failures.

```sh
blood --frozen --read-only-store test --release --engine native pkg/gpu/solver/metal/dispatch_tests.blood pkg/gpu/solver/metal/timing_tests.blood pkg/gpu/solver/cycle_tests.blood --skip-tag hardware
blood --frozen --read-only-store test --release --engine native pkg/gpu/solver/metal/dispatch_tests.blood pkg/gpu/solver/cycle_tests.blood --tag hardware
```

## Check inline ray queries

The [query generator](vk/query/shader.blood) emits one Slang program for the [Vulkan](../../docs/vulkan-query.md), [DXR](../../docs/dxr-query.md) and [Metal](../../docs/metal-query.md) paths. Each path checks the source, compiler output and reflection before dispatch. The [scene bridge](../render/scene/query.blood) preserves the correspondence between measurements and authored surfaces. Use the [CLI](../cli/README.md#prepare-and-audit-an-offline-compute-program) for offline builds. A device run requires separate permission and a dedicated Windows x64 or Apple silicon process.

## Layered finishes on the film camera

The [finish record](../film/material.blood) separates shared surface parameters from contact fractions at the vertices. Use a one-based `FilmTriangle.finish` into `FilmScene.finishes`. Zero selects the ordinary vertex material. A finish accepts diffuse and conductor triangles with zero `texture_scale`. Its grain size replaces that frequency. Assign adjacent faces by one-based index in `neighbours`, opposite each corner, only at bevels. Both faces must contain the same edge endpoints. Leave flat triangulation diagonals at zero.

The [surface program](film/shaders/finish_program.blood) evaluates the same layers on direct and reflected paths. It estimates signed curvature from the normal field. At a shared crease it blends towards the adjoining normal within the requested radius. Four short visibility rays measure cavity occlusion. Dust favours sheltered surfaces, while the soil plane and gravity direct mud and water streaks. Liquid contact, scorch and artwork masks each have ten bits per vertex. A water film also covers the artwork.

The shader changes surface normals, without moving the silhouette. Use actual geometry for larger edge profiles. The four-ray estimate can miss small occluders. Weathering uses world coordinates, so moving objects require care to avoid sliding grain. The contacts describe the current exposure. The caller retains their history.

## Choose the display response

The [development graph](film/host/development.blood) reconstructs the linear samples and spreads bright light before applying the [print response](film/shaders/print.blood). Use the default `.Natural` stock for the studies. The `.Emulsion` stock uses a [fitted filmic curve](https://knarkowicz.wordpress.com/2016/01/06/aces-filmic-tone-mapping-curve/) with a luminance-dependent reduction in saturation. This approximation does not implement a full ACES output transform. The `.Tape` stock adds imperfect channel registration, line noise and a darker lens edge. Each eye is developed in its own raster.

Select [lighting](../film/scene.blood) on `FilmScene` and [print stock](../film/scene.blood) on `FilmDevelopment` independently. The [ink camera](film/shaders/pen.blood) traces four neighboring rays, suppresses seams along planar triangles, and quantizes direct light and cast shadow before drawing slope breaks. Its print keeps the colored fills and pen edge without the highlight spread used for optics. [Gouache and engraving](film/shaders/pigment.blood) combine directional pigment or etched shading with their own print curves. The latter uses crossed lines whose density depends on incident light. The screen frequency follows the height of the sensor, keeping the lines at the same scale on either side of a split view. A separate vermilion pass follows red lacquer and lantern light.

The [studio diffuser](film/shaders/diffuser.blood) faces the focus point. Its half width equals the source radius and its half height equals 0.66 times that radius. The sampled position, projected emitting area, falloff and shadow limit all refer to that plane. The sampler combines one uniform draw on that area with one GGX half-vector draw. It weights both by the sum of their densities in solid angle. Reflections also see bright panels and a dark flag in the surrounding tent. The [outdoor model](film/shaders/weather.blood) places snow on exposed slopes and uses separate extinction for mountain air and winter fog. Set `FilmTriangle.shed_snow` for moving or heated surfaces that shed the winter deposit. The winter model breaks up snow on exposed paving along the wind direction and filters the crust at the projected pixel width. A passing face marked `shed_snow` leaves the ground cover intact. The alpine snow line remains elevation driven. Alpine rays see a 6.4 km range with a position-dependent secondary ray offset. The [cumulus model](film/shaders/cumulus.blood) stratifies each camera sample across 20 intervals through the configured cloud band and traces three samples toward the sun at each occupied interval. The interior camera includes a short-range diffuse bounce approximation. Each lighting selection travels in the source directory even in a scene with no lamps or cloud bank. The neutral path still omits an empty directory.

The display pass stores the raster height in the low 16 bits of the third header word and the stock code in the high 16. The output tag combines that code with the full grain seed. The [row checks](film/host/stock_tests.blood) reject neutral rows submitted as a tape print.

## Dispatch camera post processing

[`floki_gpu.post.shaders`](post/shaders.blood) emits one compute library for
`.Hlsl` (DXIL or Slang SPIR-V, SM 6.6) or `.Metal` (MSL 3.1). Select one
entry per dispatch. Use 8 by 8 threads and round the dispatch up to cover
the output. Bind a 128-byte `Parameters` record at slot 0, the source at 1,
auxiliary data at 2, near tile maxima at 3 and a separate destination at 4.
Image and auxiliary buffers use row-major float4 records. Bind valid unused
buffers for Metal. Width and height describe the destination except for
`bokehTiles`, which takes the full image dimensions. Insert a resource
barrier before consuming each output.

| Entry | Inputs and operation |
| --- | --- |
| `atmosphereFog` | Supply ray length in metres, unit ray Y and the cosine toward the sun in auxiliary XYZ. The [height integral](post/atmosphere_fog.blood) uses one exponential profile for Rayleigh, Mie and absorption. Supply incident sky radiance and attenuated solar irradiance. This is single scattering with a constant source along each segment. |
| `bokehTiles`, `bokehDof` | Supply positive axial depth in metres in auxiliary X. Reduce negative CoC magnitudes into a ceil-divided 8 by 8 tile grid, then bind that result at slot 3 for the full-resolution gather. [Lens](post/bokeh_dof.blood) uses mm for focal length and sensor height, metres for focus, 5 to 64 blades and a 1 to 64 pixel radius cap. Curvature and cat-eye strength range from 0 to 1. A single depth layer can only reconstruct visible background samples. |
| `bloomFirst`, `bloomDown` | Halve both dimensions each time. Stop before an odd dimension. The [first reduction](post/bloom.blood) applies the soft threshold and normalized Karis weights at the texel and overlapping box levels. Later mips use the linear 13-tap filter. |
| `bloomUp`, `bloomResolve` | Double both dimensions. Read the coarser mip at slot 1 and the corresponding finer mip at slot 2. The tent radius is in coarse texels. Resolve the last step against the original AP1 image. The intensity redistributes the selected light and preserves the remainder. Karis suppresses isolated spikes, so only the linear filter has unit impulse gain. |
| `toneMap` | Select `Formation.code()` and `Gamut.code()`. Feed exposed AP1, then encode the resulting D65 display-linear RGB separately. See the [color reference](../color/README.md#filmicblood). |

The passes follow [Hillaire's aerial perspective model](https://doi.org/10.1111/cgf.14050),
[Jimenez's multiscale filters](https://www.iryoku.com/next-generation-post-processing-in-call-of-duty-advanced-warfare/)
and [near and far tile processing](https://gpuopen.com/manuals/fidelityfx_sdk/techniques/depth-of-field/).
Run `blood --frozen test pkg/color pkg/gpu/post --engine native` to check
the CPU oracles, source and buffer layouts. The library leaves dispatch
and display encoding to the caller. Device parity requires a separate run.

## Material coordinates and practical lights

Select one [relief](../film/material.blood) for trunk grain, plaster, fired clay, chipped enamel, brushed metal, rubber, wet paving, canvas, waxed fabric or glazing. Leave `finish` and `texture_scale` at zero. Glass needs a liquid interface without foam. Use the other patterns on solid surfaces. For moving parts, assign the three positions in the original, undeformed object to `FilmTriangle.rest`, in metres and in vertex order. A torn sail can have two positions for a corner in the world and one in the original pattern.

The [surface program](film/shaders/relief_program.blood) interpolates this chart on primary and reflected paths. It attenuates [fine structure](film/shaders/grain.blood) using a projected pixel width. On [wet paving](film/shaders/fabrication.blood), shallow depressions smooth the normal and return a Fresnel-weighted reflection of the surroundings. Use geometry for tread blocks, ropes, individual rivets and any relief visible in silhouette.

Add up to twelve [local lights](../film/scene.blood) to `FilmScene.lamps`. Give each source a position, radius and linear intensity. Aim its unit direction from the lamp into the scene. The beam fades from the inner direction cosine out to the smaller outer cosine. Both default to -1 for a bare bulb. [Camera rays](film/shaders/practical.blood) also sample scattered light along the visible segment for lamps with positive `scatter`. The finite shadow ray ends one radius before the source. Keep the luminous housing inside that radius and opaque shades outside it.

An optional [cloud bank](film/shaders/clouds.blood) uses a base altitude, depth, horizontal scale and wind displacement in metres. Advect the displacement with the shutter clock. The eight density samples estimate single scattering with a sunward density probe. The local volume still supplies nearby mist, spray and smoke.

## Layered optics and heterogeneous volumes

These procedural Blood APIs are independent of film scene serialization and the film path integrator. The caller supplies unit directions pointing away from the shading point, in the local frame with positive view z. Run `blood --frozen test pkg/gpu/optics --engine native` for the CPU physics and shader source checks.

Build [GgxLut.new()](optics/ggx_multiscatter.blood) once and share it across materials. The GGX slope width is `max(0.001, roughness²)`. The first 257 rows of the float buffer store directional single-scatter albedo. Column and row coordinates are the cube roots of the view cosine and normalized slope width. The final row contains cosine-weighted averages. Use the Turquin gain or the reciprocal Kulla-Conty lobe for a given interface. The latter takes the channel's hemispherical Fresnel average.

Call [OpenPbrMaterial.prepare()](optics/openpbr.blood) when authoring parameters change. This isotropic [OpenPBR 1.0](https://github.com/AcademySoftwareFoundation/OpenPBR/tree/v1.0) closure combines [Zeltner LTC fuzz](https://github.com/tizian/ltc-sheen), an absorbing GGX coat, metal, dielectric reflection, energy-preserving Oren-Nayar diffuse and thin-wall transmission. It uses exact conductor Fresnel with n fixed at one and k derived from normal reflectance. The ideal reflector uses Kulla-Conty. Finite conductors use the smaller of the two directional Turquin gains for reciprocity. A conservative Fresnel envelope reserves energy for each interface, so a layered white surface can return less than unity. The local subsurface exit contribution is included in `value` and also exposed in `subsurface` for replacement by spatial transport.

[OpenPbr.sample](optics/importance.blood) takes three independent uniform variates in [0, 1). Multiply the returned value by `abs(wi.z) / pdf` for a nonzero density. Use `OpenPbr.evaluate` for a supplied direction. The PDF covers both hemispheres and includes both preimages of folded visible-normal reflections.

[ThinFilm.reflectance](optics/thin_film.blood) takes exterior cosine and wavelength in nm. Set `k_base` to zero for a dielectric or supply the positive extinction coefficient of a conductor. `acescg` integrates the unpolarized Airy sum from 380 through 780 nm. The [observer](optics/observer.blood) uses the [CIE 1931 two-degree functions](https://doi.org/10.25039/CIE.DS.xvudnb9b) at 1 nm, linearly interpolated D60 at 5 nm, trapezoidal endpoints and the [XYZ to AP1 matrix](../color/spaces.blood). Each channel is normalized by its response to a perfect reflector. The prepared surface stores 1,025 incidence samples and their reverse cumulative maxima.

[MajorantGrid3D.new](optics/air3d_volume.blood) accepts the lower corner, cell widths, dimensions and x-fastest cells. Bound the world-space density callback everywhere in each cell by `sigma_max` in inverse world units. A zero bound means vacuum. `free_flight` returns the distance from the first endpoint or a miss. `transmittance` supports ordinary ratio tracking, residual tracking with constant `sigma_c`, and the leave-one-out U-statistic. Keep estimates above one when the control overshoots. Clipping them biases the mean. For `Air3DPhase`, use asymmetries strictly between -1 and 1 and a backward mixture fraction in [0, 1].

[optics_shader](optics/shaders.blood) emits a library for Slang SM 6.6 or Metal 3.1. Supply an entry point and bind the following buffers. Compilation alone does not establish device parity.

| Producer | Buffer layout | Device use |
| --- | --- | --- |
| `GgxLut.upload` | 257 × 258 floats | `opEnergy`, `opEvaluate` |
| `OpenPbr.upload` | Eight float4 lanes, 128 bytes | `opSample`, `opEvaluate` |
| `OpenPbr.angles` | 2 × 1,025 float4, dielectric RGB and coat | `opEvaluate` |
| `airy_observer` | 401 float4, signed weights and wavelength | `opAiryRgb` |
| `MajorantGrid3D.upload` | One float2 per cell, bound and control | `opAir3D` |

For [opAir3D](optics/volume_program.blood) also supply one float per vertex of the x-fastest grid with one extra sample along each axis. The shader interpolates the field trilinearly. Modes 0, 1 and 2 select ratio, residual and U-statistic tracking. A negative result indicates a sampled bound violation or insufficient distance precision.

<details>
<summary>Observer data attribution and redistribution terms</summary>

The transformed observer weights use the [Colour datasets](https://github.com/colour-science/colour/tree/837c4e3ca73ab0ada5f84003d4bcf48a215b4e5a/colour/colorimetry/datasets) for CIE XYZ and D60.

Copyright 2013 Colour Developers

Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.

3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote products derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS “AS IS” AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE

</details>

## Sunlight through water

Set `FilmScene.transmit_sun` to trace [direct sunlight through liquid](film/shaders/solar.blood). The visibility ray keeps its direction and applies Fresnel loss at crossings. Each exit attenuates the preceding submerged segment using the liquid's linear transmittance per ten centimetres. A solid in the path blocks the light. The traversal also returns darkness if eight crossings do not resolve visibility. Use this model for separated bodies of water with outward normals.

The water solver supplies the ratio of focused to flat irradiance in `FilmVertex.sun_gain` on the receiving mesh. The default is one. Values from zero through 64 scale the directional source independently of the local lamp, diffuse sky and surface pigment. The host rejects invalid gains before upload. This separation lets a refracted footprint move across a fixed material.

For a shallow sea above a horizontal floor, set `lighting` to `.Lagoon` and leave `sun_gain` at one. With direct transmission enabled, the [lagoon model](film/shaders/lagoon.blood) traces four neighboring rays through the displaced surface at the first exit. It compares the refracted area at the receiver's height with a flat interface over a 26 cm span. This local estimate caps concentration at eight and returns unit gain at a broken footprint or grazing incidence. It does not sum rays from distant folds. The center ray still checks the full shadow path.

## Water films on stone

Set a stationary triangle's material to `.Mineral`. Give it a `texture_scale` from 1 to 4,096 grains per metre. Supply the liquid fraction at each corner in `contact.liquid`. Foam, artwork, scorch, bevel neighbours and finish indices must stay zero. The [upload](film/host/rows.blood) stores the three fractions as ten-bit values in the fourth material word.

The [mineral shader](film/shaders/mineral.blood) projects three scales of slope onto the tangent plane. It fades unresolved grain into the roughness term using the projected footprint. The water fraction reduces the exposed relief. It redirects a Fresnel fraction of the diffuse sky estimate into a reflection ray. On secondary paths, the same coating attenuates the continuation. This thin film changes reflection without adding another refracting shell. Use a liquid volume for standing water.

## Light from a hot surface

A triangle with `.Light` supplies linear radiance on both sides. The [film shader](film/program/camera.blood) traces one cosine-weighted ray from each diffuse receiver. If the nearest hit emits light, its interpolated, textured radiance replaces the sky estimate for that direction. Homogeneous haze attenuates the path. On a rough conductor only the worn fraction uses this estimate. A dark surface between the receiver and the emitter prevents the contribution.

This path samples visible emitters directly. It does not follow a second diffuse bounce or refract through a window. The separate camera and reflection paths still integrate the volume and traverse liquid interfaces.

## Atmospheric and liquid transport

Use `sun_radius` for the tangent of the light's apparent half-angle. Zero selects parallel rays. `haze` is the homogeneous extinction in inverse metres along finite paths. The voxel volume integrates separately. A [curl field](film/shaders/vorticity.blood) displaces lookup points for combustion and tapers at the lattice bounds. This adds unresolved optical motion without changing the solved parcel history.

For each liquid triangle, supply a coverage from zero to one in each vertex's `foam` field. [The camera](film/shaders/surface_light.blood) stores three ten-bit fractions in the fourth material word. Solid surfaces reserve that word for their finish table. A moving pattern follows the horizontal tracer displacement in `foam_drift` (X and Z in metres). Pores inside the patch trade transmission and specular response for diffuse scatter. Full coverage blocks the direct shadow ray. Clear water retains the focused sunlight from the receiver.

On a liquid face, leave `texture_scale` at zero for the smooth interface. A positive value from 1 to 4,096 specifies [air cell frequency](film/shaders/whitewater.blood) in cycles per metre. Resolved capillary slopes alter the direct light normal. Their unresolved part broadens the microfacet lobe. Reflection and refraction use the underlying mesh normal. Where foam covers the surface, each pocket has its own radius. Isolated pockets have round rims. Neighbours meet along thin films. Packing changes the light scattered towards the camera. The shadow and transmission paths continue to use the transported coverage. This separates the [fraction of water covered by foam from its reflectance](https://web.gps.caltech.edu/~vijay/Papers/BRDF/koepke-84.pdf). The scattering coefficients are a rendering approximation.

The `Lagoon` treatment transports the irregular margins of foam in the same moving coordinates. Within a raft it approximates three scattering opportunities and caps the return at the incident energy. Both `Lagoon` and `Quarry` use the cloud layer for open-sky rays when the scene supplies one. Mineral surfaces in the quarry share a folded bedding field in metres across the cut terraces.

Header rows 8 and 9 store the two offsets in their fourth components. Row 10 carries the extinction. The integer part of row 11's fourth component enables transmission and the fractional part supplies the solar radius. [Packing tests](film/host/dx_query_foam_tests.blood) cover the extremes, wrong material kinds and invalid floats.

## Expose a linear film strip on Windows

Call [`floki_gpu.film_transfer(scene, strip, budget)?`](film/host/camera.blood) before requesting a device. It checks the lens, geometry, material assignments, volume and sensor layout. The returned `FilmTransfer` separates tile count, thread groups, upload traffic, device input and readback bytes. Its aligned buffer total is a lower bound on allocation. The driver supplies acceleration structure and scratch requirements during submission.

The [combustion function](film/shaders/cinder_medium.blood) refines extinction and thermal radiance using the film program's world-space noise. Set `FilmVolume.combustion_s` to the shutter time in seconds for a combustion volume. The fourth component of header row 7 holds time plus one. Zero preserves the unmodulated grid. Both primary and reflected rays use the same flow field. [Cinder](../../docs/cinder.md) supplies a worked example.

A [`floki_film.FilmScene`](../film/scene.blood) contains smooth triangles, one extinction and emission grid, a lens frame and light inputs. The [camera compiler](film/program/camera.blood) lowers typed scalar and vector expressions to a closed Slang program. It uses the query pipeline bindings with a separate [DXIL admission check](film/host/receipt.blood). [expose_windows](film/host/windows.blood) checks the selected adapter, allocation budget, fence and absolute pixel tags. A strip must fit both the group and sample limits. Each pixel has two tagged records in one output buffer. One holds linear RGB. The other holds the first two luminance moments and the mean defocus radius. [Readback](film/host/rows.blood) validates both before returning a strip to the host.

The [Windows driver](film/host/windows.blood) checks the mapped byte range and keeps separate limits for 12-byte vertices, one aligned 64-byte BLAS instance, 16-byte shader records and replacement tile headers. The [row producers and decoder](film/host/rows.blood) work through private typed operations. They write directly into the upload and decode each tile's colour plane followed by its moment plane after the fence completes. A missing or mismatched tag rejects the strip, including black pixels.

Run `blood --frozen --read-only-store test --engine native pkg/gpu/film/host/rows_tests.blood` after the workspace check. The [CPU tests](film/host/rows_tests.blood) exercise mapping, guard words and a short final tile without opening an adapter. Use the [sunlight controls](../cli/README.md#check-sunlight-through-a-flat-interface) separately on an authorized DXR device.

At the first transparent surface the camera traces reflection and refraction separately. Both paths use the same [triangle query](film/program/camera.blood). The acceleration structure holds only opaque triangle intersections. Each ray finds its nearest triangle in one traversal, then the material determines reflection or transmission. An invalid ray clears the pixel tag and causes readback to reject the exposure. Glossy reflections draw from a digitally shifted 2D Sobol sequence, and a rough conductor splits once into eight stratified branches without recursion so small bright emitters reflected through glass stay smooth and energy-conserving. A smooth conductor or an interface with total internal reflection launches only one reflected ray. At later dielectric boundaries each path samples a Fresnel branch and continues for at most six intersections.

For a moving subject, implement [FilmSequence](film/host/shutter.blood) and call `expose_shutter_windows`. Give it the first strip and a count from 1 to 128. Each phase advances the sample index by the strip's sample count. The full range must fit within 65,536 samples. `prepare` builds one scene and `receive` consumes its validated, scene-linear output. The device, root signature and pipeline stay alive for the shutter. Each phase retires its own scene buffers and fence before the next scene begins.

Use the optional final `rows_per_submission` argument to bound each command list. A value of 540 delivers a 2,160-row image in four consecutive callbacks per phase. Each callback supplies its global first row and a completed fence. Accumulate at that offset and preserve the original sample indices. A zero limit delivers one callback per phase.

Publish the accumulated image only after the call succeeds. A callback error identifies the phase and its cause. Discard the frame on any error. If `retained_in_flight` is true, exit the isolated process. Its submitted resources and shared device must remain live until then.

Both film entry points require Windows x64. With hardware enabled, a valid timeout and a Linux target, each returns `UnsupportedHost` before reading the shader or invoking a scene callback. You can still plan a shot, mix the sound and verify transferred frames on Linux.

## Render a v1 scene on Windows

Run `blood --frozen test pkg/gpu/dx/frame/shader_tests.blood --engine native` on Windows x64. The [offline compiler](dx/frame/compiler.blood) accepts only the pinned [HLSL](dx/frame/shader.blood) emitted in Blood. It loads the system compiler, builds `paint`, `outline` and `finishPaint` for `cs_5_1` with strict checks, level-three optimization and warnings as errors, then [reflects](dx/frame/reflection.blood) the group sizes, structured buffer strides and registers. The test compares two builds on that host. It opens no device.

Open the [Blood renderer](dx/frame/renderer.blood) directly or through `GpuSession.open(.D3D12Nvenc, ...)` in a supervised process. The historical C D3D12 adapter has been retired. The [device](dx/frame/device.blood) uses one explicit hardware adapter index, feature level 12.0 and a nonzero dedicated-memory limit. Supply the expected LUID when the adapter must match a prior observation.

The [Windows frame guide](../cli/README.md#review-a-windows-v1-frame-plan) covers separate reference and candidate executables, offline input review and exact RGBA8 comparison.

1. Provide `std.Unsafe`, `DxProbeWindows`, `DxComCalls`, `DxQueryCalls`, `DxEncodeCalls`, `DxComputeCalls`, `DxFrameCompiler` and `DxFrameCalls`. Call `compile_dx_frame()?` once. The result owns the reflected programs.
2. Set `DxFrameOptions.device` to a `DxQueryRequest` with explicit hardware consent, index, buffer budget and a wait timeout from 1 to 60000 ms. Call `DxFrameRenderer.open(options, extent, shaders)?`. The [plan](dx/frame/memory.blood) reserves one upload for `max_instances` (default 32768) and three distinct targets of 32, 16 and 4 bytes per pixel. Each buffer is charged in 64 KiB units. The live DXGI limit also keeps 128 MiB free. Each image axis admits 1 through 8192. A 3870 by 2700 frame at full instance capacity needs 549,847,040 bytes of committed buffers and 591,659,008 bytes with readback. Raise the default 512 MiB request limit explicitly for this gate. Keep the live reserve in addition to that charge.
3. Prepare the [shared draw](frame/geometry.blood) with `floki_gpu.frame_v1.RenderFrame.prepare(packet, instances, scene, surfaces, lights)?`. Use `.None` with empty sidecars, or `.Some(scene)` with one surface per instance and up to eight lights. An empty light slice uses the scene lamp. Call `renderer.submit(draw)?` to wait for the prior producer and queue the three [passes](dx/frame/commands.blood). Call `renderer.finish()?` for an explicit wait.
4. Call `renderer.readback_rgba(mut dst)?` for the tight top-down RGBA8 prefix. The first read reserves reusable staging storage of four bytes per pixel. Inspect `renderer.adapter()` and `renderer.status()?` for identity, completed serials and memory. Always consume the renderer with `DxFrameRenderer.close(move renderer)`, including after failure. Record both operation and cleanup errors. On `retained_in_flight`, exit the process without retrying. The [fence](dx/frame/queue.blood) bounds event waits only.

### Inspect NV12 packing offline

The [video entry](dx/frame/nv12.blood) uses the [v1 color unpacker and packing equations](frame/nv12.blood). Its source and compiled program are separate from the three draw passes. Call `compile_dx_frame_video()?` with the same compiler providers as `compile_dx_frame()?`. The returned `DxFrameVideoShader` owns the reflected program. The encoder must supply the actual Y and CbCr plane offsets and pitches. An even width such as 3870 ends with two active bytes in each plane's last word.

Run `blood --frozen test pkg/gpu/dx/frame/nv12_tests.blood --engine native` to check the layouts. On Windows x64 the same command also compiles and reflects the program twice without opening a device.

### Open Windows video slots

With a borrowed [GpuSession](driver.blood), `session.encoder_engines(stream)` reads the cached count without `GpuHost` or `std.Unsafe`. Zero means the slot is absent, the backend does not report a count, or the driver supplied no count. `session.adapter_name()` requires only `apple_probe.Runtime` for the Metal owner-thread check. Opening and closing the session still require `GpuHost` and `std.Unsafe`.

In an isolated Windows x64 process, add `DxNvCalls` to the renderer providers. Use a previously verified NVIDIA LUID in [DxFrameVideoOptions](dx/video/memory.blood) and opt in with `allow_hardware: true`. Each video axis must be even and between 128 and 4096 pixels. Call [DxFrameEncoder.open(renderer, second, shader, options)](dx/video/encoder.blood) with the compiled video shader. Pass `.None` for two slots at the renderer's extent or `.Some(portrait)` for a different second extent.

Call `encoder.open_slot(slot, codec, fps)?` with slot 0 or 1, `H264` or `HEVC`, and 1 through 240 frames per second. Inspect `encoder.status(slot)` for its clock and optional engine count. `encoder.committed_bytes()` includes the shared scratch allocation and each open slot's texture and output buffer. `encoder.close_slot(slot)?` releases one slot. Reopening starts a new clock and fence. Always consume the owner with `DxFrameEncoder.close(move encoder)`. Report all errors and exit the process on `retained_in_flight`.

Use [encode_frame](dx/video/encode.blood) for one slot, `encode_pair` for two codecs from one draw, or `encode_views` for two independently submitted cameras on the same device. Each call waits for the selected draws and converts on the GPU. Only the compressed Annex B packets cross back to caller buffers. No RGBA staging buffer is required.

The returned `DxEncodedPacket.length` counts the bytes written. Call [`DxEncodedPacket.matches_annex_b`](dx/video/packets.blood) to verify an archived access unit slice against its codec and IDR flag independently of its stream offset. On a partial pair, inspect `DxFrameVideoFailure.completed` for the successful peer, `additional` for later faults and `cleanup` for secondary driver errors. A short packet destination stays untouched. The next selection of each affected slot requests an IDR with headers. Reopen a broken slot. A delayed submission flushes before retirement and also requires a reopen.

## Retire long solver runs between ticks

Use [`solver_windows_batched(request, plan)`](solver/direct3d/dispatch.blood) with `DxFrameCalls` for long DXIL plans. The [scheduler](solver/direct3d/batches.blood) submits up to 128 consecutive dispatches at a time on one compute queue. Each tick stays on one list. A missing, reversed or oversized tick fails before compilation. The timeout applies to each fence. Buffers remain resident. Each output is copied at its declared pass after the UAV barrier. The first list accounts for the host upload and the last for the host readback. The committed buffer budget includes all aligned query results.

[`timeline.batches`](solver/direct3d/timeline.blood) records half-open dispatch ranges, fence and observed completion values, host wait endpoints and calibration samples. Read the raw 64-bit timestamp pairs from `completion.dispatches` at the reported queue frequency. Per-batch device endpoints are optional. Keep host intervals separate when device time is unavailable. Exit the isolated process if `retained_in_flight` is set.

## Inspect hardware support on Windows

With the [pinned compiler](../../workspace.blood), `blood --frozen test pkg/gpu/vk/core/probe_tests.blood pkg/gpu/vk/core/probe_native_tests.blood` checks the Vulkan ABI using CPU callbacks. The [Windows guide](../../docs/windows-probe.md#run-the-cpu-checks) covers the DXGI and NVENC tables. Running the entire GPU package on Windows or macOS also selects hardware tests.

The [Vulkan loader diagnostic](../../docs/vulkan-probe.md) tests device selection, allocation, queue submission and fence release on x64. Explicit hardware selection is required. The CPU tests use native callbacks with injected failures. They never submit work to Vulkan.

[Paired NVENC encoding](../../docs/nvenc.md) accepts two independent RGBA8 views or same-adapter shared NV12 textures. Select H.264 or HEVC for each stream. The default request is disabled. The guide covers the CPU tests, packet metadata, fence ownership and remaining device checks.

The [DXGI and NVENC diagnostic](../../docs/windows-probe.md) opens a D3D12 device and two concurrent encoder sessions to inspect capabilities. It does not encode frames. Each probe owns its loader references and releases them on ordinary failure. See the respective guides for exceptional cleanup and the exact native symbols.

## Inspect hardware support on Apple silicon

Use the [Apple diagnostic](../../docs/apple-probe.md) for a Metal transfer and a separate H.264 sample encode. The [CLI](../cli/README.md#inspect-an-apple-device) can then check the ray calibration on that same registry ID. CPU callback tests and offline shader inspection open no device.

Use `apple_probe.encode_surface_pair` when a synchronous producer needs to borrow a live renderer. Metal pairs accept exact rational rates, including 24000/1001 and 30000/1001. `apple_probe.encode_upload_pair` prepares both sessions before borrowing one RGBA vector for the two ordered callbacks.

An explicit film `qp` in 0 through 51 selects VideoToolbox compression quality `1 - qp / 51`. VideoToolbox chooses the actual picture quantizers. Low-level clients that omit the optional request retain quality 0.9. The [configuration](apple/encode/config.blood) sets the rational expected frame rate and verifies hardware acceleration on both prepared sessions. The film adapter checks the registry ID and requested quality in `AppleEncoderMetadata`. The legacy packet projection leaves NVENC version and fence values at zero for Apple devices. Windows receipts still require the NVENC ABI and fences.

[Paired VideoToolbox encoding](../../docs/videotoolbox.md) has two explicit inputs. Use [`encode_apple_metal`](apple/encode/host.blood) with `.MetalPair` for two hardware encodes of one renderer-owned private RGBA8 buffer. The [Metal transfer](apple/encode/metal.blood) waits for the producer, writes one BGRA IOSurface and shares it between sessions. Check `report.matches_metal(request)`. The [hardware test](apple/encode/surface_device_tests.blood) supplies staged scanlines on a separate queue.

Use `encode_apple` with `.Nv12Upload` for independent camera clocks and dimensions. It packs BT.709 RGBA8 on the CPU and uploads NV12. Each slot can use H.264 or HEVC. Both entry points default to disabled hardware and require a fresh main-thread process for each enabled job.

## Develop the exposed image

For the [film studies](../../docs/film-studies.md), use [FilmDevelopment](film/host/development.blood) with the linear pixel average and the first two luminance moments from the entire shutter. Give it the total primary samples per pixel and a display seed. Four phases at eight samples per pixel give `samples: 32`. [The schedule](film/host/traffic.blood) can be computed without an image. Both sizes below use 22 buffers. The committed bytes include aligned upload and readback storage and exclude the camera and driver overhead.

| Sensor | Upload bytes | Readback bytes | Committed bytes |
| --- | ---: | ---: | ---: |
| 1920 by 1080 | 66,355,200 | 33,177,600 | 288,358,400 |
| 3840 by 2160 | 265,420,800 | 132,710,400 | 1,150,615,552 |

For 3840 by 2160, raise the default 512 MiB limit explicitly. For example, set `DxQueryRequest.budget.limit_bytes` to 2,147,483,648 on a device with enough headroom and use the same budget for `plan` and `compute_windows`. Account for current usage and reserves. Each full-resolution pass uses 64,800 by 2 groups of 64 threads. Both rows index the same image, including filter taps across the middle scanline. The eight glare reductions and seven expansions use one row of groups each. Rebuild and [verify the film shaders offline](../../docs/film-studies.md) before capture.

[The reconstruction passes](film/shaders/display.blood) exchange light symmetrically between neighbouring pixels. The wider pass only filters where both samples are defocused. The glare pyramid halves each dimension with upward rounding. The last pass applies lens falloff, white balance, a highlight shoulder, the sRGB transfer and triangular dither. The readback stores an opaque RGBA8 word, a one-based index, the seed and the complement of the colour word. The study checks all four before writing a PNG. Rainlight retains its original print path for paired measurements.

## Render a v1 scene on Apple silicon

The [Blood renderer](apple/render/renderer.blood) is the active Apple Metal 3 backend for both `apple_probe.Renderer` and `GpuSession.open(.MetalVideoToolbox, ...)`. The historical Objective-C Metal adapter has been retired. Run on a supervised main thread with Metal 3 on Apple silicon. All names below are in `floki_gpu.apple_probe`.

1. Prepare a draw with [`RenderFrame.prepare`](apple/render/geometry.blood). Pass the v1 frame packet, instance slice, optional scene, surface slice and light slice in that order. With `.None`, leave both sidecar slices empty. With `.Some(scene)`, supply one surface per instance and up to eight lights. An empty light slice uses the scene lamp. The [camera](frame/camera.blood) and [shared traversal builder](frame/geometry.blood) preserve object order and build a separate tree of bounds with forward escape indices. The [upload layout](frame/upload.blood) binds the 672-byte globals, 128-byte items and 32-byte nodes in a single allocation.
2. Provide `Runtime`, `Metal`, `RayMetal` and `std.Unsafe`. Open `Renderer.open(options, extent)` and immediately defer `Renderer.close(move renderer)?`. Use [`floki_pass.MetalOptions`](../pass/device.blood) with explicit hardware consent, the probed registry ID and an optional absolute working set cap. Each axis admits 1 through 8192 pixels. The [allocator](apple/render/storage.blood) charges three distinct private targets at 32, 16 and 4 bytes per pixel, the aligned scene upload and actual page rounding. Inspect `renderer.memory()` for current usage, recommended size and charged allocations, and use `renderer.adapter_name()` or `renderer.copy_adapter_name(mut dst)` to read the selected Metal device's bounded UTF-8 name prefix (up to 255 bytes, matching the v1 C adapter buffer without touching short destinations).
3. Call `renderer.submit(frame)?`. This [commits](apple/render/commands.blood) the three passes with fences between them. The next draw waits before reusing storage. Call `renderer.finish()?` to wait explicitly. For a CPU copy, `renderer.readback_rgba(mut dst)?` waits and blits into a reusable shared buffer allocated on demand. It writes only the first `width * height * 4` bytes in top-down RGBA order. Exit the process on `StillRunning`.

[`render_msl()`](apple/render/program.blood) generates the three entries in memory. The [pass table](frame/shader.blood) controls the declarations and the Metal encoder. [Windows](dx/frame/shader.blood) emits HLSL from the same equations with explicit register and loop bindings. [Distance fields](frame/fields.blood), [traversal](frame/traversal.blood), [lighting](frame/lighting.blood) and [image filters](frame/filters.blood) take no external shader input.

For paired hardware video, provide `Video` and `Compression` as well. Call [`renderer.encode_pair(request, draw, cancelled)`](apple/stream/video.blood) once in a fresh process. Use a [Metal pair request](../../docs/videotoolbox.md#send-one-gpu-frame-to-both-codecs) with the renderer’s registry ID and extent. The request reserves encoder memory separately. The draw callback receives the next zero-based frame number. Return `.Ok(.Some(frame))` with that number in the packet, `.Ok(.None)` to cancel or `.Err(error)` for a preparation failure. The cancellation callback runs after both submissions. Return true to discard the entire result. The [scheduler](apple/encode/shared.blood) waits for both drains before the next draw. A successful report must pass `matches_metal(request)`. A failure retains the producer error and the encoder cleanup details. Exit the process if `video.retained_in_flight` is true.

The [hardware tests](apple/stream/video_tests.blood) show the complete call and failure paths. Run `MTL_DEBUG_LAYER=1 blood --frozen test pkg/gpu/apple/stream/video_tests.blood --engine native` on an authorized Mac.

For incremental video, call [`FrameEncoder.open(renderer, options)`](apple/stream/encoder.blood) with the same providers, explicit hardware consent, registry ID and a per-slot frame limit of 1 through 1,000,000. Defer `FrameEncoder.close(move encoder)?`. The working limit covers two callback mailboxes and one shared BGRA image including allocation padding. Use an even width and height from 128 through 4096.

1. Call `encoder.open_slot(slot, codec, fps)?` for slot 0 or 1, `floki_gpu.H264` or `floki_gpu.HEVC` and an integer rate from 1 through 240. Each successful open verifies hardware use. `encoder.slot_info(slot)?` reports the next tick and keyframe requirement. The physical engine count is unknown.
2. Submit a draw, then call [`encoder.encode_frame(mut renderer, slot, force_key, mut dst)?`](apple/stream/write.blood) or `encoder.encode_pair(mut renderer, force_key, mut first, mut second)?`. Each receipt describes one Annex B access unit at the start of its destination. The slots keep separate clocks. A held image can supply another tick. Both sessions share one image for a pair.
3. On failure neither destination changes. An attempted submission consumes a clock tick and its unique callback token. After an output limit error, provide more room for the next write, which forces a new keyframe. Exit the process if `retained_in_flight` is true. Use `encoder.close_slot(slot)?` to drain a slot before opening a fresh sequence at tick zero.

### Check Metal packets on the CPU

Use [`report.check_metal_packets(request)?`](apple/stream/packet_checks.blood) to check a completed pair before handing its bytes to a consumer. This includes `matches_metal` for the device and session, then checks each tick, contiguous byte span, Annex B picture and IDR flag through the exact end of each stream. A decoder can still return all frames after losing a trailing byte. Retain the original packet lengths independently of the payload.

For incremental writes, save `encoder.slot_info(slot)?` before each call. Pass the written access unit alone to `receipt.check_packet(slot, before, force_key, unit)?`. For two slots use `floki_gpu.apple_probe.check_stream_pair(receipts, before, force_key, first_unit, second_unit)?` to check the shared surface as well as both clocks. Compare any unused destination suffix separately. Keep the movie consumer, independent decode and byte comparisons as separate checks.

For a Metal pair, set `request.record_sample_times = true` to retain one [Core Media timing record](apple/encode/sample_timing.blood) in `stream.sample_times` per packet. The default retains no extra array entries. Budget for those records separately from the compressed output. Each incremental `StreamReceipt` includes its own `timing`. Save that field when serializing receipts. Earlier receipt files lack it.

Each sample preserves value, timescale, flags and epoch for PTS, DTS and duration. The checks accept exact equivalent fractions and reject rounded times. An invalid sample DTS remains invalid in this record even when the packet uses DTS equal to PTS. Compare raw fields directly when identical representation matters.

Run `blood --frozen test pkg/gpu/apple/stream/packet_checks_tests.blood pkg/gpu/apple/encode/sample_timing_tests.blood --engine native` for [CPU packet controls](apple/stream/packet_checks_tests.blood) and [timestamp tests](apple/encode/sample_timing_tests.blood).

### Exercise the renderer and encoder slots

Run `MTL_DEBUG_LAYER=1 blood --frozen test pkg/gpu/apple/stream/stream_tests.blood --engine native` for the [two-clock hardware example](apple/stream/stream_tests.blood) on an authorized Mac. The [failure tests](apple/stream/failure_tests.blood) use a CPU provider to check partial opens, inline callbacks and uncertain completion.

Run `blood --frozen test pkg/gpu/apple/render/frame_tests.blood pkg/gpu/apple/render/storage_tests.blood pkg/gpu/frame/identity_tests.blood --engine native` for CPU checks of prepared bytes, validation errors and generated Metal source. On an authorized Mac, `MTL_DEBUG_LAYER=1 blood --frozen test pkg/gpu/apple/render/device_tests.blood --engine native` checks odd extents, buffer growth and six bit-exact comparisons between `GpuSession` and `apple_probe.Renderer` on the room fixture.

## Audit a camera exposure

[FilmSamples](film/host/camera.blood) reports the actual upload and readback ranges, explicit local scene storage and dispatch count in addition to the peak committed allocation. Keep all four quantities with the [camera receipt](../../docs/rainlight.md). A mapped upload has no second device-local input allocation. Its bytes count once per submission. An output includes both colour and guide moments.

[Tile dispatch](film/host/dispatch.blood) keeps geometry, the instance and shader rows in a single default-heap buffer throughout one exposure. Each dispatch covers whole scanlines, at most 65,535 groups of 64 pixels and at most 16,777,216 primary paths. Extra 16-byte headers update the same camera row after a resource transition. The output ranges are disjoint. A single copy returns the colour and moment planes for every tile after the last dispatch. The separate diagnostic query still reads the upload buffer directly.

A strip can cover up to 8,388,480 pixels and 67,108,864 primary paths per shutter phase. For a full 3840 by 2160 sensor use `first_row: 0` and `rows: 2160`. Four samples per phase take two dispatches and eight take four. Either choice totals 129,600 groups and 265,420,800 readback bytes per phase. For other widths, count the final partial group of each tile separately. The camera budget also covers the scene, acceleration structures and scratch storage.

## Visibility Buffer GPU ABI and compute shaders

The [`visbuf/`](visbuf/abi.blood) modules (`abi.blood`, `hlsl_binning.blood`, `hlsl_resolve.blood`, `metal_stages.blood`, `metal_resolve.blood`) define the byte-exact `@repr(C)` GPU ABI records (canonical 25+7 `VisPixel` packed via `VisPixel.pack_meshlet` / `visible_meshlet_id` / `local_tri_id` for up to `33,554,431` visible meshlets and `<= 128` local triangles/meshlet with `0` reserved for sky, `VisMeshletDesc`, `IndirectDispatchArgs`, `VisBufTileEntry`, 80-byte `VisBufResolveUniforms`, and `VisBufBlasHandoff` matching `floki_graph.GpuBlasRefitJob`), derive C11, HLSL, and Metal ABI headers via Blood `abi`, and generate Pure Blood HLSL (`cs_6_0` and `cs_6_6`) and Metal 3 compute shaders with exact mathematical and binding parity for Hi-Z Reversed-Z downsampling (`visbuf_hiz_downsample`), per-frame counter clearing (`visbuf_clear_bin_counts`), `8x8` tile material binning (`visbuf_tile_analyze`, `visbuf_build_indirect_args` emitting D3D12-safe 2D `<= 65535` dispatch grids with capacity clamping and overflow counters), and all five `LookBin` resolve kernels (`visbuf_resolve_openpbr`, `visbuf_resolve_retro_vhs`, `visbuf_resolve_soot_cel`, `visbuf_resolve_hair`, `visbuf_resolve_water`) routed explicitly via `visbuf_resolve_entry_for_bin` using direct `CalcFullBary` vertex-pulling, cancellation-free GGX, unit light directions, row-parity scanlines, OKLCH cel quantization, and explicit per-bin base offsets.

Run `blood --frozen test pkg/gpu/visbuf/visbuf_tests.blood --release --engine native` to verify bit-packing, 2D dispatch grids, shader math, ABI header derivation, zero-copy VRAM handoff validation, and deterministic HLSL and Metal 3 shader parity offline. On an authorized Apple silicon Mac, run `blood --frozen test pkg/gpu/visbuf/apple_device_tests.blood --engine native` to compile the generated Metal 3 library and construct all nine compute pipeline states directly on `MTLDevice`.

## Rigid contact data

Call [solver_rigid](solver/rigid.blood) with the source produced by
`floki_rigid.contact_source(metal, floki_sim_core.lbvh_source(metal))`
and the controls and pieces from [ContactScene.batch](../rigid/contact/scene.blood).
Use `metal = false` for `.Dxil` or `true` for `.MetalSource`. The source
pin covers the complete program. Other targets fail with `.Source`.
Prediction checks the last committed tick before the hierarchy resets.
The same buffers hold bounds and sorted pairs throughout the solve.
Every color reads a 32-byte control view and completes behind a device
barrier before the next color. All stages of one tick fit in one submission,
including eight warm-start passes, 64 color passes and both 17-level
merge sorts at maximum size. A single-tick plan omits the warm start.

Each snapshot costs `128 * bodies + 64 + 64 * capacity` bytes. The plan
charges all ticks, upload, storage and scratch before dispatch. A device
pair overflow reports `SolverFault` code 1 on the pair traversal. A color
overflow reports 524288 on the coloring pass. The reader checks the
traversal count or exhausted color mask and rejects a lone fault bit.

The [scene validator](rigid/admission.blood) checks clock bounds, chain
spans, normalized quaternions and per-color controls before dispatch.
The [frame validator](rigid/receipt.blood) reads the 128-byte piece rows,
16 hierarchy counters and 64-byte contact rows in order. Stale clocks,
overlapping colors, reordered IDs, excess friction and a healed fracture
are errors. The [negative controls](rigid/receipt_tests.blood) exercise
these checks without a device.

## Dispatch cloth and rod operations

Use [solver_fabric](solver/fabric.blood) with a [domain upload](../deformable/README.md#upload-a-fabric-solve), the matching source and an explicit budget. The [four layouts](fabric/resources.blood) use 64 threads, a 256-byte control row and a storage barrier after each pass. The reader checks the final sweep of a bend or contour relaxation and both winding classifications. Rods retain position, velocity, quaternion and angular velocity in lane order and return every tick. The bindings reject malformed incidence, escape indices, duplicate lanes and uninitialized observations. The [host trials](../cli/fabric/device_tests.blood) separately verify physical results.

Choose DXIL or Metal source. The solver rejects SPIR-V, including on machines with a Vulkan adapter.

The [solver catalog](solver/catalog.blood) selects a layout from the kernel family and checks it against the supplied buffers. The [fabric entries](solver/layout/fabric.blood) have their own register ranges. A rod plan and a rigid contact plan must each return their full tick history. Bend, winding and contour plans return only the final observation. Sparse continuum and swept hierarchy plans retain their own readback formats.

## Plan and verify solver dispatches

The [volume press](solver/press.blood) admits the 125-node specimen from [the deformation guide](../deformable/README.md#check-a-volume-press). Each tick [dispatches](press/schedule.blood) eight-color relaxation, nine parallel Schwarz solves and a shared line search. The [reader](press/receipt.blood) checks the tick, platen clearance and skin against the committed nodes. Press, rigid contact and rod plans all require complete tick histories. `SolverPlan.inspect_dxil` compiles the sealed program and checks every pass against reflection without opening a device.

[Solver plans](solver/dispatch.blood) own the initial bytes, shader source, ordered dispatches, bindings and readback ranges for one submission. Use `solver_sentinel(target, false, budget)` with `.Dxil` or `.MetalSource` to exercise 67 nonzero integers in two groups of 64. Each lane squares one value, reads its mirror and adds a lane term. The destination starts filled with `0xa5`. The control with `altered = true` changes the multiplier on the mirrored term from 17 to 19.

The [stage schedule](solver/cycle.blood) lists each program once in first-use order. A repeated entry keeps its register slots and may select different group counts and byte ranges. Each offset is relative to the current substep row. A zero row stride addresses a fixed table. Every view must fit its row or table and align to the element stride. Constant buffers require 256-byte alignment, including padding. A tick, including all substeps, fits in one batch of up to 128 dispatches.

Call `plan.validate(budget)` with the current budget before recording. Bind each pass's slices and order all storage accesses after every dispatch. Copy each output after its specified pass and barrier, then wait for completion before mapping. Record raw device clock ticks and frequency when available. Use `.None` for an unavailable clock. Keep compiler, device and driver records alongside the completion.

`plan.verify(completion)` checks the selected recipe, including the changed arithmetic on a control run. Apply `solver_verify_sentinel(completion.readback)` separately to both runs. The unchanged program must pass and the control must fail. [CPU tests](solver/dispatch_tests.blood) check these contracts without submitting device work.

```sh
blood pkg fetch
blood --frozen check
BLOOD_NO_VERDICT_CACHE=1 blood --frozen --read-only-store test --release --engine native pkg/gpu/solver/dispatch_tests.blood
```

### Query a swept hierarchy

[`solver_swept`](solver/swept.blood) records one tick on `.Dxil` or `.MetalSource`. Build a `SolverSwept` from the exact [domain program](../sim_core/README.md#sweep-a-contact-candidate), a pair capacity and one of these inputs.

| Input | Program | Supplied bytes |
| --- | --- | --- |
| `.Bounds` | `lbvh_source(metal)` | One 32-byte `Aabb3` per body, unique IDs, finite ordered bounds within ±10¹⁵ m and nonzero seven-bit channel masks |
| `.Features` | `swept_source(metal)` | The 80-byte records returned by `pack_sweep` |

Set `metal` for `.MetalSource` only. SPIR-V has no admitted recipe. Use 1 to 131,072 bodies and 1 to 1,048,576 pair slots. The [schedule](swept/schedule.blood) binds one 16-byte control view per merge level. Each level reads and writes disjoint halves of a resident buffer. Traversal skips rejected subtrees and tests each unordered pair once. An overflow sets a sticky fault. The solver rejects partial results.

After `plan.validate(budget)`, submit through `solver_windows_batched` or `apple_probe.run_solver` with explicit hardware access. Call `plan.verify(report.completion)` before interpreting bytes. The [receipt](swept/receipt.blood) starts with 64 bytes of counters. Word 0 gives the candidate count, word 1 the fault bits, word 2 the tick and word 3 the minimum fraction as binary32. The second output holds twice the requested capacity in 16-byte `BroadphasePair` records. Read only the sorted prefix of the reported count. Feature mode adds one 48-byte `SweepSample` per reserved pair, with the same live prefix. The fourth feature-mode output contains one 48-byte position record per feature. Read three header words for ID, packed channel and arity, and tick, followed by three xyz triples in metres. The device advances every vertex by the same minimum fraction before staging. A fraction of one in bounds mode provides no narrow-phase evidence.

Two failures identify the zero-based dispatch that raised the fault. A pair overflow returns `SolverError.Device` with code 1 at `.Pairs` when the reservation count exceeds capacity and the unfinished traversal count agrees. A zero step at an initial impact returns code 4 at `.Shorten` when the first round records impact and the position buffer remains untouched. D3D12 wraps these errors in `DxSolverFailure.Readback`. An unknown bit, inconsistent counters or malformed impact record fails the [receipt check](swept/receipt.blood) without confirming either hazard. Discard the whole tick in every failure case.

### Submit a seam, island or ocean history

[`solver_seam`](solver/seam.blood) accepts the two C43 planar seam drives (0.8 and 3.6 N/m) with the unloaded 20 by 28 mesh. A 128-lane group advances each of 2,400 ordered substeps. Only the 64-byte job view changes. The two job digests fix the grid spacing at 1/28 m and the step at 1/480 s. Stage all 45,158,400 node bytes followed by 12,288,000 trace bytes after the final barrier.

[`solver_islands`](solver/islands.blood) binds 1,200 consecutive 32-byte drives to `t0`, a 3,200-byte immutable world to `t1`, 6,259,200 bytes of history to `u0` and 528 bytes of pose residuals to `u1`. Metal uses slots 0 through 3 in that order. A 64-lane group advances one tick. Order both writes before the next tick, including across command lists. The residuals stay on the device. Read 1,304 history words per frame after the final barrier and compare the observed timing, geometry and contact colors with an independent reference.

[`solver_ocean`](solver/ocean.blood) takes immutable drive, spectrum and hull buffers. Each of 1,200 ticks uses the same 32-byte drive view for N row groups, N column groups and one vessel group, with 64 lanes and a storage barrier per pass. Metal slots 3 to 8 correspond to `t0` through `t2` and `u0` through `u2`. Stage the history after pass 3,600. Each frame has 128 binary32 words plus N² heights. At N = 256 the readback contains 315,187,200 bytes.

### Record material and vehicle motion

The [host packers](../cli/torture/dynamics.blood) construct plans for `.Dxil` and `.MetalSource` from the same initial conditions. Supply the complete source from the domain package. The planner checks its identity before it accepts the input. Run `plan.validate(budget)` again against the live device budget.

| Plan | Resident state and order | Observation |
| --- | --- | --- |
| [`solver_tet`](solver/tet.blood) | A 256-byte control row advances the force, predict and resolve stages. The node-to-corner list visits every element corner once. | Each resolved node occupies 32 bytes. A continuation uses the absolute tick of the first row. |
| [`solver_pile`](solver/pile.blood) | One thread per independent support graph predicts the bodies from bottom to top and transfers loads in reverse order. | Each body occupies 32 bytes. Observe the link flags and shear demand together. |
| [`solver_vehicle`](solver/vehicle.blood) | Each 32-byte drive controls a four-wheel chassis. The shader reads the world on the first tick and its preceding result thereafter. | One 576,000-byte history contains all 1,200 chassis and tire records. |
| [`solver_dam` and `solver_plume`](solver/continuum.blood) | The dam clears the lattice, scatters, projects grid velocities and gathers. The plume alternates two gas fields. | The final 24,576 liquid points or 65,536 gas cells precede 1,200 rows of [transport observations](solver/transport.blood). |

Use `plan.transport(result.readback.view_of())` after `plan.verify(result)` to obtain one [transport sample](../continuum/README.md#compute-contract) per tick. The dam reports particle and grid inventories plus the leading edge. The plume reports the fuel and soot balance, peak temperature above ambient and the highest hot, smoky layer. A missing lane, a stale tick or a change in the total without a matching source or sink rejects the history.

For tetrahedra and piles, pass `true` as the fourth argument to retain the state after each tick. An endpoint costs one frame. A history costs one frame per tick, including the last. Both recorders copy each requested frame after its write barrier and keep the original device allocation for the next tick. Insufficient staging space rejects the plan before execution.

### Submit a particle batch

Select `each_tick` when the order of every free slot matters. A full history checks each untouched stack entry against the preceding tick, even when a child consumes the entry. A final-only capture proves the order of newly released slots and the initial free stack if earlier ticks never spawned a particle. It cannot reconstruct an older stack after unrecorded births and deaths.

Use `solver_particles(target, move input, budget)` with a `SolverParticles` packet. Supply the complete [particle shader](../vfx/vfx_shaders.blood) from `vfx_hlsl_source()` for `.Dxil` or `vfx_metal_source()` for `.MetalSource`. The planner checks the byte count and BLAKE3 digest of the entire translation unit. Generate both targets at one revision when refreshing the pins. Exercise pool exhaustion, expiry, slot reuse and child creation on both devices before accepting new pins.

Start with `vfx_initial_counters(N, seed)`. Pack little-endian emitter and camera records in tick order, 320 and 144 bytes per tick respectively. Tick indices must be consecutive. Supply the upload's 64-byte nodes, scalar voxels and either one reversed depth image or one image per tick. Keep brick coordinates in strictly increasing signed XYZ order. The tag of brick `i` is its first voxel index, `512 * i`. Pass empty vectors for unused inputs. The planner provides valid minimum-size bindings. Set `draw_vertices` to zero for six vertices per instance.

The graph shares one pool, keeps constant views 256-byte aligned and binds a separate 32-byte sort record for each bitonic step. Each tick emits, simulates, compacts, emits children, prepares keys, runs every sort step and builds indirect arguments. A single slot needs no sort step. The two live lists exchange roles after every tick. Jobs, sorted entries, draw arguments and dispatch arguments have distinct storage even when they share registers.

`plan.outputs()` lists nine ranges per captured tick in order. They contain counters, free stack, live output, particles, auxiliary records, events, sorted entries, draw arguments and dispatch arguments. Each `offset` is a destination byte offset. Each `after` is a zero-based dispatch ordinal. The default captures the final tick. Set `each_tick` to capture every tick before its storage is reused. Restore storage access after intermediate copies. Inspect only active records. Completion checks cover the live and free partition, sort order, paired event slots, surviving lanes, child counts and indirect arguments. Both events in a pair refer to the original slot. Compaction pushes dead slots onto the free stack in lane order. Children pop them in reverse order and follow the survivors in the live list. The verifier checks this order even when only the final tick is captured. A zero trigger means no child request. Compare simulation results separately with the domain oracle.

A batch accepts at most 1,048,576 dispatches. Each buffer, the combined upload and the packed readback must each fit in 4 GiB. `plan.committed_bytes()` includes 64 KiB placement rounding for the resources and two staging allocations. The backend must also check its actual limits and account for pipelines, descriptors, timing storage and other live allocations.

## Stream D3D12 render targets directly to NVENC without CPU readback

The [direct NVENC subfolder](nvenc/direct/surface.blood) eliminates CPU RGBA readback and intermediate disk PNG roundtrips on Windows x64 NVIDIA hardware. At 1920 by 1080 RGBA8 60 fps, legacy readback alone moves 497.66 MB/s across PCIe (plus NV12 re-upload and PNG deflate/inflate). Direct streaming keeps frames in VRAM from render target through NVENC (`NV_ENC_INPUT_RESOURCE_TYPE_DIRECTX`), transferring only compressed Annex B H.264 (`avc1`) and/or HEVC (`hvc1`) bitstreams (~2 to 15 MB/s) across PCIe.

| Module | Responsibility |
| --- | --- |
| [nvenc/nv12_compute.blood](nvenc/nv12_compute.blood) | `DirectInputFormat` (`Rgba16Float`, `Bgra8Unorm`, `Rgba8Unorm`), Pure Blood HLSL SM 5.1 GPU BT.709 NV12 conversion and benchmark pattern shaders, D3D12 footprint alignment (256-byte row pitch, 512-byte plane offset), CPU IEEE 754 f16 + BT.709 OETF reference parity, and offline `d3dcompiler_47.dll` compiler and reflector covering `directNv12Convert`, `directRenderFilmScene` and `directRenderPattern`. |
| [nvenc/film_scene_compute.blood](nvenc/film_scene_compute.blood) | `DirectAuthoredFrame`, GPU structured word packing for authored `floki_film.FilmScene` shutter strata, codec-independent pre-encode SHA-256 digest (`direct_authored_frame_digest`), and Pure Blood HLSL SM 5.1 GPU ray-triangle compute shader `directRenderFilmScene` targeting `RGBA16F`, `BGRA8` and `RGBA8` VRAM surfaces directly. |
| [nvenc/direct/surface.blood](nvenc/direct/surface.blood) | `DirectCodecMode` (`H264`, `Hevc`, `Dual`), `DirectNvencRequest` (with `first_frame`, `authored_scenes`, and up to 1 TiB streaming output limit), `DirectSurfaceRing` (2 to 4 in-flight GPU surface fence state machine), measured `DirectNvencTelemetry` (defaults fail `verify_zero_readback` until real dispatches, zero readbacks, and zero pre-ring-full blocking stalls are observed), `DirectNvencSavings` (marking legacy baseline as estimated and direct transfer bytes as measured), and `DirectNvencReport.matches`. |
| [nvenc/direct/resources.blood](nvenc/direct/resources.blood) | Per-slot D3D12 command allocators, command lists, GPU scene upload buffers, GPU-local DEFAULT-heap surfaces and NV12 UAV scratch buffers, NVENC-registered `DXGI_FORMAT_NV12` textures, and non-blocking GPU authored-scene, compute conversion and plane-copy submission. |
| [nvenc/direct/pipeline.blood](nvenc/direct/pipeline.blood) | Shared multi-slot NVENC submission, measured fence wait accounting (`direct_measured_wait`), `DxFrameRenderer` readback instrumentation (`direct_nvenc_encode_renderer`), and the unit-benchmark-only pattern path (`direct_nvenc_stream_gpu_frames`, never used by film delivery). |
| [nvenc/direct/stream.blood](nvenc/direct/stream.blood) | True O(ring_depth)-RAM streaming authored-scene pipeline (`direct_nvenc_stream_authored_frames`, `DirectRetiredPacket`, `DirectStreamSummary`, `DirectNvencStreamReport`) built on `dx_encode_packet_stream`, plus `direct_nvenc_encode_authored_frames` requiring non-empty authored scenes. |

Run the offline CPU ABI, BT.709 parity, ring-overlap, shader reflection, authored-scene streaming, >2 GiB packet sink, and COM/NVENC vtable-mocked tests with zero GPU dispatch:

```text
blood --frozen test pkg/gpu/nvenc --engine native --skip-tag hardware
```

On a reserved Windows x64 NVIDIA RTX adapter, run the `@tag("hardware")` live proof in [nvenc/direct/hardware_tests.blood](nvenc/direct/hardware_tests.blood):

```text
blood --frozen --read-only-store test --release --engine native pkg/gpu/nvenc/direct/hardware_tests.blood --tag hardware
```

## Bake surface detail and project decals

Use [surface.tangents](surface/mikktspace.blood) with `.Angle` for Mikk corner
weighting. Keep the returned triangle order and split mirrored corners when
reindexing. Pass metre-scale footprints and the unnormalized normal mip length
to [imperfections](surface/imperfections.blood). Bake [curvature](surface/weathering.blood)
from closed counterclockwise rings. Positive mean curvature marks exposed edges.
Sort each [decal cluster](surface/decals.blood) by ascending priority before
projection. The decal forward axis points toward the projector.

[shaders](surface/shaders.blood) emits `surfaceKernel` for Metal 3.1 or HLSL
SM 6.6. Bind 272-byte [receivers](surface/shading.blood), 80-byte volumes and
32-bit sorted indices at slots 0 to 2. Slots 3 to 5 take linear mipmapped
arrays of albedo/roughness, F0/metalness and signed normal/opacity, indexed
by volume. Bind the clamp sampler, 48-byte output materials and 16-byte
dispatch counts at slots 6 to 8. Dispatch 64 lanes per group in X.
`Receiver.shade` returns the same channels with world-space normals for CPU
validation. These standalone programs require separate device integration.

## Run the unified film reference and compile its pass graph

Use the [unified configuration](film_path/unified/contract.blood) in
`floki_gpu.film_path`. Select `.NextUnified` and enable `openpbr_turquin`.
All other features are opt-in. The default `.E34Pinned` profile accepts
only an empty mask and stays on the existing benchmark entry points.
OpenPBR always includes its reciprocal GGX compensation. Select `.Agx`
or `.Aces` for Rec.709 display formation.

Supply a [scene](film_path/unified/scene_eval.blood) with one solved hit
per pixel, split Mikk corner indices, AP1 materials, sorted projector
inputs, HDRI and stable emitter indices. Positions are camera relative
in right-handed metres with +X right, +Y up, -Z forward and positive
depth equal to -Z. Raster rows increase down. A zero-area emitter uses
point intensity. For a finite emitter or diffuse secondary patch, the
cross product of the spans faces the receiver and RGB is radiance. Supply
opaque visibility triangles and a bounded extinction function in the grid
coordinate system. For STBN pass the full packed R8 volume from
`floki_math.BlueNoise.generate(...).pack(.Byte)` at 128 by 128 by 64.
The [test fixture](film_path/unified/unified_tests.blood) retains just the
addressed windows of seed 71 to keep the package boundary intact.

Call `Scene.prepare` once for unchanged inputs. Start with `History {}`
and pass the last successful frame's history to the next
[`PreparedScene.render`](film_path/unified/pipeline.blood). Advance the
epoch on cuts or incompatible scene, light, density or camera changes.
Motion is previous minus current in pixels. Supply each lobe's previous
apparent point and geometric distance for moving hits. Omit motion when
correspondence is unknown. The [local filter](film_path/unified/reconstruction.blood)
keeps demodulated temporal history separate from spatial feedback. The
returned film AOVs are pre-post, with unfiltered and filtered lobes
available separately. The frame hash covers identity, post-lens linear
AP1 binary32 pixels and display RGBA8. Host stage timings are excluded.

For [offline builds](film_path/unified/offline.blood) call
[`shader_plan`](film_path/unified/shaders.blood) with `.Hlsl` or `.Metal`.
Use [`Scene.surface_batch`, `optical_atlas` and `Emitter.upload`](film_path/unified/upload.blood)
to prepare the corner, material and emitter buffers. Each pass indexes
a kernel, records group counts and identifies earlier
producers by pass index. Bind external names beginning with `@` from the
host. Insert a buffer barrier between dispatches, including all 16 radix
digits. Reserve 64 bytes of bins per 128 rays. The [bridge records](film_path/unified/film_kernels.blood)
use scalar layout, a concatenated atlas of 2050 float4 rows per material,
and per-dispatch uniforms. Provide the initial GI paths from the first
bounce, the scene acceleration structure, zeroed history on resets and
identity indices when sorting is disabled. Use one [guide record](film_path/unified/lobe_kernels.blood)
per diffuse, reflection and transmission lobe in that order. Bind invalid
motion outside the raster. Keep temporal output separate from wavelet scratch.

Write each HLSL kernel's source to `<entry>.txt` in a fresh build directory.
Run DXC and Slang with the arguments from `Kernel.compilers()`, require both
exits to succeed, then pass the two blobs to `ShaderPlan.inspect` with that
dispatch index. Slang uses set zero and shifts the integrator's t and u
registers by 1 and 13. The [graph tests](film_path/unified/shaders_tests.blood)
check the Metal 3.1 structure and bindings. CPU results, compiler readback
and Metal source checks give no device execution or timing evidence. The
reference and GPU share one immutable spectral table per material. The
hit record carries just the spatial finish, optional F0 override and IOR.
Use 8 by 8 image tiles and 16 by 8 SER tiles. The exclusive radix prefix
uses a single group. The graph supports UHD and 8K within the per-axis
limits. Device capacity still determines which frames fit.

## Submit unified film frames and SVGF v2

Call [film_pipeline_plan](film_path/unified/profile.blood) with the frame, indexed scene
and configuration. The default profile returns the existing E3.4 plan.
For `.NextUnified`, match the raster and seed to the frame. The indexed
scene belongs to the pinned path. The unified host supplies solved hits,
lights and the opaque acceleration structure through the encoder.

Implement [FilmEncoder](film_path/unified/submission.blood) in the device
host and call `program.dispatch(epoch, sample)?` once per solved exposure.
Sample indices start at zero. Use `program.shaders()` for compilation and
bind every external view before its first read. The Windows
[film_pipeline_windows](film_path/unified/profile.blood) entry selects the
pinned DXIL path or submits all unified exposures. The host accumulates
the exposure outputs. DXR and Vulkan use the HLSL graph. Metal uses MSL.
The entry checks hardware consent and the measured working set before
encoding. There is no implicit CPU fallback.

- In `begin`, stage the sample and copy `FilmExposure.raster` into both
  `@raster` and `FilmUniforms.raster`. Advance the epoch on cuts. Reset
  previous surfaces, reservoirs, moments and guides when incompatible.
- In `launch`, bind the supplied kernel and resource views, then dispatch
  `groups` with `Kernel.threads`. Use the pass extent for its destination
  and the full image dimensions for the bokeh tile reduction. Set the
  radix shift, bloom level or wavelet stride from `parameter`. Honor the
  barrier between every pair of passes, including repeated radix passes.
- Bind `SurfaceBatch.paint_f0` to `@paintF0`. RGB holds the original paint
  reflectance and W the unedited IOR. A changed finish adjusts both the
  spectral envelope and the Snell guide. Bit 31 of a receiver tag marks
  transmission support for forward and reverse reservoir evaluation.
  `selectContact` writes the selected emitter displacement and jitter
  for each pixel. `shadeFilm` tests both sky proposals against `@scene`.
- In `finish`, wait for completion and sum the one-word-per-pixel
  `volumeFault` plane. Invalid Air3D estimates zero the pixel's
  transmittance. A nonzero sum or a missing fence discards the exposure.
  Only `publish` may expose `beauty`, `rgba8` or persist `diTemporal`,
  `giTemporal`, `surfaces`, `guides` and `moments` for the next frame.

For STBN, advance the exposure for every sample. The toroidal dimension
offset chooses a rank and the Owen-Sobol point selects a position inside
that rank interval. Keep the seed shared across the image. A fixed frame
and rank cover only the corresponding interval.

The [D3D12 denoise executor](denoise/device.blood) also accepts the
[three-lobe SVGF v2 layout](../denoise/gpu/svgf_plan.blood). Bind emission
as a read-only buffer at t6 during resolve. Only u4 and u5 are writable.
Supply the device working-set allowance in `DenoiseDevicePlan.budget_bytes`
(default 16 GiB). It covers local buffers, upload staging and readback.
Each upload has its own resource so combined staging can exceed 4 GiB.
Each individual buffer and the combined terminal readback remain bounded
by the D3D12 backend's 4 GiB resource limit. Use `plan.validate()?` for
a device-free preflight.

## Present interactive worlds on macOS Metal 3 and cross-OS audio clocks

`DesktopAudio.clock()`, `DesktopAudio.pending()`, and `DesktopAudio.silence_stream()` in [desktop/sound/audio.blood](desktop/sound/audio.blood) provide cross-OS playback clock and mute parity alongside `clock_windows()`, `pending_windows()`, and `silence_windows_stream()`. On macOS, [desktop/sound/apple_audio.blood](desktop/sound/apple_audio.blood) tracks monotonic `submitted_frames`, `committed_frames`, and `completed_frames` across FIFO AudioQueue completion callbacks, zeroes staged PCM output when silenced prior to playback, and exposes CPU tests in [desktop/sound/clock_tests.blood](desktop/sound/clock_tests.blood) plus live macOS AudioQueue checks in [desktop/sound/apple_audio_device_tests.blood](desktop/sound/apple_audio_device_tests.blood).

The Apple Silicon Metal 3 interactive TBDR presenter lives under `pkg/gpu/apple/present/`:

- [apple/present/tbdr.blood](apple/present/tbdr.blood): `MetalTbdrBudget` compares a classic 28 B/px G-Buffer against Apple Silicon memoryless `VisBuf` R32U (`0 B` DRAM) + `Depth32F` (`0 B` DRAM) + `RG11B10Float` HDR (`4 B/px`) + `BGRA8` present (`4 B/px`), achieving `71.42%` DRAM savings (`>= 55%` target) at 1440p (`2560x1440`) and Retina (`3024x1964`). `MetalFrameRing` enforces a 3-frame `StorageModeShared` UMA ring (`64 KiB` per frame), semaphore pacing, per-frame autorelease pool framing, and late `nextDrawable()` acquisition. `MetalUploadLedger` tracks `catalog_rev` and enforces `0 B` static mesh/texture upload on steady frames (`N > 0`).
- [apple/present/window.blood](apple/present/window.blood) and [apple/present/appkit.blood](apple/present/appkit.blood): `MacWindowController` wires `PlatformHostState` (`HostPlatform.MacOsMetal`) and `macos_keycode_to_canonical_vk` through pure `MacSurfaceDriver` and live 100% Pure Blood `@objc` `MacAppKitDriver` (`NSApplication`, `NSWindow` with `setReleasedWhenClosed: false`, retained `CAMetalLayer` attached via `setLayer:` strictly before `setWantsLayer: true`, `NSEvent` non-blocking pump, `CGAssociateMouseAndMouseCursorPosition`, `CGDisplayHideCursor`/`CGDisplayShowCursor`, `backingScaleFactor` and `drawableSize` Retina sync, and `nextDrawable` / `presentDrawable:`), enforcing the 6-step unbundled CLI activation sequence, bounded `1024`-event pumping, repeat filtering, `NSBeep()` suppression for non-Command keys, zero-allocation `FlagsChanged` modifier diffing, and exact ARM64 ABI layouts for `CgPoint`, `CgSize`, `CgRect`, `MtlClearColor`, `MtlViewport`, `MtlScissorRect`, and `MtlOrigin`. `MacAppKitDriver.open_hidden` exercises the full `NSWindow` + `CAMetalLayer` lifecycle offscreen for automated hardware proofs without stealing desktop focus.
- [apple/present/scene.blood](apple/present/scene.blood), [apple/present/resources.blood](apple/present/resources.blood), [apple/present/passes.blood](apple/present/passes.blood), and [apple/present/presenter.blood](apple/present/presenter.blood): `AppleWorldPresenter` consumes Floki's single canonical [world/metal.blood](world/metal.blood), [world/resolve_metal.blood](world/resolve_metal.blood), and [world/post_metal.blood](world/post_metal.blood) Metal 3.1 shader suite directly with zero duplicated shader bodies and zero native `.m`/`.mm`/`.c` files. It uploads resident canonical `GpuVertex`, index, `VisMeshletDesc`, `GpuMaterialCore`, and native 2D resident `MTLTexture` albedo/normal/ORM textures once per `catalog_rev`, then executes the 5-pass hardware graphics + TBDR pipeline per frame: (0) hardware raster Reverse-Z `Depth32Float` Shadow Atlas (`vs_shadow_atlas`, 2 viewport/scissor tiles in one render pass), (1) single fused Apple Silicon TBDR on-chip tile render pass allocating `visbuf_memless` (`R32Uint`, `MTLStorageModeMemoryless`, `0 B` DRAM) and `depth_memless` (`Depth32Float`, `MTLStorageModeMemoryless`, `0 B` DRAM) with `loadAction = Clear` and `storeAction = DontCare`, running `vs_visbuf` + `fs_visbuf` and `vs_fullscreen` + `fs_tbdr_visbuf_resolve` (reading `[[color(0)]]` directly from Apple tile SRAM, `CalcFullBary` + `gradient2d`, 16-tap hardware `depth2d.sample_compare` Reverse-Z PCF shadows, Split-Sum SH9/IBL, MikkTSpace TBN, volumetric flashlight cone, height fog, and all 5 `LookBin`s) in ONE `MTLRenderCommandEncoder`, (2..3) canonical 13-tap Karis Bloom downsample and 9-tap tent upsample (`cs_bloom_down`, `cs_bloom_up`), and (4) AgX / ACES2 / Neutral + 8x8 Bayer VHS post-present (`vs_fullscreen` + `fs_post_present`) + optional straight-alpha HUD (`vs_hud` + `fs_hud`) targeting either offscreen `BGRA8Unorm` readback (`render_frame` / `render_frame_with_hud`) or live `CAMetalLayer` drawables (`render_to_drawable` / `present_to_layer` with late `nextDrawable` acquisition and `presentDrawable:`), measured with hardware `MTLCounterSampleBuffer` GPU timestamps and Apple M3 Pro 150 GB/s UMA roofline telemetry.

Run `blood --frozen test pkg/gpu/apple/present/present_tests.blood` for cross-platform CPU checks (including `@budget(max_heap_allocs: 0)` on frame-ring and modifier-diff helpers). On Apple Silicon macOS with explicit hardware access, run `MTL_DEBUG_LAYER=1 BLOOD_NO_VERDICT_CACHE=1 blood --frozen test pkg/gpu/apple/present/device_tests.blood --engine native --show-output` to verify live Metal 3.1 execution with `0 B` memoryless DRAM allocation at `320x180` and `1920x1080`, `0 B` static upload on frames 1 and 2, distinct `RetroVhs` / `OpenPbr` / `SootCel` renders, straight-alpha HUD compositing, measurable flashlight shadow darkening, and live offscreen `MacAppKitDriver.open_hidden` + `CAMetalLayer` `present_to_layer` execution.

## Direct Metal 3 to VideoToolbox NV12 IOSurface encode

[`apple/encode/nv12_surface.blood`](apple/encode/nv12_surface.blood) exposes `AppleNv12Target` and `encode_nv12_surface_pair` (macOS-guarded via `std.os.target() is .MacOs`), acquiring pooled 4:2:0 BT.709 NV12 (`420v`) IOSurface planes (`R8Unorm` luma and `Rg8Unorm` chroma with `MTLTextureUsageShaderWrite`) via `CVMetalTextureCache` so Metal 3 compute passes write directly into the VideoToolbox surface shared across dual H.264 and HEVC compression sessions with zero CPU pixel copy and zero BGRA conversion. Run `blood --frozen test pkg/gpu/apple/encode/nv12_surface_tests.blood --engine native --skip-tag hardware` for CPU request checks, or with `--tag hardware` and `MTL_DEBUG_LAYER=1` on authorized Apple Silicon hardware.

## Present interactive worlds on Windows Direct3D 12

The Windows Direct3D 12 interactive presenter under `pkg/gpu/dx/present/` drives the single canonical `pkg/gpu/world/` HLSL shader suite ([world/hlsl.blood](world/hlsl.blood), [world/resolve_hlsl.blood](world/resolve_hlsl.blood), and [world/post_hlsl.blood](world/post_hlsl.blood)) with zero duplicate shaders:

- [dx/present/abi.blood](dx/present/abi.blood) and [dx/present/com.blood](dx/present/com.blood): Verified Win64 `@repr(C)` descriptors (`DxSwapChainDesc1`, `DxGraphicsPsoDesc`, `DxHeapDesc`, `DxResourceDesc`, `DxSrvDesc` and `DxUavDesc` union layouts matching `D3D12_TEX2D_SRV` and `D3D12_BUFFER_SRV`, `DxSamplerDesc`, `DxTexCopyLoc`, `DxResourceAllocInfo`) and COM vtable slot constants against Windows SDK 10.0.22621.0 headers.
- [dx/present/compiler.blood](dx/present/compiler.blood) and [dx/present/pipeline.blood](dx/present/pipeline.blood): Compiles and caches all 12 canonical `GpuWorld` HLSL entry points (`vsShadowAtlas`, `vsVisBuf`, `psVisBuf`, `psVisBufAlphaMask`, `csVisBufResolve`, `csXeGtao`, `csBloomDown`, `csBloomUp`, `vsFullscreen`, `psPostPresent`, `vsHud`, `psHud`) via Windows SDK `dxcompiler.dll` SM 6.6 DXIL (`ResourceDescriptorHeap`) with zero-SDK `d3dcompiler_47.dll` SM 5.1 DXBC (`register(t0, space1)` with `D3DCOMPILE_ENABLE_UNBOUNDED_DESCRIPTOR_TABLES`) fallback under `-O3 -WX`, building the matching D3D12 Root Signature and all graphics and compute PSOs.
- [dx/present/heaps.blood](dx/present/heaps.blood): Queries live hardware tiled 2D texture allocation sizes and alignments via `ID3D12Device::GetResourceAllocationInfo` during `DxPlacedHeaps.create`, packs transient passes with `>= 40%` placed-heap VRAM aliasing savings and optimized `DxClearValue` fast clears, and provides a 3-frame persistently mapped `DxUploadRing` (`<= 64 KiB` per slot) with exact StructuredBuffer stride alignment (`144 B`, `96 B`, `80 B`, `64 B`, `32 B`) and `0 B` static catalog re-upload on frames `N > 0`.
- [dx/present/swapchain.blood](dx/present/swapchain.blood), [dx/present/scene.blood](dx/present/scene.blood), [dx/present/passes.blood](dx/present/passes.blood), and [dx/present/presenter.blood](dx/present/presenter.blood): `DxFlipSwapchain` enforces a non-blocking 3-frame fence and command-allocator ring with tearing legality, resize backbuffer release, and device-lost recovery; `DxWorldPresenter` uploads static meshes, real 2D bindless textures, and 5-`LookBin` materials once per `catalog_rev` and records the unified Shadow Atlas, canonical `25+7` `VisPixel` raster, XeGTAO, The Forge `CalcFullBary` + `SampleGrad` compute resolve, Karis Bloom, AgX/RetroVhs post-present, and HUD passes.

Run `blood --frozen test pkg/gpu/dx/present/present_tests.blood pkg/gpu/world/world_tests.blood --engine native` for offline CPU ABI, aliasing, upload-ring, swapchain pacing, and 12-entry SM 5.1 / SM 6.6 shader compilation checks without opening a GPU. On a reserved Windows x64 RTX adapter, set `FLOKI_DX12_PRESENT_HARDWARE=1` and run `blood --frozen --read-only-store test pkg/gpu/dx/present/hardware_tests.blood --engine native --show-output` (optionally with `FLOKI_DX12_DEBUG_LAYER=1` for D3D12 debug layer validation).

## Cross-OS desktop input, window controls, and live POSIX dlopen Vulkan/Linux hosts

- **Complete input and window control (`desktop/input.blood`, `desktop/window_control.blood`, `desktop/window.blood`, `desktop/session.blood`, `desktop/platform_host.blood`):** `DesktopEvent` covers `Key`, `Look`, `RawLook`, `MousePos`, `MouseWheel`, `MouseButton` (`Left`, `Right`, `Middle`, `XButton1`, `XButton2`), and UTF-32 `TextChar` (decoding Win32 `WM_CHAR` UTF-16 surrogates, macOS `NSResponder`, and Linux `libxkbcommon`). `DesktopPad` adds `connected`, `device_kind` (`Xbox`, `PlayStation`, `SteamDeck`, `Generic`), and 16-bit `left_trigger`/`right_trigger`, paired with zero-allocation radial deadzone and response-curve helpers, `GamepadHotplugTracker`, and `PadRumble` routed to Win32 `XInputSetState`, macOS `GCController` CoreHaptics, and Linux `evdev` `EVIOCSFF`. `DesktopWindowControl` and `Desktop` expose `CursorMode` (`Visible`, `Hidden`, `LockedConfined`), `CursorShape` (`Arrow`, `Hand`, `IBeam`, `Crosshair`), `FullscreenMode` (`Windowed`, `Borderless`, `Exclusive`) with `Alt+Enter` toggling, `dpi_scale`, `set_title`, `set_icon` (RGBA8 to Win32 DIB), and `request_quit()`.
- **Live POSIX `dlopen`/`dlsym`/`dlclose` and Vulkan 1.4 swapchain execution (`desktop/dynamic_loader.blood`, `vk/present/wsi.blood`, `vk/present/dynamic.blood`, `vk/present/presenter.blood`):** `pkg/gpu/package.blood` admits POSIX `dlopen`, `dlsym`, `dlclose`, and `dlerror` (linking `dl` on Linux). `PosixDl.Live` and `PosixDynamicLibrary` bind macOS dyld and Linux libdl directly while failing closed with `.Unsupported` on Windows. `VkLoaderSeam` opens `libvulkan.so.1` via live POSIX `dlopen` (`status: .Ready` -> `.Loaded`), and `VkWorldPresenter.execute_frame_live` dispatches the complete Vulkan 1.4 frame (`vkAcquireNextImageKHR` -> `vkBeginCommandBuffer` -> Sync2 barriers -> `vkCmdBeginRendering`/`vkCmdBindPipeline`/`vkCmdDraw`/`vkCmdEndRendering` + compute `vkCmdDispatch` -> `vkEndCommandBuffer` -> `vkQueueSubmit2` -> `vkQueuePresentKHR`) with C-pinned struct pointers.
- **Linux live FFI loaders (`desktop/linux/display_live.blood`, `desktop/linux/audio_live.blood`, `desktop/linux/evdev_live.blood`, `desktop/sound/linux_audio.blood`, `desktop/sound/audio.blood`):** Live `dlopen` tables resolve `libwayland-client.so.0`, `libxcb.so.1`, `libxkbcommon.so.0`, `libpipewire-0.3.so.0`, and `libasound.so.2`, while `EvdevLiveDevice` reads `/dev/input/event*` via `std.os.Libc` with `EVIOCGID` vendor detection and `EVIOCSFF`/`EV_FF` dual-motor rumble. `DesktopAudio` dispatches across Windows WASAPI, macOS AudioQueue, and Linux `LinuxAudioRing`.

## First-class GPU instanced VFX pass and 2D GPU presenter

Two domain subfolders under `pkg/gpu/world/` extend `GpuWorld` with zero-allocation steady-state VFX and 2D pipelines sharing the same cross-platform shader and ABI contracts:

- **GPU instanced VFX (`pkg/gpu/world/vfx/`):** [world/vfx/types.blood](world/vfx/types.blood), [world/vfx/batch.blood](world/vfx/batch.blood), and [world/vfx/shaders.blood](world/vfx/shaders.blood) define `@repr(C)` `<= 64 B` records (`VfxParticleInstance` `64 B`, `VfxRibbonVertex` `48 B`, `VfxDecalInstance` `64 B`, `VfxPassUniforms` `64 B`), the zero-allocation `GpuVfxBatch` packer (camera-aligned, velocity-stretched, and axial billboards with flipbook frame blending and soft depth fade; camera-facing ribbon/trail tessellator; priority-sorted oriented box deferred/clustered decals), and complete HLSL SM 6.6, Metal 3.1 MSL, and WGSL shader suites (`68.60 us` median for 10,000 particles + 1,000 ribbon verts + 256 decals on Ryzen 7 5800X `-O3`, `@budget(max_heap_allocs: 0)`, [world/vfx/vfx_tests.blood](world/vfx/vfx_tests.blood), [world/vfx/bench.blood](world/vfx/bench.blood)).
- **First-class 2D GPU presenter (`pkg/gpu/world/sprite2d/`):** [world/sprite2d/types.blood](world/sprite2d/types.blood), [world/sprite2d/batch.blood](world/sprite2d/batch.blood), [world/sprite2d/shaders.blood](world/sprite2d/shaders.blood), and [world/sprite2d/portable_shaders.blood](world/sprite2d/portable_shaders.blood) define `@repr(C)` `<= 64 B` records (`Sprite2dInstance` `64 B`, `Tile2dInstance` `32 B`, `Light2dGpu` `48 B`, `OccluderSegment2d` `24 B`, `Radiance2dCascadeParams` `48 B`, `PixelPerfectViewport` `48 B`), zero-allocation Y-sorted / Z-layered instanced sprite batching (`Sprite2dBatch`: `594.18 us` median, `59.42 ns/sprite` for 10,000 sprites on Ryzen 7 5800X `-O3`, `@budget(max_heap_allocs: 0)`), frustum-culled chunked tilemap batching (`Tilemap2dBatch`), up to 128 dynamic 2D normal-mapped point/spot lights with shadow occluders and 2D Radiance Cascades GI (`Light2dBatch`), pixel-perfect integer upscaling (`PixelPerfectViewport`), and HLSL SM 6.6, Metal 3.1 MSL, WGSL, and GLES3 shader suites ([world/sprite2d/sprite2d_tests.blood](world/sprite2d/sprite2d_tests.blood), [world/sprite2d/bench.blood](world/sprite2d/bench.blood)).

Run `blood --frozen --read-only-store test pkg/gpu/world/vfx pkg/gpu/world/sprite2d --release --engine native` on CPU to verify all ABI sizes, zero-allocation hot packing, frustum culling, lighting/shadow occlusion, and shader suites.
