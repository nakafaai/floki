# 0008. Film runtime: Blood-first single binary and show boundary

Status: Accepted (2027-01-01).

Related: [0005](0005-film-pipeline.md) (film pipeline contract and CLI foundation).

## Context

Floki has `pkg/film` contracts, receipts, parity, benchmark, reel, receipt and delivery contracts, plus `pkg/cli/film` scaffolding and build planning, but no authored film runtime. `floki film` can create a project, check and plan it, and emit a build recipe; it cannot yet compile a film into one binary or render and deliver it through a generic host.

Real rendering and demonstration films still live in Nenek Sukahati or in Floki's hard-coded showcase, study and rainlight paths. Nenek also carries generic GPU, render and runner code plus authored JSON episode data. The owner direction is a film written in Blood, compiled into one binary, with Floki owning all generic engine and runtime work. A show repository owns only art direction, story, blocking, camera, lighting, sound direction and show-specific verification. JSON is only a generated artifact and never authored film or show source.

The remaining generic GPU gaps currently exist only in Nenek's `engine/gpu`:

- F1: GPU executor for `floki_ink.CompiledScene`.
- F2: visibility 3D dispatch and readback.
- F3: retained plate cache.
- F4: macOS audio output.
- F5: custom compute pass seam for show-owned passes.

## Decision

1. **A film is a Blood program.** A film is a Blood entry compiled with the selected show package and Floki packages into one binary. `floki film build` emits that binary; the binary owns its CLI and can run directly. `floki film` is a wrapper around project scaffolding, build and binary invocation.
2. **Add `floki_film_host`.** A new host library owns the generic runtime: `FilmHost`, `Painter`, `FilmParams`, exact sample and time model, frame evaluation, capture, render, delivery, CLI parsing, receipts and agent catalog. It never imports show names or show data.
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

Wave 1 and part of Wave 2 have landed: `pkg/film_host` provides `FilmParams`, exact shutter clocks, the `FilmShow` seam, `FilmHost`, offline lint/params/layout reports, the DXR `Painter`, still/render/verify commands, Windows x64 NVENC delivery encode/mux with offline delivery verification, and the film binary CLI; `floki film new/check/build` create a Blood starter project, check it and invoke the frozen compiler, and `floki film verify|render|deliver` spawn the built binary. `pkg/film_gpu` provides the Windows Direct3D 12 render-only `FilmGpuSession`/`FilmGpuHost`, `CompiledScene` opcode executor and visibility 3D dispatch/readback (F1/F2), and `pkg/gpu` adds the generic retained plate index (F3), macOS AudioQueue output source (F4) and the pure custom compute pass contract (F5a). Delivery uses Windows x64 NVIDIA NVENC hardware only; there is no software fallback or macOS delivery path. macOS Metal session backend, live macOS audio device proof, Metal F5 execution and Metal capture remain later work. A Git-pinned consumer needs explicit file and terminal capabilities. Blood 0.0.30 separately forbids `std.Unsafe` in fetched dependencies, even with `allow_ffi`; workspace-member Floki packages compile and pass the RTX still and render smoke, so the standalone consumer packaging or capability policy remains open.

## Consequences

- One authored film compiles to one binary; Floki cannot silently depend on show JSON or show code.
- Shared engine changes go to Floki; show direction changes stay in the show package.
- Every visual change is gated by 0 LSB canonical parity unless explicitly reviewed with evidence.
- Nenek loses archive data, generic GPU/render code, the JSON modular reader and JSON episode source in stages, each proven by parity and tests.
- Existing hard-coded Floki film demos remain regression examples until their generic camera, capture and delivery functions move into the host without changing pinned pixels.
- The workspace package list, DAG grants, source audit inventory and candidate evidence counts change when `pkg/film_gpu` and `pkg/film_host` are added; all must be updated in the same pull request.

## Follow-up work

- Wave 1: resolve standalone Git-pinned consumer packaging for Blood 0.0.30 capability rules. Windows x64 NVENC delivery encoding, movie mux and offline delivery verification are implemented; macOS delivery remains later work.
- Wave 2: add the macOS Metal F1/F2 backend, F5c pass compilation and dispatch, live macOS AudioQueue device proof and Metal film capture behind RTX and Apple silicon gates.
- Wave 3: convert Nenek active episodes to Blood show packages and remove generic GPU/render/JSON paths.
- Wave 4: long-form reels, sharding, resume, delivery presets, installer, external-film example and public benchmark.
