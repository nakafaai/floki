# Film host runtime

`floki_film_host` is the Pure Blood generic runtime for Blood-authored films. The [film direction package](../film_show/README.md) owns `FilmShow`, `FilmParams`, exact rational shutter clocks, and `FilmPlan` validation and selection. The runtime owns the Windows DXR `Painter` and capture path, the Apple Silicon Metal 3 capture and VideoToolbox delivery path, offline layout reports, still and frame rendering, frame directory verification, hardware delivery encode and mux, delivery verification, and the film binary CLI. It is show-neutral: a show package supplies one `floki_film_show.FilmShow` layer and compiles with the host into one native binary.

## Modules

The [SDK builder](../cli/film/sdk.blood) supplies the host in a temporary workspace. The host grants `floki_verify` file and terminal access (`floki_verify` carries no FFI grants); `floki_render` forwards FFI authority to the GPU dependency. The filmmaker's workspace contains only `show`, with no native grants.

The show provides a [`floki_film.FilmScene`](../film/scene.blood) in each `FilmExposure`. The host passes it directly to the [GPU transfer planner](../gpu/film/host/camera.blood) for each strip.

| Module | Responsibility |
| --- | --- |
| [deliver/device.blood](deliver/device.blood) | The platform `FilmDevice` service and `FilmDeviceLive` bundle, `WindowsCamera`, `NvencDevice`, and `NvencStreamDevice` live adapters. |
| [pipeline/dispatch.blood](pipeline/dispatch.blood) | Profile selection and the `FilmEncoder` adapter for solved exposures. |
| `host.blood` | Backend tokens (`dxr`, `metal`, `nvenc`, `videotoolbox`), `FilmHostBackend`, `MetalHostOptions`, `FilmExposureRecord`, device services (`DxrCamera`, `FilmVideoDevice`, `FilmDirectDevice`), default budget and timeout. |
| [layout.blood](layout.blood) | CPU-only `--params` and `--dump-layout` reports with scene cards, frame plans, cache keys and `floki_gpu.film_transfer` lower bounds. |
| [continuity.blood](continuity.blood) and [programme.blood](programme.blood) | Frame, overlay and mixed audio checks for [`lint_report`](verify.blood). |
| `painter.blood` | `Painter` concrete `impl floki_gpu.FilmSequence`: precomputed per-phase scenes, strip validation, weighted sensor accumulation, optional CPU `floki_render.resolve_film` and GPU `FilmDevelopment` print. |
| `capture.blood` | Offline optics admission, Windows DXR `expose_shutter_windows` capture, development receipt, PNG write with immediate decode readback. |
| `metal_host.blood` | Apple Silicon Metal 3 `Take` frame capture (`capture_frame_metal`), HD still capture (`metal_still_capture`), multi-frame sequence render (`metal_render_sequence`) with pipeline reuse, canonical ACEScg EXR output and macOS AudioToolbox probe (`probe_apple_audio_toolbox`). |
| [metal/scene.blood](metal/scene.blood) | Pure Blood bridges from `FilmLens`/`FilmScene` to `Vis3dCamera`/`Vis3dScene` and `RenderFrame`, canonical ACEScg EXR write/decode verification, and VideoToolbox request/report adapters. |
| [deliver/metal.blood](deliver/metal.blood) | Direct Apple Silicon Metal -> shared IOSurface (`.MetalPair`) -> VideoToolbox H.264/HEVC delivery (`deliver_direct_metal`), zero-copy ink + F5 compute -> pooled `420v` NV12 IOSurface delivery (`deliver_ink_nv12_metal`), directory-backed `.Nv12Upload` delivery, and the `AppleVideoDevice` encoder layer. |
| [deliver/metal_nv12.blood](deliver/metal_nv12.blood) | Supporting types (`MetalInkPrebake`, `MetalInkFrameInput`, `MetalInkNv12Report`), zero-copy `ExternalTexture` NV12 target validation/binding, deterministic pre-encode frame digests, track spooling, and Apple M3 Pro roofline accounting for `deliver_ink_nv12_metal`. |
| `still.blood` | `--still`, `--stills`, `--preview`, `--crop` and `--pick` operations and report types. |
| `render.blood` | `--render` contiguous frame output, frame digest ledger, master 24-bit WAV and validated on-disk cache with resume. |
| [master.blood](master.blood) | Shared audio traversal, 24-bit WAV assembly, `compare_master`, file identity checks and staged publication. |
| [linear.blood](linear.blood) | Raw FilmPath candidate export and staged directory publication. |
| [reference.blood](reference.blood) | CPU references for the coated glass workload and emissive calibration charts. |
| [hair/reference.blood](hair/reference.blood) | Pin verification and CPU reference export for macro hair. |
| `verify.blood` | Offline `--verify --frames DIR`: ledger, receipt, PNG decode, clock, seed, development schedule and `FilmShow.proof` checks, shared with delivery source validation. |
| [deliver/source.blood](deliver/source.blood) | Delivery source validation: frame directory verification, per-frame show audio digests, master WAV byte comparison, delivery manifest and receipt assembly. |
| [deliver/frames.blood](deliver/frames.blood) | Delivery policy, report and record types, `FilmDirectTelemetry`, exclusive staging and publication across Windows NVENC (`deliver_frames`) and Apple Silicon VideoToolbox (`deliver_frames_metal`). |
| [deliver/direct.blood](deliver/direct.blood) | Zero-readback direct Windows D3D12-to-NVENC film delivery (`deliver_direct`, `deliver_direct_streaming`, `FilmDirectStreamDevice`, `deliver_with_mode`, `FilmDeliveryMode`, `direct_delivery_binding_issues`, `verify_deliver_direct_offline`) evaluating real authored `FilmShow.exposure` frames at `first_frame + i`, streaming compressed Annex B access units directly into QuickTime MOV spools with O(ring_depth) RAM, separating pre-encode `source_pixel_sha256` from per-codec `DirectStreamDigest` pins, and enforcing `FilmShow.proof` before publication. |
| [deliver/encode.blood](deliver/encode.blood) | Windows NVENC and Apple Silicon VideoToolbox (`encode_gop_metal_dir`) sessions, packet rebasing and incremental MOV production. |
| [deliver/stage.blood](deliver/stage.blood) | Private media replay, closed-file comparison and staged movie inspection. |
| [`deliver/movie.blood`](deliver/movie.blood) | Bounded MOV readback, file identity, replay comparison, SHA-256 pins and per-frame PCM checks. |
| [deliver/verify.blood](deliver/verify.blood) | Offline `--verify --deliver DIR`: directory digests, manifest/ledger/receipt contract, delivery record, MOV container, stream metadata, video/audio and clock alignment checks. |
| [resident/bvh.blood](resident/bvh.blood) | Retained binary BVH over `FilmScene.triangles` with real node/leaf counts, bottom-up refit, closest-hit traversal, and shadow occlusion queries. |
| [resident/renderer.blood](resident/renderer.blood) | Real retained preview renderer tracing live `FilmScene` through `ResidentBvh` with thin-lens DOF, key/fill/rim lights, Kelvin key temperature, EV/ISO/shutter exposure, ASC-CDL grade, `FilmStock`, and `floki_color.View` transforms, hashing actual rendered RGBA8 bytes. |
| [resident/watch.blood](resident/watch.blood) | Bounded no-follow watched-file reader and JSON / `KEY=VALUE` override parser that fails closed on unreadable, non-regular, or oversized files and preserves prior stamps on reload failure. |
| [resident/params.blood](resident/params.blood) | `OverrideMask` bitfields, `ScalarParam`, `ResidentParamError` fix hints, and strict `--set K=V` validation. |
| [resident/source.blood](resident/source.blood) | Warm `TakeSource`, typed `TakeFilm<Pose>`, `WarmTakeState`, fine-grained `DirtyMask`, non-doubling lighting projection, and zero-allocation hot-path parameter patch and clock scrub helpers. |
| [resident/session.blood](resident/session.blood) | `ResidentSession` monotonic revisions, atomic `--set K=V` transactions with rollback and `fix` hints, atomic scrub and base-scene-reloading snapshot/restore, retained preview pixel buffers, and staged `--watch` reload. |
| [resident/protocol.blood](resident/protocol.blood) | `--serve` and `--watch` CLI entrypoints (`parse_serve_args`, `is_serve_invocation`, `run_serve`), NDJSON and standards-conforming JSON-RPC 2.0 envelopes (silent notifications, preserved error IDs), and nonzero exit codes on transport I/O failures. |
| [deliver/cli.blood](deliver/cli.blood) | Film binary argv parser, `--serve` / `--watch` resident dispatch, JSON reports and exit codes 0 success, 1 findings or failure, 2 usage. |

## Lint before rendering

Run `floki film --lint DIR` or invoke the built film directly with `--lint [--preset P] [--set K=V ...]`. The command exits 0 on success, 1 for findings or evaluation failure and 2 for usage errors. It requires no optics, hardware opt-in, rendered pictures or audio files.

1. The host resolves the show, manifest, reels, scene cards and overrides once. A failed plan returns its indexed issues immediately.
2. The host requests every shutter phase of every frame, validates the physical scene and tracks the lens and [authored subjects](../film_show/README.md#describe-motion-and-overlays) through a [four-frame continuity check](../verify/README.md#check-continuity-before-rendering). Each phase has a separate history. A new shot resets motion. With no authored scene luminance, the camera flash check blends linear sky and foreground triangle luminance with the shutter fraction so flashing foregrounds under a steady sky still trigger `ShutterStrobe`. Moving scene triangles with zero declared `FilmEntity` samples fail with `UntrackedMotion`; exposures setting `expect_entities` or `expect_overlays` fail with `UntrackedSubjects` or `UntrackedOverlays` when omitted. Only supplied overlays receive the WCAG check.
3. The host streams the exact 48 kHz mono or stereo spans from `FilmShow.audio` through the BS.1770-4 meter. Integrated loudness must be between -24 and -12 LUFS inclusive, true peak at most -1 dBTP and clipped sample count zero. Silence and programmes shorter than one 400 ms block cannot pass loudness admission. The mixed bus is checked for abrupt drops and periods longer than 250 ms below -50 dBFS. Separate score and voice stems require their own audit.

The schema 2 `film_lint` JSON retains the plan identity and counts. Check `ok`, total `errors`, `exposures`, `entity_samples`, `overlay_samples`, `tracked_entities`, `tracked_overlays`, `coverage_complete` and the complete `audio` meter result. The first 1,024 issues include severity, source, code, zero-based frame, metric, threshold and a suggested `fix`. Phase and entity ID identify local picture findings. Programme-wide findings use frame zero. Missing loudness reports the number of admitted blocks. Audio break times map to the exact owning picture even at fractional rates.

Run `blood --frozen --read-only-store test pkg/verify/kinematic pkg/film_host/deliver/lint_gate_tests.blood pkg/film_host/deliver/cli_tests.blood --engine native` after the workspace check. The [offline fixtures](deliver/lint_gate_tests.blood) exercise both exit paths without device access.

## Export a raw linear candidate

Use [export_linear_candidate](linear.blood) in the capture host when an authorized [FilmPath submission](../gpu/film_path/dxr_frame.blood) returns a raw `FilmPathReport`. Keep the offline plan for the exact request and scene. Save the original receipt pin immediately and pass it to the reviewer through a trusted channel.

```blood
let plan = floki_gpu.film_path_plan(request, scene)?
let report = floki_gpu.film_path_windows(request, scene, reflection, module)?
let receipt_pin = report.receipt.digest()
floki_film_host.export_linear_candidate(directory, plan, report, receipt_pin)?
```

The first call is offline. The second needs an authorized Windows DXR device, admitted shader artifacts and the host's device services. Export itself needs only `std.sys.Fs`. It borrows the raw result before any denoise hook. The PNG and MOV paths use a different capture contract.

Choose a new directory in a trusted parent and reserve its sibling `DIRECTORY.staging` for the export. The host checks [plan, stratum and AOV consistency](../gpu/film_path/receipt.blood), streams at most 4096 pixels per write and preserves the exact canonical receipt without a newline. It [reads back](publication.blood) the closed files in blocks of at most 64 KiB, checks file identities and hashes, then renames the staged directory into place. A failed check or I/O operation aborts publication. Existing output and staging directories are refused. After an interrupted process, inspect any remaining staging directory before retrying.

The output contains only `beauty.f32`, `moments.f32` and `receipt.json`. Supply the independently approved `reference.f32` and `reference.json` alongside them for [linear-compare](../cli/README.md#compare-a-linear-film-frame). The receipt pin binds the export to the supplied report. Establish capture provenance and benchmark scene approval separately.

Run the [CPU publication tests](linear_tests.blood) with `blood --frozen --read-only-store test --engine native pkg/film_host/linear_tests.blood` after the workspace check. They decode tagged readbacks, combine two strata, inspect every output component and exercise failures in memory.

## Publish a coated glass CPU reference

The [glass exporter](reference.blood) runs the [coated prism](../render/transport/glass.blood) offline. It needs only `std.sys.Fs`. DXR selects the candidate plan and opens no device. A full reference traces 4096 samples for each of 2,073,600 pixels. For development, run the [small CPU controls](reference_tests.blood) below or inspect individual pixels with `glass.mean`.

1. The reviewer constructs `floki_render.transport.CoatedGlass.new(.Dxr)?`, inspects the scene, request, plan and canonical JSON of `glass.inputs()`, and retains the source revision and `glass.inputs().digest()` separately. That digest covers the [benchmark](../film/benchmark.blood), candidate scene and path, optical constants, wavelengths, camera, sample sequence and radiance conventions.
2. Supply that independent digest to the host. Choose a new directory in a trusted parent and reserve its sibling `DIRECTORY.staging`. The host rebuilds the prism and checks the pin before creating either directory.

```blood
let pins = floki_film_host.export_glass_reference(directory, reviewed_inputs_sha256)?
```

The host uses frame 12, tick 96, seed 1101 and the full 1920 × 1080 raster. Each top-left row-major pixel uses absolute sample indices 0 through 4095 across the four static shutter strata. The [transport](../render/transport/glass.blood) accumulates scene-linear AP1 in binary64. The host writes little-endian RGB binary32 in blocks of at most 4096 pixels. It verifies all 24,883,200 bytes of the closed `reference.f32` before writing `reference.json`, then verifies the manifest and both file identities before renaming the directory. On failure it removes its own staging directory if the identity still matches. Inspect any staging directory left by a process interruption before retrying.

Retain the returned `LinearChartExport` with the reviewed inputs. Its `inputs_sha256` binds the review to `reference_sha256`, the digest of the exact [schema 2 manifest](../film/linear.blood). The manifest identifies `Workload { scene: .CoatedGlass }` and keeps the original 64-sample candidate path digest. It contains no chart pin. Have the reviewer approve the finished manifest before using [linear-compare coated-glass](../cli/README.md#compare-a-linear-film-frame) with the independent raw receipt pin. A pixel slice, sample prefix or calibration export cannot serve as this reference.

## Publish a skin and wax comparison

Pass the reviewed `SkinWaxInputs.digest()` to [export_skin_wax_reference](reference.blood) for the full CPU image. On an authorized device host, [capture_skin_wax](skin_wax_capture.blood) records the first frame and checks a second capture for exact replay. Follow the [comparison guide](../../docs/skin-wax.md) to verify the image, timing and memory records together.

## Publish a macro hair CPU reference

Review the [ribbons, lighting and fiber parameters](../render/README.md#inspect-macro-hair-on-the-cpu) from `floki_render.transport.MacroHair.new(.Dxr)?`. Keep the source revision and `hair.inputs().digest()` separately. Choose a fresh directory and reserve its sibling `DIRECTORY.staging`.

```blood
let pins = floki_film_host.export_hair_reference(directory, reviewed_inputs_sha256)?
```

The [exporter](hair/reference.blood) rebuilds the scene and checks the independent input digest before creating staging. It writes all 1920 × 1080 pixels at frame 12, tick 96, seed 1103 using 4096 CPU samples per pixel and the same verified block publication as glass. The schema 2 manifest carries `Workload { scene: .MacroHair }` and the 64-sample candidate plan digest. Keep both returned pins. Supply the approved manifest digest and the raw capture receipt digest to [linear-compare](../cli/README.md#compare-a-linear-film-frame). The [publication tests](hair/reference_tests.blood) exercise pin rejection and one full-budget pixel without opening a device.

## Publish a simulation volume CPU reference

Review the [simulation workload](../render/transport/sim_volume.blood) and retain the source revision, canonical `SimVolumeInputs` JSON and its independently approved digest. The [volume exporter](volume/reference.blood) reconstructs the tick-96 plume and verifies that pin before creating a staging directory.

```blood
let pins = floki_film_host.export_volume_reference(directory, reviewed_inputs_sha256)?
```

Use a fresh directory. The host writes 4096 samples for each pixel at 1920 × 1080 with seed 1104, then checks the 24,883,200-byte RGB plane and schema 2 manifest before publication. Keep the returned input and manifest pins together. Compare the approved manifest with the original 64-sample receipt using [linear-compare](../cli/README.md#compare-a-linear-film-frame). The [CPU controls](volume/reference_tests.blood) exercise rejection, interrupted staging and a reference pixel without opening a device.

## Publish a CPU calibration reference

Use the [reference writer](reference.blood) for a static, axis-aligned coplanar emissive chart with a black environment, perpendicular normals, no directional lights and at most 4096 nonoverlapping triangles. Adjacent faces may share edges. This is the common case where the [CPU camera transport](../render/transport/chart.blood) and the [FilmPath shader](../gpu/film_path/shader.blood) agree on the source of light. CPU transport scatters light between surfaces and supports point and disk emitters. FilmPath adds an ambient term and unshadowed directional lighting. The writer rejects inputs outside the chart contract before creating any files.

1. Choose a rendering slot for its canonical clock, raster, seed and sample budgets. Use the same offline request and scene for review, CPU generation and any subsequent candidate capture. The slot does not certify that a chart depicts coated glass, skin, hair or a simulated volume. Each ADR 0006 workload requires its own reference and approval.
2. The reviewer inspects the actual scene and request, calls `floki_film_host.linear_chart_inputs(kind, request, scene)?` and independently retains the canonical JSON and its `digest()`. This SHA-256 covers the complete benchmark plan, selected slot, scene digest, offline path digest including camera and shutter, CPU transport, sampling and radiance conventions. Record the reviewed source revision alongside it. Supply the trusted input pin separately from the render inputs.
3. Call `floki_film_host.export_linear_reference(directory, kind, request, scene, inputs_sha256)?` with that pin and a fresh directory in a trusted parent. Reserve `DIRECTORY.staging`. This public entry point uses frame 12, tick 96, 1920 × 1080 and 4096 CPU samples per pixel. The offline candidate plan keeps its 64 samples. A full export is expensive. Use the reduced tests below for development.
4. Retain the returned `LinearChartExport` with the review record. The [schema 2 manifest](../film/linear.blood) embeds the input pin and schedule slot in a `Calibration` subject. The reviewer must independently approve the manifest for calibration. Run `linear-compare calibration` with the trusted `--inputs-sha256`, `--reference-sha256` and `--receipt-sha256` pins in the [documented order](../cli/README.md#compare-a-linear-film-frame). A workload command rejects this manifest even when all file hashes match.

The writer traces each sample with `shade_camera`, using clear space, one fresh trial, six bounces, roulette from bounce three and no history. The static scene and thin lens use a continuous sample sequence across equal shutter strata. Unit-exposure linear AP1 means accumulate in binary64. The host writes up to 4096 RGB pixels per block as little-endian binary32, with no view transform, clamp or denoise. It syncs and closes both files, verifies their identities, lengths and digests, then promotes the directory containing only `reference.f32` and `reference.json`. Keep the original export separate when assembling the [comparison directory](../cli/README.md#compare-a-linear-film-frame).

Run the [reduced CPU and fault controls](reference_tests.blood) after the workspace check with `blood --frozen --read-only-store test --engine native --skip-tag hardware pkg/render/transport pkg/film_host/reference_tests.blood pkg/film_host/linear_tests.blood pkg/cli/linear`.

## Show boundary

The show exports `State` and a layer implementing `floki_film_show.FilmShow`. The [starter](../cli/film/scaffold.blood) defines the following methods.

```blood
pub layer Film(state: State): floki_film_show.FilmShow {
    fn spec(preset: str) -> floki_film.FilmSpec fails { floki_core.FlokiError } { .. }
    fn reels(spec: floki_film.FilmSpec) -> Vec<floki_film.ReelAssignment> fails { floki_core.FlokiError } { .. }
    fn scenes(spec: floki_film.FilmSpec) -> Vec<floki_film_show.FilmSceneCard> fails { floki_core.FlokiError } { .. }
    fn params(spec: floki_film.FilmSpec) -> floki_film_show.FilmParams fails { floki_core.FlokiError } { .. }
    fn exposure(at: floki_film_show.FilmInstant) -> floki_film_show.FilmExposure fails { floki_core.FlokiError } { .. }
    fn audio(spec: floki_film.FilmSpec, span: floki_core.IndexRange) -> floki_audio.Pcm fails { floki_core.FlokiError } { .. }
    fn proof(input: floki_film_show.FilmProofInput) -> Vec<floki_film_show.FilmProofIssue> fails { floki_core.FlokiError } { .. }
}
```

The [staged entry](../cli/film/sdk.blood) provides `std.Unsafe`, `floki_gpu.GpuHost`, `show.Film(show.State {})` and `FilmDeviceLive`. The generated show has `caps: []` and no FFI or raw memory authority. The host adapters require `std.Unsafe` for native Windows DXR and NVENC and Apple Silicon Metal, VideoToolbox and AudioToolbox operations. These services live at the application boundary. Blood checks fetched dependencies separately, so the builder stages the SDK in a local workspace and checks the direction package independently.

`FilmDevice.expose` captures the selected view, `print` produces a frame sequence and its master, and `encode` takes either a directory or authored selection. DXR uses `DxrCamera` for separate shutter and development passes. Metal combines the exposure and display transform on the final stratum. Only DXR admits DXIL optics. The independent `FilmVideoDevice` service accepts a synchronous picture callback for directory encoders.

## Submit a film pipeline profile

Call [floki_film_host.pipeline.submit](pipeline/dispatch.blood) with a `FilmPathRequest`, indexed scene, `UnifiedPipelineConfig` and epoch. Supply a `pipeline.Commands` layer for the device queue and solved resources. The host calls `floki_gpu.film_pipeline_plan` once. The default `.E34Pinned` result returns its validated indexed plan to the pinned executor without opening unified resources.

For `.NextUnified`, enable `openpbr_turquin`, match the raster and seed, and grant hardware access. The host measures the working set, opens the graph and resolves all resource slots once. Metal uses its binding index, DXR its register and Vulkan its shader-specific binding. The adapter calls `Program.dispatch(epoch, sample)` in sample order. In `stage`, install the solved hits, lighting, acceleration structure, uniforms and history for that exposure. In `dispatch`, bind the resolved views and encode the supplied group grid, thread shape, extent and parameter. Honor each barrier and return the completion fence and volume faults from `wait`. Only `publish` advances history. A failed exposure discards partial work and stops the sequence. `close` releases frame resources, including a partial open. Advance the epoch at cuts.

The [native tests](pipeline/dispatch_tests.blood) cover profile selection, consent, binding reuse, ordered dispatch and discard. The hardware test compiles the actual base Metal kernels and records the command sequence. The standalone film CLI uses the authored scene capture paths. The solved-resource API requires its own device callbacks.

`floki_film_show.FilmPlan.load(preset, overrides, host_backend_token())` resolves the preset spec, rate, total frames, reels and reel plan, scene cards, show parameters, ordered `--set` overrides and per-shot samples and strata consistency. The effective strata are the explicit `FilmParams.strata` value when set, otherwise the shot's `shutter_samples`. Each frame plan pins the shot, exact tick and sample ranges, strata, per-stratum sample count, exposure seed, print seed, parameter digest and schema 2 `floki_film.CacheKey` with `params_sha256`.

## Film binary CLI

The film binary owns all runtime commands. Exit codes are 0 success, 1 findings or failure, and 2 usage.

- `--lint [--preset P] [--set K=V ...]` runs the [offline timeline and programme checks](#lint-before-rendering).
- `--params [--preset P] [--set K=V ...]`: effective parameters and digests. Valid keys are `samples`, `strata` (`auto` or 1..16), `seed`, `stock`, `denoise`, `view`, `preview_width` and `preview_samples`. Invalid keys or values exit 2.
- `--dump-layout [--frames FIRST COUNT] [--preset P] [--set K=V ...]` returns the complete shot and scene catalog and one page of detailed frame plans. Schema 2 uses absolute frame indices. The default page starts at zero and contains up to 256 frames. For subsequent pages use `next_frame` as FIRST and request at most the smaller of 256 and the remaining frame count. A null cursor marks the final page. Transfer estimates still cover the first frame of every shot.
- `--still FRAME [--width W] [--out FILE] [--optics DIR] --enable-hardware INDEX`: persist one PNG at the delivery aspect plus a sibling receipt JSON and print a still report. The sample budget comes from `--set samples`.
- `--stills FIRST COUNT --out DIR [--width W] [--optics DIR] --enable-hardware INDEX`: persist `frame-NNNNNN.png`, `frame-NNNNNN.json` and `ledger.json` for a contiguous range. The sample budget comes from `--set samples`.
- `--preview [FRAME] [--out FILE] [--optics DIR] --enable-hardware INDEX`: render one preview using the parameter preview width and preview sample budget.
- `--crop FRAME --x X --y Y --width W --height H [--out FILE] [--optics DIR] --enable-hardware INDEX`: render the full delivery frame and persist one cropped PNG.
- `--pick [FRAME] [--x X] [--y Y] [--optics DIR] --enable-hardware INDEX`: report the linear sensor sample, display RGBA sample, frame digests and exact clock ranges without writing an image.
- `--render [--out DIR] [--shot ID|INDEX] [--reel ID|INDEX] [--frames FIRST COUNT] [--shard I/N] [--cache DIR] [--resume] [--list] [--optics DIR] --enable-hardware INDEX`: render a contiguous selection, write per-frame PNG and receipt JSON, `ledger.json` and `master.wav`. `--list` reports the half-open interval in schema 2 as `selection.first_frame` and `selection.frames` (count). Even a feature-length selection requires no array of frame numbers. Rendering and still sequences iterate the selected interval directly.

To restart an interrupted Windows DXR render, pass `--resume` with the same `--cache DIR`. If a previous run left `master.wav.partial`, use a fresh `--out DIR` and keep the cache. Each frame's `entry.json` is written last and pins the reel binding and exact receipt bytes. Missing, damaged or older entries without these pins require a new capture. Changing one reel's source digest invalidates its frames while other reels remain eligible for reuse. The host checks the frame plan, absolute clock, adapter index, camera and compute shader identities, current show audio, PNG digest and decoded pixels including opacity. A failure to evaluate the audio stops the render. The host rebuilds the selected master from absolute sample ranges and writes the new ledger after the master succeeds.

Render checks the [classic RIFF limit](../audio/README.md#stream-a-pcm-wav) before capturing pictures. Capture, cache admission, master assembly and delivery request absolute 48 kHz intervals from `FilmShow.audio`, splitting each picture frame into blocks of at most 4,096 sample frames. A show must return identical samples across partitions. Each frame's original float32 digest must match the ledger, including resumed frames. The report hashes the concatenated float32 samples and complete WAV independently. The frame ledger and output list still grow with picture count.

The host exclusively creates `master.wav.partial` beside the destination, syncs and closes it, then checks file identity, length and SHA-256 with 64 KiB reads before renaming it to `master.wav`. A conflicting staging file stops publication. Failures leave the previous master in place and attempt to remove only the staging file created by this run. Picture files and the ledger are written separately.

Delivery checks the selected sample range against `MuxView.sample_range`. It validates the master without retaining the mix. The muxer checks the complete movie size once video and metadata sizes are known. The classic RIFF master and 64 MiB JSON record limits still apply independently.

- `--verify --frames DIR [--preset P] [--set K=V ...]`: offline verification of ledger, receipts, PNG decoding, exact clock and seed values, development schedule and show proof. Exits 0 or 1.
- `--verify --deliver DIR [--preset P] [--set K=V ...]`: offline verification of a delivery directory. Prints a `film_verify` report with `mode: "deliver"`, preset and parameter digests, manifest, receipt and delivery record digests, frame range and verified movie summaries, plus `issues`. Exits 0 when every check passes and 1 otherwise. It checks file digests, the `DeliveryManifest`, `FrameDigestLedger` and `DeliveryReceipt` contract through `floki_film.verify_delivery`, the `FilmDelivery` record, each MOV through `floki_interop.verify_mov_source`, video codec/extent/rate/frame count/keyframes, audio track shape and per-frame chunk sample alignment, stream metadata (`gop`, `qp`, codec, extent, rate, packets, adapter, eos), PCM and video payload digests, and host spec/plan/parameter identity. The verifier checks the recorded preset against the loaded show using the same records it hashed. It projects the 240 Hz tick span, checks per-session fences and compares each PCM chunk with its frame ledger digest. Both movies must name the same encoder. The MOV reader checks the H.264 or HEVC configuration, picture order and slice headers against sync flags. This offline check never opens a device or decodes the lossy video bitstream. Passing it gives no evidence of decoded pixel quality.
- `--deliver [--from DIR] --out NEW_DIR --enable-hardware INDEX [--codec h264|hevc|both] [--gop N] [--qp N]` publishes a verified delivery. With `--from DIR`, the render directory determines the range. Otherwise the command streams the whole authored film or one selection using `--frames FIRST COUNT`, `--shot`, `--reel` or `--shard`. A directory and an authored selection are mutually exclusive. Choose a new output directory and leave its sibling staging path free.
- `--serve [--preset P] [--set K=V ...] [--watch PATH ...] [--max-commands N]` and `--watch PATH [PATH ...] [--preset P] [--set K=V ...] [--max-commands N]` launch the resident warm `TakeSource` command server directly through `floki_film_host.run`, emitting `serve_ready` or `watch_ready` and incremental NDJSON / JSON-RPC 2.0 receipts over stdio with atomic rollback and `fix` hints.

Device commands require `--enable-hardware INDEX` before loading optics or opening a device. On Apple Silicon select index 0 for `--still`, `--render` or `--deliver`. The DXR-only preview, pick, crop, stills and cache options fail explicitly on Metal. Windows DXR capture requires an `optics` directory holding the offline-compiled `film.slang`, `film.dxil.json`, `film.dxil` and the four development kernel artifacts (`film-reconstruct`, `film-pool`, `film-spread`, `film-display`) admitted by `floki_gpu.inspect_film` and `DxComputeKernel.inspect`. Generate them with `floki shader-plan film dxil` and `floki study shaders` as described in [docs/film-studies.md](../../docs/film-studies.md). On macOS arm64 (Apple Silicon), `metal_still_capture`, `metal_render_sequence`, `deliver_frames_metal`, `deliver_direct_metal` and `AppleVideoDevice` execute natively on Metal 3 (`floki_film_metal.Take`), VideoToolbox hardware H.264/HEVC (`.MetalPair` shared BGRA IOSurface with zero intermediate PNG roundtrip and `.Nv12Upload` for rational rates such as 30000/1001) and macOS AudioToolbox, with explicit hardware opt-in (`MetalHostOptions { allow_hardware: true }`) and zero software fallback.

## Apple Silicon Metal host pipeline

The Apple Silicon host path lives in [metal_host.blood](metal_host.blood), [metal/scene.blood](metal/scene.blood), [deliver/metal.blood](deliver/metal.blood) and [deliver/metal_nv12.blood](deliver/metal_nv12.blood) and guards every macOS hardware branch with compile-time `std.os.target() is .MacOs` checks so Windows and Linux native builds prune unreachable macOS FFI imports cleanly.

- **Still** uses `metal_still_capture` and `Take.expose` to trace each authored shutter stratum with `samples_per_stratum` lens rays per pixel. The final FP32 AP1 sum feeds the selected display view and the [canonical linear EXR writer](metal/exr.blood). The writer rejects nonfinite and out-of-range samples, checks the encoded SHA-256 and compares all decoded HALF channels against the source one row at a time before renaming the file.
- **Render (`metal_render_sequence`)**: Reuses a single `floki_film_metal.Take` across frames and shots so compiled Metal pipelines stay hot (`opens == 1`, `reused > 0`), writes per-frame PNG, optional ACEScg EXR, frame receipts, 24-bit 48 kHz stereo `master.wav` and `ledger.json`.
- **Direct delivery (`deliver_direct_metal`)** keeps the FP32 shutter sum on the [Metal target](metal/target.blood) and passes the completed private RGBA buffer to the shared BGRA IOSurface. The CPU hashes a separate readback in 64 KiB blocks. The encoder reads the original GPU buffer. The image ledger and show proof cover those pre-encode pixels, while each movie has independent Annex B and video SHA-256 values. The [Apple delivery receipt](metal/receipt.blood) in `delivery.json` also records the digest of each length-prefixed compressed access unit in presentation order, indexed separately for H.264 and HEVC.
- **Zero-copy ink + F5 NV12 IOSurface delivery (`deliver_ink_nv12_metal`)** connects `Take.device()`, `floki_gpu.apple_probe.encode_nv12_surface_pair`, `floki_metal.ExternalTexture`, and `Take.render_ink_post` (`readback_color: false`, `readback_visibility: false`) directly into `stage_track`, `publish_staged_delivery`, `metal_remux_mp4`, and AudioToolbox verification. Optional `MetalInkPrebake` persists GPU-private F3 plates once across the entire take, and show F5 post-passes write `R8Unorm` luma and `Rg8Unorm` chroma planes straight into VideoToolbox's pooled `420v` IOSurface for dual H.264/HEVC MOV and optional fast-start AAC MP4 publication with `0 B` CPU pixel copy (`cpu_pixel_copy_bytes == 0`) and Apple M3 Pro `FrameRooflineReport` telemetry.
- **Directory delivery** verifies source pixels and show proof before encoding. The two hardware sessions borrow a single decoded picture at a time. Both paths record the native registry ID, hardware flag and normalized quality in the Apple encoder record. A film QP of 0 through 51 requests VideoToolbox quality `1 - qp / 51`.
- **Containers** use the exact rational film clock. Set `write_mp4` on `deliver_direct_metal` or `deliver_frames_metal` to request fast-start MP4 with AAC-LC for each selected codec. The [streaming verifier](metal/container.blood) checks file identity, video samples, timing and audio while all MOV and MP4 files remain private. One directory rename publishes the completed set. The optional AudioToolbox probe runs without audible playback.

The offline [frame verifier](verify.blood) accepts a homogeneous DXR or Metal sequence on either platform. It checks Metal registry and pipeline identity, radiance source digest, shutter samples, exact timing, PNG and optional EXR digests. DXR keeps its shader, adapter and development schedule checks. `verify_render_offline(host, directory)` also compares the master WAV with the authored audio. Directory delivery reuses the verified ledger and performs the master check before encoding.

## Delivery pipeline and output

`--deliver --from DIR` validates the render directory completely before creating any output. It checks the host spec, plan digest, parameters, per-frame receipts, ledger, PNG files and decoded RGBA digests, and requires 48 kHz stereo PCM. In one pass it checks each picture's original float32 samples against the ledger and compares the RIFF header and each 24-bit block from `WavStream` byte for byte with `master.wav`. The master must be a regular file with one link, the expected length and stable identity throughout the read. The delivery records separate SHA-256 digests of the PCM and WAV. Wrong preset, plan, parameters or frame identity reports `film.deliver.source.identity`; missing or edited PNGs report `film.deliver.source.png`; ledger defects report `film.deliver.source.ledger`; receipt defects report `film.deliver.source.receipt`; audio digest mismatches report `film.deliver.source.audio`; master WAV mismatches report `film.deliver.source.master`; show proof findings report `film.deliver.source.proof`; a missing source directory reports `film.deliver.source`.

Each directory encoder session covers the requested GOP or the shorter final interval. After session and slot admission, `FilmVideoDevice.encode` calls the host synchronously for stream 0 and then stream 1 at each local frame. The first call opens the absolute frame's PNG, checks its dimensions before inflation and validates its opaque RGBA against the ledger. The second call checks the same buffer against that digest. The encoder drops the buffer before it requests the next picture. A failed read cancels the pair through normal drain and cleanup. An incomplete or out-of-order callback sequence invalidates the report.

For `h264` or `hevc`, `floki_gpu.encode_windows_from` uses that codec for both views and the host publishes stream 0. For `both`, stream 0 is H.264 and stream 1 is HEVC. `DxEncodeReport.matches` checks both streams in every mode. The host validates GOP-local timing and byte coverage before rebasing packets to movie time. It requests each picture's absolute audio interval again, checks the original float32 digest against the validated ledger, and shares this one interval between the requested codecs.

Inside an exclusive staging directory the host opens one private `CODEC.media` file per requested movie. [MuxWriter](../../docs/mux.md#stream-a-camera) emits each picture and its PCM in media order, keeping the decoder configuration across GOPs. It hashes both the original Annex B stream and the canonical media. After drain, the host syncs and closes the private files. It writes each MOV from its final header, media and sample tables. A second replay compares every byte with the closed MOV. Each replay checks the original media file identity, length, EOF and producer SHA-256. The host removes the private files before writing records or promoting the directory.

Staged inspection and offline verification each use one no-follow handle per movie. A sequential pass computes SHA-256 over the file and pins each 64 KiB block. Staged inspection compares the replay during this pass. The [MOV reader](../interop/container/mux/mov/verify.blood) checks the sample tables and walks the media in file order using the same handle. Each reread must match its block pin. The host rejects a file length that disagrees with the writer or delivery record before scanning, checks each PCM chunk against the frame ledger and verifies EOF, file identity, link count and metadata before accepting the result. It checks the staged files again before renaming the directory.

Each MOV and its Annex B stream are capped at 64 GiB. Extended `mdat` and per-track `co64` offsets are selected only when needed. Allow disk space for the private media files and the movie being assembled in addition to the render directory and finished movies. Decoded input storage covers one RGBA picture (up to 64 MiB) plus PNG input and decoder workspace. Other storage includes the device ring, the current GOP's encoded streams (2 GiB combined output limit), one picture's PCM, sample and packet tables and 512 KiB of block pins per GiB of the movie under inspection.

Encoding and staged inspection use the full source ledger. The host releases it after writing the source records, before serializing the packet tables in `delivery.json`. Offline verification reads the published ledger independently, checks the manifest and receipt contract, then retains its SHA-256 and one 32-byte PCM digest per picture for both movies. It releases the decoded ledger before reading `delivery.json`. Each movie's audio chunks are compared by index with the same digest array.

At 30 fps, two hours span 216,000 pictures and 345,600,000 stereo sample frames at 48 kHz. The PCM digest array occupies 6,912,000 bytes. The [CPU boundary tests](deliver/verify_tests.blood) check both passes over that array, a damaged tail, the paired packet tables, the serialized record size and a final HEVC fence error. The size check uses GOP 60, a rate of 30/1 and 32,768 Annex B bytes per packet. Record size varies with the encoded metadata. The 64 MiB limit still applies to each JSON file. These checks do not encode, decode or play a two-hour film.

The encoder accepts even extents from 128 through 4096, 1 through 1,000,000 frames, GOP 1 through 10000, QP 0 through 51 and rational rates from 1 through 240 fps. Invalid extents, frame counts and rates report `film.deliver.extent`, `film.deliver.frames` or `film.deliver.rate`.

A published delivery directory contains:

- `h264.mov` when `--codec h264` or `both`, and `hevc.mov` when `--codec hevc` or `both`. Each QuickTime MOV has one AVC/HEVC video track with 4-byte NAL lengths, BT.709 limited-range square-pixel metadata and a 48 kHz stereo IEEE float LPCM track. No file is written for a codec that was not requested.
- `ledger.json`: the validated canonical `floki_film.FrameDigestLedger` for the delivered range.
- `manifest.json`: canonical `floki_film.DeliveryManifest` schema 1 with film id, plan digest, first frame, frame count, sample count and pixel/audio rollups.
- `receipt.json`: canonical `floki_film.DeliveryReceipt` schema 1 with backend `nvenc`, `nvenc-direct` or `videotoolbox`, manifest digest, exact tick and sample ranges and both rollups.
- `delivery.json`: canonical `FilmDelivery` schema 2 (`film_delivery`) with input mode (`Directory` or `Direct`), preset, film id, parameter digest, codec mode, GOP, QP, extent, rate, clock ranges, master PCM and WAV digests, ledger/manifest/receipt digests, and one `FilmDeliveryMovie` per movie with its file name, bytes, file/video/PCM/Annex B SHA-256 digests, Annex B byte count, encoder adapter/device/LUID/NVENC version/committed bytes and the combined `floki_gpu.DxStreamMetadata` (packets keep each encode session's fence value; offsets and timestamps are rebased to the movie).

Schema 2 records `video_bytes` and `packet_sizes_sha256` for each MOV. Annex B byte counts include start codes and parameter sets. MOV stores the decoder configuration separately and uses length prefixes. Each mux append hashes the two measured lengths as little-endian u64 values in packet order. Verification rebuilds this digest from the packet table and the parsed MOV samples, checks the muxed total, and binds NVENC telemetry to the Annex B totals across streams. Apple delivery also checks the hardware metadata, input mode, source pixel rollup and each access unit digest. Earlier schema 1 records lack these measurements and must be regenerated to pass the new verifier.

`verify_deliver_offline(directory)` and the show-bound verifier enforce the same backend and mode rules. Use `verify_deliver_pinned(directory, expected_delivery_sha256)` with a separately retained canonical record digest to detect coordinated edits to the records. The verifier parses each JSON record once and can reject a bad pin before reading the movies.

The host writes the JSON files with atomic replacement and a trailing newline, runs pinned verification on the staging directory before publishing with one atomic rename. `FilmDeliverReport` on stdout contains the paths, the ledger/manifest/receipt/delivery digests and the full `FilmDelivery` record. Delivery refuses an existing `NEW_DIR` (`film.deliver.out.exists`) or staging path (`film.deliver.staging`). On failure the host removes its own staging directory and leaves an existing destination or unrelated staging tree untouched.

## Zero-readback direct GPU-to-NVENC delivery

[deliver/direct.blood](deliver/direct.blood) provides `deliver_direct`, `deliver_direct_streaming` (backed by `FilmDirectStreamDevice`), `deliver_with_mode` (`FilmDeliveryMode.DirectZeroReadback`), `direct_delivery_binding_issues`, and `verify_deliver_direct_offline` over the multi-slot D3D12-to-NVENC bridge in [`pkg/gpu/nvenc/direct`](../gpu/nvenc/direct/surface.blood). For every selected frame `first_frame + i`, the host evaluates all authored shutter strata via `FilmShow.exposure`, validates each `FilmScene` and GPU transfer bound, renders the real authored scene directly in VRAM (`RGBA16F`, `BGRA8`, or `RGBA8`) through `directRenderFilmScene` and `directNv12Convert` into the NVENC ring, and interleaves exact 48 kHz stereo programme audio from `FilmShow.audio` through `floki_interop.MuxWriter` with zero intermediate `.png` files and zero synthetic test patterns.

`deliver_direct_streaming` streams authored frames lazily and writes retired compressed access units directly into staged MOV spools with a bounded device ring and no 2 GiB whole-selection cap. The ledger and packet tables grow with the number of frames. Both direct entrypoints record codec-independent pre-encode `source_pixel_sha256` in `ledger.json` and `manifest.json`, record separate per-codec compressed digests (`DirectStreamDigest`) for every active stream (both H.264 and HEVC in dual mode), and run `FilmShow.proof` before staging promotion so a rejecting show publishes zero files. `direct_delivery_binding_issues` and `verify_deliver_direct_offline` enforce bidirectional binding between `receipt.backend == "nvenc-direct"` and `delivery.direct`, exact agreement between `direct.compressed_bitstream_bytes` and summed `movie.annex_bytes`, monotonic direct-ring fences across GOPs, zero `.png` files, and optional external `delivery_sha256` pinning.

Run the offline direct-delivery unit and `MemFs` mock tests without a GPU:

```text
blood --frozen test pkg/film_host/deliver/direct_tests.blood --engine native
```

On a reserved Windows x64 NVIDIA RTX adapter, run the `@tag("hardware")` live direct film delivery proof in [deliver/direct_hardware_tests.blood](deliver/direct_hardware_tests.blood):

```text
blood --frozen --read-only-store test --release --engine native pkg/film_host/deliver/direct_hardware_tests.blood --tag hardware
```

## Starter project and wrapper

The [film CLI guide](../cli/README.md#scaffold-check-and-build-a-blood-film-project) walks through `floki film new DIR`, locking the Git dependencies and building the executable. Use `floki film build DIR --sdk-dir /absolute/path/to/floki` to build this platform host. The default pin at `93febfa8` retains its Windows device ABI. Both `floki film check DIR [--binary PATH]` and `floki film build DIR` check the external show against its frozen lock before downloading that SDK into a temporary local compiler workspace. The host retains its native FFI permissions and the show retains empty capabilities. The check report records the compiler stages and optional binary lint. The build rechecks the source and lock digests before publishing the executable. `floki film verify|render|deliver DIR ...` spawns `DIR/out/film.exe` on Windows, `DIR/out/film` elsewhere, or `--binary PATH`, maps the long command flag, forwards standard streams and returns the binary exit status. To convert an approved AVC MOV master into a fast-start AAC MP4 offline, run [`floki film remux`](../cli/README.md#make-a-fast-start-mp4-from-an-approved-mov).

## Cache identity

`floki_film` cache schema 2 pins `params_sha256` in `RenderSettings`, `CacheKey` and `CacheEntry` in addition to the film plan digest, shot, scope, backend, sample count and strata. Changing any `--set` value changes the parameter digest and therefore the shot and frame cache keys, so a parameter set cannot reuse a stale cached frame. `CacheEntry.validate_for` reports a changed plan as `cache.stale` and any other key change including `params_sha256` as `cache.mismatch`.

## Resident preview server

The [resident runtime](resident/source.blood) keeps an authored `TakeSource`, typed `TakeFilm<Pose>`, and retained [ResidentBvh](resident/bvh.blood) warm in memory across interactive edits so camera, lighting, exposure, color grade and audio changes patch uniform blocks in place without rebuilding the world graph, BVH/BLAS or rig hierarchy.

- `DirtyMask` separates `Camera`, `Lighting`, `Exposure`, `Grade`, `Pose`, `Geometry`, `Timeline` and `Audio` invalidations. Uniform edits (`camera.*`, `light.*`, `exposure.*`, `grade.*`, `audio.*` and `FilmParams` keys) keep `bvh_rebuilds == 0`, `rig_rebuilds == 0` and `world_reloads == 0` while reusing the retained `ResidentBvh`. Pose edits transform vertices and run a real bottom-up BVH refit; structural geometry edits rebuild `ResidentBvh` without reloading the world.
- [renderer.blood](resident/renderer.blood) traces the live `FilmScene` through the retained `ResidentBvh` using camera thin-lens aperture/focus, key/fill/rim lights, Kelvin key temperature, EV/ISO/shutter exposure, haze, ASC-CDL grade, `FilmStock`, and `floki_color.View` transforms into linear RGB and RGBA8 buffers, hashing the actual rendered RGBA8 bytes into `frame_digest`. `status` reports an empty `frame_digest` until a preview has rendered, and draw failures preserve dirty flags without overwriting the last valid preview.
- [ResidentSession](resident/session.blood) maintains a monotonic revision counter, `OverrideMask` tracking so untouched shot cuts keep their authored lens and lighting without intensity doubling, atomic scrub staging before fallible `FilmShow.exposure` calls, base-scene-reloading snapshot/restore, atomic `--set K=V` validation with `fix` hints, and staged `--watch` reload via [watch.blood](resident/watch.blood) that commits file stamps only after reload succeeds.
- [protocol.blood](resident/protocol.blood) exposes `parse_serve_args`, `is_serve_invocation`, `process_resident_line_wire`, `serve_lines` and `run_serve` for `--serve` and `--watch` NDJSON and standards-conforming JSON-RPC 2.0 streams (`result`/`error` envelopes preserving request `id` on errors, silent notifications with no `"id"`, and nonzero exit codes on stdin/stdout transport errors) supporting `status`, `set`, `scrub`, `render_preview`, `snapshot`, `restore`, `reload`, `poll_watch` and `shutdown`.

Run the CPU resident suite with:

```text
blood --frozen test pkg/film_host/resident --engine native
```

[resident_tests.blood](resident/resident_tests.blood) and [renderer_tests.blood](resident/renderer_tests.blood) verify zero-allocation hot-path patching and scrubbing (`@budget(max_heap_allocs: 0)`), real BVH reuse vs rebuild and visible pixel deltas across every advertised look control (including fill, rim, key temperature and ISO), failed draw dirty-flag preservation, atomic scrub and bit-exact A-B-A restore, staged `--watch` failure/retry semantics, standards-conforming JSON-RPC 2.0 envelopes and transport error exit codes.

## Verification

Run focused CPU checks from the repository root:

```text
blood --frozen test pkg/film_show pkg/film_host/host_tests.blood pkg/film_host/deliver/cli_tests.blood pkg/film_host/master_tests.blood
blood --frozen test pkg/audio/wav_tests.blood
blood --frozen test pkg/film/cache_tests.blood
blood --frozen test pkg/cli/film
```

```text
blood --frozen test pkg/film_host/deliver/metal_host_tests.blood pkg/film_host/deliver/metal_nv12_tests.blood pkg/film_host/deliver/encode_tests.blood pkg/film_host/deliver/master_delivery_tests.blood pkg/film_host/deliver/verify_tests.blood pkg/film_host/deliver/publication_tests.blood pkg/film_host/deliver/movie_tests.blood --engine native --skip-tag hardware
blood --frozen test pkg/film_host/deliver/frames_tests.blood -k "deliver rejects" -k "delivery maps" -k "offline delivery" -k "deliver refuses" --engine native
```

[`deliver/metal_nv12_tests.blood`](deliver/metal_nv12_tests.blood) validates zero-copy NV12 target binding invariants, deterministic pre-encode frame digests, disabled-consent and non-macOS host guards, and `provide { FilmInkDeviceMetal, FilmRooflineDeviceMetal, FilmPassDeviceMetal }` wiring offline. Its `@target(os: "macos") @tag("hardware")` tests prove pure zero-FFI `floki_film_pass.InkSession` + chained weather `dispatch_compute_pass` execution, 0-LSB HD 1920x1080 `Rec709` NV12 parity with retained plates, and live HD `deliver_ink_nv12_metal` streaming into pooled VideoToolbox `420v` IOSurface dual H.264/HEVC MOV + fast-start AAC MP4 + AudioToolbox verification with `0 B` CPU pixel copy under `MTL_DEBUG_LAYER=1`.

[`deliver/metal_host_tests.blood`](deliver/metal_host_tests.blood) validates Metal backend tokens, `MetalHostOptions` authorization gates, rectilinear camera and scene bridges, VideoToolbox LUID/request/report adapters, canonical ACEScg OpenEXR roundtrip in `MemFs`, disabled-consent refusal on all platforms, and clean platform refusal on non-macOS hosts without lowering macOS FFI symbols. Its `@target(os: "macos") @tag("hardware")` tests prove live Apple Silicon Metal 3 ray-query HD still capture (PNG + ACEScg EXR), multi-frame sequence rendering with pipeline reuse + WAV + ledger, direct `.MetalPair` shared-IOSurface VideoToolbox H.264/HEVC + fast-start AAC MP4 + AudioToolbox delivery with zero PNG roundtrip, and directory-backed NTSC 30000/1001 VideoToolbox delivery through both `deliver_frames_metal` and `AppleVideoDevice`.

[`deliver/movie_tests.blood`](deliver/movie_tests.blood) checks bounded reads across NAL and PCM boundaries, reordered track interleave, malformed offsets, replacement and short reads. [`deliver/publication_tests.blood`](deliver/publication_tests.blood) exercises staged publication in `MemFs` with part corruption, short writes, extra bytes, I/O failures, post-mux edits, conflicting paths and a failed final rename. [`deliver/master_delivery_tests.blood`](deliver/master_delivery_tests.blood) checks slow-picture cache admission, fractional stereo boundaries, WAV damage, file replacement, sample count limits and bit-exact PCM in both published codecs. [The CPU encoder fixture](deliver/encode_tests.blood) drains the real frame source with diagnostic packet data, tests GOP-local failures and checks both original Annex B hashes and complete MOVs against the owned muxer. It exercises a short final GOP on a real temporary filesystem, late picture replacement and nonzero source origins. Its 4096 by 4096, 10,000-picture case tests refusal before the first read with a zero-allocation budget. It does not encode those pictures.

The direction and host tests cover frame rates 24, 25, 30, 24000/1001 and 30000/1001, shutter angles 180000 and 360000, strata 1, 2, 4 and 16, exact tick and sample projection, parameter validation and overrides, planning validation order, a billion-frame selection with a zero-allocation budget, cached mismatch detection, offline lint/params/layout reports and CLI exit codes. `deliver/frames_tests.blood` adds CPU checks for source validation failures (missing or edited PNGs, ledger mismatch, wrong preset/params, bad WAV, audio alignment, existing output, invalid codec/GOP/QP, unsupported extent), offline delivery manifest/receipt/container verification and tamper rejection, typed unsupported-device errors, CLI usage and the generic mux/container contracts. The separate [Windows hardware test](deliver/device_tests.blood) tagged `hardware` renders a verified synthetic render directory fixture and runs real NVENC encode, mux and offline verify end to end for `h264`, `hevc` and `both`, checks GOP/QP stream metadata, and then corrupts a delivered movie to assert verification fails. Device still, render and capture verification paths need explicit hardware opt-in and compiled optics artifacts.
