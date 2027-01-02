# Floki CLI

`floki_cli` ([entrypoint.blood](dispatch/entrypoint.blood)) is Floki's Layer 5 CLI for game and film projects, CPU inspection, MCP and Live Companion sessions, GPU diagnostics, and workspace audits.

Build from the workspace root with Blood 0.0.30 (`-o floki.exe` on Windows; [Get started](../../README.md#get-started)):

```sh
blood pkg fetch && blood --frozen check
blood --frozen --read-only-store build floki_cli.main --dev -o floki
./floki help --json
```

- **Exit codes:** `0` ok, `1` validation/hardware/I/O error, `2` syntax error. JSON failures include an additive `"fix"` hint ([error_hints.blood](io/error_hints.blood)).
- **Built-in worlds:** `WORLD` accepts `builtin:calibration-studio` and `builtin:block-study` in memory ([recipes.blood](provenance/recipes.blood)); author worlds in [Blood](../../README.md#author-a-shot-in-blood).
- **Hardware opt-in:** Device commands require `--enable-hardware INDEX` (`default` or `REGISTRY_ID` on macOS). See [production-guide](../../docs/production-guide.md), [SKILL](../../skills/floki/SKILL.md), [benchmarks](../../docs/benchmarks.md), and [limits](../../docs/limits.md).

## Command index

| Area | Commands | Guide |
| --- | --- | --- |
| Help | `help [overview\|proof\|physics\|visibility\|cloth\|study\|session\|daemon\|export\|audit] [--json]` | [help.blood](help.blood), [usage.blood](io/usage.blood) |
| Film | `film new\|check\|build\|run\|render\|verify\|deliver\|serve\|watch`, `film remux` | [film_host](../film_host/README.md), [ADR 0008](../../docs/adr/0008-film-runtime-show-boundary.md) |
| Edit & color | `edit inspect\|check\|frame\|roundtrip\|benchmark`, `color views\|inspect\|config-check\|lut-check\|bake`, `linear-compare` | [cinema](../cinema/README.md), [color](../color/README.md) |
| Game | `game new\|check\|plan\|build\|play\|view\|agent\|run\|preview\|slice\|replay\|capture\|package\|web-bundle\|cook\|import\|read-asset\|deck-audit\|job`, `cook` | [title](../title/README.md), [player](../player/README.md), [runtime](../runtime/README.md) |
| Export & Steam | `export TARGET WORLD OUT_DIR`, `steam pack\|verify\|preview\|vdf`, `mux` | [mobile_web](../mobile_web/README.md), [steam](../../docs/steam.md), [mux](../../docs/mux.md) |
| Scene & media | `probe`, `catalog`, `plan`, `scout`, `export-usda`, `verify [frame-diff\|media]` | [scene-plan](../../docs/scene-plan.md), [interop](../../docs/interop.md), [verify](../verify/README.md) |
| Agents | `session`, `daemon --stdio`, `daemon --preview` | [agent-session](../../docs/agent-session.md), [companion](../companion/README.md) |
| Physics & proof | `station-audit`, `rain-audit`, `helio`, `torture list\|run`, `proof run\|replay`, `direct-compute` | [station](../../docs/station.md), [helio](../../docs/helio.md), [direct-compute](../../docs/direct-compute.md) |
| Showcase | `showcase play\|cinema\|physics\|*-loop`, `study`, `rainlight`, `sun-check`, `forge`, `studio` | [showcase](../../docs/showcase.md), [film-studies](../../docs/film-studies.md), [rainlight](../../docs/rainlight.md) |
| Shaders & GPU | `shader-plan`, `shader-audit`, `device-probe\|compute\|query\|film\|denoise\|encode`, `vk-frame`, `dx-frame`, `render`, `storyboard`, `bench` | [gpu](../gpu/README.md), [dxr-query](../../docs/dxr-query.md), [vulkan-frame](../../docs/vulkan-frame.md) |
| Audits | `provenance`, `check-dag`, `check-arch`, `audit-source`, `check-standards`, `check-docs [--all]`, `parity-plan`, `audit-parity`, `candidate-plan`, `audit-candidate`, `abba` | [ARCHITECTURE](../../ARCHITECTURE.md), [source-boundary](../../docs/source-boundary.md), [provenance](../../docs/provenance.md) |

## Package layout

`pkg/cli/` organizes `namespace floki_cli` into acyclic subfolders (`<= 25` files/folder, `<= 800` lines/file): [dispatch/](dispatch/entrypoint.blood), [io/](io/usage.blood), root gates ([dag.blood](dag.blood), [source_audit.blood](source_audit.blood), [doc_gate.blood](doc_gate.blood), [help.blood](help.blood)), workflow domains (`film/`, `game/`, `edit/`, `color/`, `linear/`, `provenance/`, `arch/`, `standards/`, `candidate/`, `proof/`, `showcase/`, `study/`, `torture/`), agent stack (`session/` <- `preview/` <- `mcp/`), and GPU diagnostics (`device/`, `shader/`, `ray/`, `direct/`, `vk/`, `dx/`, `solar/`).

## Scaffold, check and build a Blood film project

A film project holds one `caps: []` `show` package pinned to `floki_core`, `floki_film`, `floki_audio`, and `floki_film_show`. [sdk.blood](film/sdk.blood) and [sdk_cache.blood](film/sdk_cache.blood) stage the local `film` wrapper (`--sdk-dir`, local cache, or scratch clone) so FFI stays in local host packages.

```sh
floki film new starter && cd starter && blood pkg lock && blood pkg fetch
floki film check . [--sdk-dir /abs/floki] [--entry MEMBER] [--run FN]
floki film build . [--sdk-dir /abs/floki --target macos-arm64|windows-x64|linux-x64] [--entry MEMBER] [--run FN]
out/film --lint
```

Single-file shows use `floki film check|build|run FILE.blood` ([quick.blood](film/quick.blood)). Multi-package zero-FFI show workspaces stage directly via [workspace_stage.blood](film/workspace_stage.blood) and [stage_entry.blood](film/stage_entry.blood) (`--entry MEMBER`, optional operational `--run QUALIFIED_FN` calling `<qualified_fn>(std.os.args().view_of())` inside the live OS/GPU `provide` stack including `std.tasks.PoolTasks`). Staging admits explicit non-FFI host caps (`.Clock`, `.Env`, `.Fs`, `.Net`, `.Process`, `.Random`, `.Scheduler`, `.Stdio`) while rejecting `ffi: .Some`, `allow_ffi: true`, `allow_callbacks`, `std.Unsafe`, `extern service`, `@c_fn`, `@export`, and native Floki GPU deps; rewrites pure Floki SDK deps (including `floki_engine2d`) to local SDK members; merges missing verified `.Blood` registry lock entries; skips dot-metadata tooling dirs (`.claude`, `.agents`, `.vscode`, `.zed`, `.github`, `.t3`) while enforcing symlink rejection on `.blood` trees; and wires nested `provide` scopes for macOS (`FilmInkDeviceAppleHost(runtime)` + `FilmRooflineDeviceMetal(runtime)` + `FilmPassDeviceMetal(runtime)` inside `floki_metal.PassHost`, [film_metal](../film_metal/README.md)) and Windows (`FilmInkDeviceWindows` + `FilmPassDeviceWindows` inside `floki_gpu.GpuHost` + `floki_film_gpu.FilmGpuHost`, [film_gpu](../film_gpu/README.md)). `verify|render|deliver|serve|watch` forward to the binary ([film_host](../film_host/README.md), [ADR 0008](../../docs/adr/0008-film-runtime-show-boundary.md)).

## Make a fast-start MP4 from an approved MOV

Run `floki film remux INPUT --input-sha256 SHA256 --out clip.mp4 [--codec auto|h264|hevc] [--fps RATE]` ([remux.blood](film/remux.blood)) offline on a reviewed MOV, MP4, Annex-B stream, or `delivery.json`. Supports integer/rational rates (`24000/1001`, `30000/1001`), fast-start `moov`-before-`mdat`, `hvc1` normalization, `co64`, SHA-256 readback, and 48 kHz AAC-LC stereo ([mux](../../docs/mux.md#make-a-fast-start-mp4), [interop](../interop/README.md)).

## Measure an editorial round trip

Run `./floki edit benchmark` ([benchmark.blood](edit/benchmark.blood)) for the fifth [ADR 0006](../../docs/adr/0006-cinema-core-pure-blood.md) workload (18-frame, 30 fps, 48 kHz compile/encode/restore/replay emitting a [BenchmarkReceipt](../film/README.md#benchmarkblood)). Use `floki edit inspect|check|frame|roundtrip` for edit lists and `floki color views|inspect|config-check|lut-check|bake` for color configs and `.cube` LUTs ([color](../color/README.md)).

## Compare a linear film frame

Run `./floki linear-compare SCENE DIR --reference-sha256 REF --receipt-sha256 RECEIPT` ([comparison.blood](linear/comparison.blood)) offline for [ADR 0006](../film/benchmark.blood) scenes (`coated-glass`, `skin-wax`, `macro-hair`, `simulation-volume`) or `calibration` (`--inputs-sha256`). Verifies `reference.f32`/`beauty.f32`/`moments.f32` digests and prints RGB error and noise metrics ([film_host](../film_host/README.md#export-a-raw-linear-candidate), [skin-wax](../../docs/skin-wax.md)).

## Plan, run, replay and package a game scaffold

Run game commands on trusted Blood workspaces ([scaffold.blood](game/scaffold.blood), [source.blood](game/source.blood), [build_receipt.blood](game/build_receipt.blood)):

```sh
floki game new starter [--floki-rev 40_HEX_SHA] && cd starter
blood pkg lock && blood pkg fetch && blood --frozen test rules playable bridge
floki game check . && floki game plan . && floki game build . [--target SLUG] [--opt z|3] [--lto full|thin] [--subsystem windows|console]
floki game play . [--window --audio | --probe-av] [--level ID] [--seed N]
```

Supports desktop (`windows-x64`, `macos-arm64`, `linux-x64`), WASI (`wasm32-wasip1` + `web-bundle`), mobile libraries (`android-arm64`, `ios-arm64`, `ios-sim-arm64`), `deck-audit`, and `job` ([title](../title/README.md), [player](../player/README.md), [mobile_web](../mobile_web/README.md), [ADR 0007](../../docs/adr/0007-game-pipeline.md)). `floki game package ... [--runtime floki-runtime.exe] [--redist FILE]` bundles the slim in-process standalone runtime (`floki_runtime.main`, [runtime](../runtime/README.md), zero `VCRUNTIME140.dll`, PE32+ verification in [shipping.blood](game/distribution/shipping.blood), SHA-256-pinned redistributables) across `local`/`itch`/`steam`. `floki game import|cook SRC OUT --license SPDX [--bc-route auto|bc7|bc5|bc3|astc4x4|astc6x6] [--audio-codec qoa|wav] [--lod-levels 1..4] [--font-range ascii|latin1]` ([pipeline.blood](game/importer/pipeline.blood)) cooks `.glb`, `.wav`, `.ttf`/`.otf`, `.png`, and `.exr` into `assets.fpak`, `import.receipt`, and `assets_manifest.blood` ([assets](../assets/README.md)). `floki game capture TARGET [--fps 24|30|60|120] [--res WxH] [--ticks N] --out trailer.mp4 [--screenshot frame.png] [--encoder auto|cpu-avc|nvenc|videotoolbox]` ([command.blood](game/capture/command.blood)) records deterministic fast-start H.264/AAC-LC trailers and PNGs with a JSON `CaptureReceipt`. Layer 5 netcode transport adapters ([adapter.blood](game/net_transport/adapter.blood): UDP, WebRTC SCTP, Steam SDR relay) bridge pure `floki_netcode` sessions alongside host debug gizmos, inspector, and hot-reload ([host](../host/README.md)).

### Inspect or display a verified player

`floki game view DIR MODE [--level ID] [--seed N]` inspects an existing build without rebuilding: `--inspect` runs CPU verification; `--readback`, `--audio-preview`, `--probe-av`, and `--window --audio` drive live cross-OS presentation and `DesktopAudio` ([view.blood](game/view.blood), [window.blood](game/window.blood)) on Windows (D3D12 `DxWorldPresenter` Flip-Model swapchain, `0 B` static re-upload on repeat calls), macOS (Metal 3 `AppleWorldPresenter`), and Linux (Vulkan 1.4 `VkWorldPresenter`). Interactive window loops route stepping through canonical batched `CMD_STEP_AND_PRESENT` (`1..=16` ticks per `FLKW` round-trip in [wire.blood](game/transport/wire.blood)), resident `S3DC`/`S3DF` world lowering ([world_bridge.blood](game/presentation/world_bridge.blood), [live_pipeline.blood](game/presentation/live_pipeline.blood)), `floki_hud.StandardGameMenus` GPU HUD draw-list lowering (`Esc` Pause Menu/cursor toggle, `Alt+Enter` fullscreen, live audio bus gains in [desktop_ui_bridge.blood](game/presentation/desktop_ui_bridge.blood)), and zero-allocation `RealtimeAudioMixer` + `AudioPhysicsRouter` stereo PCM pumping into `DesktopAudio`. Use `floki game agent DIR` for agent control.

### Record and replay actions

Run `floki game run|preview|slice DIR [--level ID] [--ticks N] [--seed N] [--input FILE | --action TICK ID VALUE ...]` and `floki game replay DIR [game.run|game.preview|game.slice]` to record `FACT` inputs with state digests and verify convergence (`converged=true`; [player](../player/README.md#play-and-record), [title](../title/README.md#record-and-replay-a-session)).

### Interactive Game Studio

Run `floki game studio <new|inspect|sculpt|edit|export|preview>` ([command.blood](game/studio/command.blood), [bake.blood](game/studio/bake.blood), [metal_preview.blood](game/studio/metal_preview.blood)) for 100% Pure Blood interactive scene and asset authoring without JSON, Blender, or Godot. Connects [companion studio](../companion/studio/document.blood) sessions (`expected_rev` atomic revisions, undo/redo, authenticated loopback panel, Pure Blood `.blood` exporter with `--verify-check`) directly to G7-2 Quilez SDF Dual Contouring, Half-Edge corridor modeling, LSCM Auto-UV, Geodesic Auto-Skin, 2-bone IK + `.fanim`, MLS-MPM fluid splats, `DebugGizmoBatch`, `AudioPhysicsRouter`, canonical `.fpcg` recipes, and Apple Silicon Metal 3.1 viewport preview (`game_studio_render_metal_preview`).

## Generate a SteamPipe preview

Run `floki steam vdf preview --app APP_ID --desc TEXT --depot DEPOT_ID TARGET --root DIR --file LOCAL DEST ...` to write multi-OS SteamPipe VDF scripts and a readback-verified `steampipe.receipt` offline without SteamCMD (`Preview` on, no `SetLive`; [steam](../steam/README.md), [docs/steam.md](../../docs/steam.md)).

## Inspect a scene without a GPU

Run `floki probe WORLD`, `floki catalog WORLD`, `floki plan WORLD|--example NEW.html`, `floki scout WORLD PART SHOT`, and `floki export-usda WORLD OUT.usda` on CPU ([scene-plan](../../docs/scene-plan.md), [interop](../../docs/interop.md)). Use `floki session` or `floki daemon --stdio|--preview` for live editing ([agent-session](../../docs/agent-session.md), [companion](../companion/README.md)).

### Verify against a trusted job

`floki verify WORLD [--expect JOB.json] [--png FRAME.png] [--pcm MIX.f32le [--channels 1|2]]` checks timeline, rooms, poses, framing, and audio offline against an optional `<= 64 KiB` `--expect` contract (`version: 1`, `profile: "neutral"`, `identity_sha256` pins from [capture.blood](capture.blood)). Standalone checks use `floki verify media` and `floki verify frame-diff` ([verify](../verify/README.md)).

## Record a decision and replay both outcomes

`floki proof run GENRE --seed N --out NEW_DIR` and `floki proof replay DIR --plan-sha256 SHA256` ([command.blood](proof/command.blood)) record both branches (`fps-horror`, `action-rpg`, `metroidvania`, `rts-city`, `vehicle-flight-marine`, `online-coop`, `cinema`), validate checkpoint restore, and replay every byte offline ([showcase](../../docs/showcase.md), [limits](../../docs/limits.md)).

## Inspect a physics benchmark

Run `floki torture list [CASE]` for the JSON catalog of GPU physics cases (`C01`, `C43`, `S01`-`S59`, `O01`-`O08`, `V01`-`V08`, `I01`-`I08`, `R01`-`R08`, `E01`, `E02`) and `floki torture run CASE d3d12|metal --enable-hardware INDEX [--strong]` on authorized hardware ([ADR 0004](../../docs/adr/0004-gpu-unified-physics.md), [verify](../verify/README.md#physics-case-plans-and-evidence)).

### Compare CPU time steps

Run the 240/480/960 Hz CPU convergence suite via `BLOOD_NO_VERDICT_CACHE=1 blood --frozen --read-only-store test --release --engine native --skip-tag hardware -k "time refinement"` on `pkg/cli/swept/evidence_tests.blood`, `pkg/cli/rigid/stack_tests.blood`, `pkg/continuum/reference/combustion_tests.blood`, `pkg/cli/fabric/refinement_tests.blood`, and `pkg/deformable/press/compression_tests.blood` ([continuum](../continuum/README.md#numerical-verification), [deformable](../deformable/README.md#inspect-the-embedded-stroke)).

## Rigid contact fixtures

[experiments_tests.blood](rigid/experiments_tests.blood) and [cases_tests.blood](rigid/cases_tests.blood) check a 10-cube sleeping tower (`<= 10 mm` drift), 5-piece beam fracture (`287 N` vs `289 N`), glancing/rotated/sliding impulses, 240 m/s swept walls, capacity bounds, and 50,000 pairs (`0.00002` tolerance; [rigid](../rigid/README.md)).

## Photograph a replay

Use [`floki showcase`](showcase/command.blood) (`cinema`, `physics`, `play`) with `plan`, `capture`, `sound`, `check`, `conform`, and `export` bound by pinned digests to render and verify 4K showcase reels ([showcase](../../docs/showcase.md)).

### Capture a physics preview

Run `floki showcase physics tile LOADS.json --plan-sha256 PLAN SHADER_DIR FRAMES FIRST COUNT 16 --enable-hardware INDEX` for 800x450, 16 spp chapter previews (`0`, `120`, `240`, `360`, `480`, `600`) and check via `showcase physics check` ([physics studies](../../docs/showcase.md#physics-studies)).

## Photograph one continuous loop

Use `floki showcase harbor-loop|press-loop|signal-loop` (`plan`, `sound`, `capture`, `conform`, `export`) for seamless 80-frame, 30 fps, 32 spp (128,000 stereo 48 kHz samples) loops without `--excerpt` ([loop_program.blood](showcase/loop_program.blood), [continuous loops](../../docs/showcase.md#continuous-loops)).

## Prepare and audit an offline compute program

`floki shader-plan PROGRAM spirv|dxil|msl` emits Slang source, BLAKE3 digest, entry point, and compiler args (`query`, `projection`, `diffuse`, `flip-*`, `pyro-*`, `bake`, `film`, `vk-frame`); compile with `slangc` or [compile_slang.blood](../../scripts/compile_slang.blood) and audit via `floki shader-audit`. Run DirectCompute via `floki direct-compute plan|audit|oracle|run` ([direct-compute](../../docs/direct-compute.md), [fluid](../../docs/fluid.md), [volumes](../../docs/volumes.md), [metal-query](../../docs/metal-query.md)).

## Inspect a Windows device

On authorized Windows x64 hardware, run each diagnostic in a fresh process with `--enable-hardware INDEX` ([probe.blood](device/probe.blood), [command.blood](ray/command.blood)): `device-probe vulkan|dxgi`, `device-query vulkan|dxr`, `device-film dxr|vulkan`, and `device-denoise` ([vulkan-probe](../../docs/vulkan-probe.md), [windows-probe](../../docs/windows-probe.md), [vulkan-query](../../docs/vulkan-query.md), [dxr-query](../../docs/dxr-query.md)).

## Check sunlight through a flat interface

After building the film shader ([rainlight](../../docs/rainlight.md)), run `floki sun-check SHADER_DIR --enable-hardware INDEX` ([check.blood](solar/check.blood), [interface.blood](solar/interface.blood), [whitewater.blood](solar/whitewater.blood)) to check radiance, Snell/TIR `interface_rgb`, `conductor_gloss`, `mineral_reflection`, `whitewater` drift, and finishes within `0.00002` error.

## Encode a Windows test pair

Run `.\floki.exe device-encode nvenc NEW_DIR --enable-hardware INDEX` ([encode.blood](device/encode.blood)) on a reserved NVIDIA GPU to encode and verify an H.264/HEVC MOV pair with 48 kHz stereo markers; run independent decodes per [nvenc](../../docs/nvenc.md#check-a-movie-pair).

## Inspect an Apple device

On an authorized Apple silicon Mac (main thread, dedicated process): run `floki device-probe metal --enable-hardware default` ([apple-probe](../../docs/apple-probe.md)) for decimal `metal.registry_id`, then `floki device-query metal SHADER_DIR --enable-hardware REGISTRY_ID` ([metal.blood](ray/metal.blood)) for 4 frames and 44 ray-query checks ([metal-query](../../docs/metal-query.md), [videotoolbox](../../docs/videotoolbox.md)).

## Render on a supported device

Run `floki render WORLD OUT.png [--part INDEX] [--shot ID] [--time-ns NS] [--backend d3d12|vulkan|metal]`, `floki storyboard WORLD OUT_DIR`, and `floki bench WORLD [--iterations N]` via [production.blood](production.blood) (`d3d12`, `metal`, or `vulkan` with `FLOKI_VK_SHADER_DIR`; [vulkan](../gpu/vulkan/README.md), [benchmark](../../docs/benchmark.md)).

## Review a Windows v1 frame plan

`floki dx-frame reference ...` ([reference.blood](dx/reference.blood)) and `floki dx-frame ...` ([candidate.blood](dx/candidate.blood)) run pinned v1 frame/video plans on the Pure Blood D3D12 renderer (`GpuSession` / `DxFrameRenderer`, zero C/Objective-C sources); compare receipts offline via `floki dx-frame compare`.

## Audit source types and package grants

```sh
git ls-tree -r --full-tree HEAD > tree.txt
./floki audit-source tree.txt && ./floki check-arch
blood --frozen --read-only-store map --deps --limit 100000 --json > map.json && ./floki check-dag map.json
./floki provenance builtin --reviewed-sha256 SHA256
```

[`audit-source`](source_audit.blood) verifies `only_blood_sources: true`, `native_source_files: []`, 59 Git blob pins, and pinned artwork ([source-boundary](../../docs/source-boundary.md)). [`check-arch`](arch/audit.blood) and [`check-dag`](dag.blood) enforce the 6-layer, 50-package, 227-grant DAG ([ARCHITECTURE](../../ARCHITECTURE.md)). [`provenance`](provenance/audit.blood) checks built-in recipes or offline packs ([provenance](../../docs/provenance.md)).

### Source standards

Run `./floki check-standards tree.txt [previous.blood]` ([audit.blood](standards/audit.blood), [scan.blood](standards/scan.blood), [limits.blood](standards/limits.blood)) to enforce `<= 800` non-doc lines/file, `<= 25` files/folder, zero `pub` in `*_tests.blood`, zero stutter names, zero catch-all folders, zero `_v<digit>` stems, zero 3+ file `<prefix>_*.blood` clusters, zero `std.Unsafe` in the 41 pure non-FFI/non-host packages (`unsafe_in_pure_package`), and zero new `win_alloc_zero` or `@repr(C, union)` word-copy footguns (`unbounded_raw_ffi_footgun`).

## Compare adapter evidence

With all native adapters retired (`only_blood_sources: true`), `floki parity-plan TREE.txt` emits an empty source list and `floki audit-parity` rejects vacuous checks ([parity_check.blood](parity_check.blood), [source-boundary](../../docs/source-boundary.md#compare-a-replacement)).

## Keep guides aligned with code

```sh
git diff --name-only --no-renames BASE HEAD > changed.txt
./floki check-docs changed.txt && ./floki check-docs --all tree.txt
```

[`doc_gate.blood`](doc_gate.blood) enforces two checks in CI ([full.yml](../../.github/workflows/full.yml)):

- **Diff coverage (`check-docs CHANGED.txt`):** Non-test production edits require an updated owning `pkg/<pkg>/README.md`, `README.md`, or topic guide (`docs/*.md` or `skills/*.md`). Test-only files (`*_tests.blood`) and `pkg/cli/standards/limits.blood` are exempt so package READMEs stay concise.
- **Markdown and Mermaid checks (`check-docs` and `check-docs --all TREE.txt`):** Checked `.md` files must be non-empty, free of em dashes (`U+2014`) and machine-local paths, close every backtick/tilde fence, and use valid Mermaid headers, balanced `subgraph`/`end` blocks, non-keyword flowchart node IDs, and quoted labels for special characters.
