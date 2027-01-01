# 0008. Film runtime: Blood-first single binary and show boundary

Status: Accepted (2027-01-01).

Related: [0005](0005-film-pipeline.md) (film pipeline contract and CLI foundation).

## Context

A film needs a single source of direction and a reproducible build. The show owns creative choices and show-specific verification. Floki owns execution, device access and delivery. A generated report must never become an input that the director has to maintain.

The original design identified five generic device responsibilities in the show engine.

- F1: GPU executor for `floki_ink.CompiledScene`.
- F2: visibility 3D dispatch and readback.
- F3: retained plate cache.
- F4: macOS audio output.
- F5: custom compute pass seam for show-owned passes.

## Decision

1. **A film is a Blood program.** A film is a Blood entry compiled with the selected show package and Floki packages into one binary. `floki film build` emits that binary; the binary owns its CLI and can run directly. `floki film` is a wrapper around project scaffolding, build and binary invocation.
2. **Separate direction from execution.** [floki_film_show](../../pkg/film_show/README.md) defines the `FilmShow` interface, `FilmPlan` scheduling and selection, `FilmParams` and exact shutter and sample clocks. It has `caps: []` and no native dependencies. [floki_film_host](../../pkg/film_host/README.md) owns frame evaluation, device submission, rendering, delivery, CLI parsing and receipts. Neither library imports a show.
3. **Keep `floki_film` show-neutral.** The `caps: []` package depends only on `floki_core`. It owns physical scene and material types, validation, film, shot, reel, delivery, schedule, receipts, parity and benchmark types. Render, GPU and host packages consume that model. Device layouts, transfers and sample moments belong to `floki_gpu`.
4. **One film binary exposes the CLI directly.** The entry supports `--lint`, `--verify`, `--still`, `--stills`, `--crop`, `--pick`, `--params`, `--set`, `--dump-layout`, `--preview`, `--render` and `--deliver`. Deterministic output can be requested as JSON on stdout; receipts and manifests are generated artifacts, not authored source.
5. **No JSON is authored source.** Episode direction, cast, sets, cameras, blocking and parameters are Blood. Canonical hashes are Blood constants or test fixtures. Generated receipts and manifests may be written to stdout or a cache directory only when requested.
6. **Long films are structural.** Exact rational clocks use 240 Hz simulation and 48 kHz audio. A frame is a pure function of `t_ns` and seed. Shots have half-open frame ranges; reels group shots; cache keys are per frame or shot; rendering supports shards, resume and streaming encode. Multiple delivery rasters do not duplicate film source.
7. **Show packages own only show direction.** The show package owns Soot Storybook palette, contour, ink and paper rules, cast, wardrobe, anatomy, entities, locations, prefabs, world props, story, episode direction, blocking, camera, light, performance, sound cues, voice references and show-specific proof. Floki never imports the show package.
8. **Move F1-F5 into Floki.** Floki owns the generic device seams and host libraries for:
   - F1 `CompiledScene` upload, opcode recording, render target and RGBA readback.
   - F2 visibility 3D BLAS/TLAS build, dispatch, readback, samples and timing.
   - F3 retained plate cache with explicit ownership and eviction.
   - F4 macOS AudioToolbox/AudioQueue output beside Windows WASAPI.
   - F5 a generic compute pass seam accepting show-owned HLSL/MSL, entry, groups, constants and bindings while Floki owns compilation, barriers, targets and readback.
   Show shader programs and Soot look passes stay show-side and use the seam.
9. **Separate the film GPU session from existing frame paths.** A new render-only film session (`FilmGpuSession` / `FilmGpuHost`) serves F1-F5 without folding Nenek-style scene textures and compute passes into existing `GpuSession`, `DxFrameRenderer` or Metal query renderers. Existing frame, query, encoder and audio paths remain unchanged.
10. **Archive is outside the active show repository.** `archive/season1-ep00-10` moves to the private archive repository with LFS. Active engine tests and release policy stop reading archive data; history references use small active fixtures or archive-owned tests.
11. **Upgrade compiler and Floki before film runtime work.** Blood 0.0.30 is adopted in Floki first, released, then adopted in Nenek. Visual changes remain gated by 0 LSB canonical parity unless the owner explicitly approves a reviewed change with before and after evidence.
12. **The old package-count target is retired.** Nenek's target is a show package boundary, not a fixed 18-package count. The 25,000-line package ceiling still splits show code into cohesive show packages.

## Implementation status

### Build and run a film

`floki film new DIR` creates a project offline. Its only workspace member is `show`, with direction, tests, `caps: []` and four pinned Git dependencies. The workspace grants no host permissions.

Both `floki film check DIR` and `floki film build DIR` validate the project and its frozen lock. They check the show separately, fetch the [pinned SDK revision](../../pkg/cli/film/scaffold.blood) over HTTPS, verify the origin and commit, and stage the show in a temporary local workspace. The [SDK builder](../../pkg/cli/film/sdk.blood) creates the local `film` package, executable entry and device implementation only there. It leaves `*_tests.blood` files in the original project and rejects a project that supplies its own `film/` directory. The build needs network access. The resulting executable runs without an SDK checkout.

This separation keeps raw memory access in trusted local FFI packages, as required by [Blood 0.0.30](https://github.com/anomalyco/blood/blob/v0.0.30/compiler/check/provide/policy.blood#L372-L385). A downloaded dependency cannot request `std.Unsafe`. The show has no driver authority.

A successful build publishes `out/film.exe` on Windows or `out/film` on macOS and Linux by default. A failed build preserves the previous executable. The [film CLI](../../pkg/cli/README.md#scaffold-check-and-build-a-blood-film-project) can run the binary directly or forward verification, rendering and delivery commands.

### Windows capture and delivery

The host requires `--enable-hardware INDEX` for device work. DXR capture uses admitted optics artifacts. NVENC delivery requires a supported NVIDIA GPU on Windows x64.

- **Capture.** The [GPU driver](../../pkg/gpu/README.md) checks each mapped region before packing or reading a row. On an RTX 4070 Ti, the original and updated drivers produced identical PNGs and decoded RGBA for Rainlight frame 101 at 1920 × 1080 and 128 samples per pixel. The test checked fence completion and the lengths of both result planes. It did not compare the sample moments independently.
- **Delivery.** The [host](../../pkg/film_host/README.md) streams pictures and audio intervals through [MuxWriter](../mux.md#stream-a-camera). Each streamed MOV and Annex B stream has a 64 GiB limit. The writer selects extended media sizes and 64-bit chunk offsets when needed.
- **Verification.** `--verify --deliver DIR` checks records, digests and container structure offline. [Decoded pair verification](../../pkg/verify/README.md) also checks decoded pictures and PCM through a decoder, reading the source in 64 KiB blocks.

A clean Windows project verified 30 locked dependencies and passed three show tests. A standalone film rendered six 320 × 180 frames. The H.264 and HEVC MOV files matched the SDK build byte for byte. Independent decodes confirmed six frames and 9,600 stereo sample pairs per movie at 48 kHz. Long-form delivery still needs a timed run and recovery evidence.

### Frame ownership

The [film pass](../../pkg/film_pass/README.md#render-one-independent-ink-frame) validates a frame, plans coverage, reads visibility and clears session state. A standalone client at [e20bce7a](https://github.com/nakafaai/floki/commit/e20bce7a2f513c71d2b5ec6346df5371f8269d3d) passed four tests without FFI grants. The client supplies recording operations. The pass opens no device. A separate D3D12 test checked visibility on a covered frame, rejected stale reads and verified every pixel of the next plain frame.

### Metal

The host still needs Metal capture and delivery. AudioQueue callbacks and standalone compute passes have run on macOS.

A separate [typed Metal client](../../pkg/film_metal/README.md#verify-a-standalone-client) exercised F1 and F2 together on an Apple M3 Pro with Metal API Validation. It fetched [ef18de6e](https://github.com/nakafaai/floki/commit/ef18de6e93f8fd71ab292aa9486c33fef1116410) from Git, passed a frozen Blood 0.0.30 check and built in development mode with a read-only store. It rendered two overlapping planes with a half-pixel cut and a plate save between draws. Hardware ray queries and compiled ink produced the expected RGBA8 and parent ID at all 2,073,600 pixels. All 8,294,400 lanes were painted, with zero misses, ambiguous samples or incorrect witnesses. This single-frame test covers the recorder and readback. Show-image parity, full film capture and macOS delivery remain open.

The [three-exposure client](../../scripts/metal/main.blood) fetched [929a49c4](https://github.com/nakafaai/floki/commit/929a49c4c57811684848e1341d9b7761b0f1165c) from Git with the same grants. On the M3 Pro it rendered a right cut, a left cut at different depths and the right cut again. One device open and four reflected pipeline builds served all three HD exposures with eight reuses. The client verified color, closest depth and parent at all 6,220,800 pixels, probe masks and counts for 24,883,200 samples. A separate [33-frame test](../../pkg/film_metal/take_tests.blood) alternated ray and compute visibility. It reused five pipelines 95 times without carrying plates or lane history into the next exposure.

## Consequences

- One authored film compiles to one binary; Floki cannot silently depend on show JSON or show code.
- Shared engine changes go to Floki; show direction changes stay in the show package.
- Every visual change is gated by 0 LSB canonical parity unless explicitly reviewed with evidence.
- Nenek loses archive data, generic GPU/render code, the JSON modular reader and JSON episode source in stages, each proven by parity and tests.
- Existing hard-coded Floki film demos remain regression examples until their generic camera, capture and delivery functions move into the host without changing pinned pixels.
- Update the [workspace](../../workspace.blood), [dependency checks](../../pkg/cli/dag.blood), [source inventory](../../pkg/cli/source_audit.blood) and [candidate validation](../../.github/workflows/full.yml) together when package membership or source grants change.

## Follow-up work

- Integrate the typed Metal take into film capture and compare the resulting shots with approved images. Verify macOS audio, encoding and delivery end to end.
- Connect the typed episode books to the show interface. Remove generic show-side rendering only after matching the reference images.
- Measure long-form export and recovery across reels, wire [delivery presets](../../pkg/film/preset.blood) into the host, complete installer validation and publish the film benchmark.
