<h1 align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/floki-dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="docs/assets/floki-light.svg">
    <img alt="Floki" src="docs/assets/floki-light.svg" width="320">
  </picture>
</h1>

<p align="center">
  <a href="docs/source-boundary.md"><img alt="100% Pure Blood" src="https://img.shields.io/badge/100%25_Pure_Blood-991b1b?style=flat-square"></a>
  <a href="#platforms"><img alt="macOS, Linux and Windows" src="https://img.shields.io/badge/macOS_%C2%B7_Linux_%C2%B7_Windows-047857?style=flat-square"></a>
  <a href="#license"><img alt="MIT or Apache-2.0" src="https://img.shields.io/badge/MIT_%2F_Apache--2.0-4f46e5?style=flat-square"></a>
</p>

<p align="center"><strong>Agent-native procedural 3D, simulation, GPU rendering, and recorded sound in <a href="https://github.com/anomalyco/blood">Blood</a>.</strong></p>

<p align="center">
  <a href="#showcase">Showcase</a>&nbsp;·&nbsp;<a href="#get-started">Get started</a>&nbsp;·&nbsp;<a href="#examples">Examples</a>&nbsp;·&nbsp;<a href="#capabilities">Capabilities</a>&nbsp;·&nbsp;<a href="#platforms">Platforms</a>&nbsp;·&nbsp;<a href="#architecture">Architecture</a>
</p>

## Showcase

Watch the courier duck under the winch in [Ink Harbor](docs/showcase.md#ink-harbor) ([4K MP4 with sound](https://github.com/nakafaai/floki/releases/download/v0.2.0/floki-warden-4k.mp4)) or follow a searchlight across the swell in [Emulsion Rescue](docs/showcase.md#emulsion-rescue) ([4K MP4 with sound](https://github.com/nakafaai/floki/releases/download/v0.2.0/floki-signal-4k.mp4)).

- **One clock for picture and sound.** A 240 Hz simulation shares its timeline with the camera and 48 kHz stereo mix.
- **Reproducible shots.** Replay a decision from its seed, inspect the camera at a cut and compare the resulting frames.
- **Native rendering.** Develop an exposure on the GPU with motion blur, focus and a choice of film stock.
- **Agent editing.** Change a scene through the CLI or MCP and replay the edit from the session journal.

## Get started

### Start with a coding agent

Paste this prompt into Codex, Claude Code, Antigravity, or OpenCode to bootstrap Floki, connect the read-only MCP daemon, and run separate CPU and GPU proofs. Read [docs/agent-quickstart.md](docs/agent-quickstart.md) for the full agent tutorial and command reference.

```text
Bootstrap Floki from https://github.com/nakafaai/floki and follow docs/agent-quickstart.md and AGENTS.md. Run each proof below in order and report exact commands with observed local output after each step.

## 1. Toolchain and workspace
Use Blood 0.0.30 with its matching standard library. For macOS arm64 use Apple Clang 17 or newer. Other non-Windows arm64 targets require upstream Clang 18 or newer. Clone nakafaai/floki, then run `blood pkg fetch` and `blood --frozen check`.

## 2. Build the CLI
Run `blood --frozen --read-only-store build floki_cli.main --dev -o floki`. On Windows, pass `-o floki.exe` and run `.\floki.exe` in the next steps.

## 3. MCP inspection
Start `./floki daemon --stdio examples/room.json --name lab --read-only`. Query the room over MCP and report the live cameras and entities returned.

## 4. Procedural shot audit
Run `./floki station-audit` on the procedural Kestrel shot. Confirm that the separation ticks and camera checks pass.

## 5. GPU physics and render
Ask for my explicit device permission before running hardware commands unless I already granted it. If this host has no supported GPU, stop here and report CPU-only evidence.
- On Windows D3D12, run `./floki torture run E01 d3d12 --enable-hardware 0`.
- On Apple silicon Metal, run `./floki torture run E01 metal --enable-hardware default`.
- Run `./floki render examples/room.json opening.png --part 0 --shot wide --time-ns 0` and report the device adapter, output path, and frame verification.

Ground every claim in fresh local output. State clearly when any hardware proof is skipped on this host.
```

### Run the checks yourself

Install [Blood 0.0.30](https://github.com/anomalyco/blood/releases/tag/v0.0.30) and the matching standard library. The first test runs on the CPU and checks when two solar wings separate from an orbiting station.

```sh
git clone https://github.com/nakafaai/floki.git
cd floki
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store test pkg/cli/first_shot_tests.blood --engine native
```

Build the [CLI](pkg/cli/README.md) to inspect a two-camera room. On Windows, use `-o floki.exe` and run `.\floki.exe`.

```sh
blood --frozen --read-only-store build floki_cli.main --dev -o floki
./floki probe examples/room.json
./floki catalog examples/room.json
./floki scout examples/room.json 0 wide
```

### Author a shot in Blood

[Write your first shot](docs/production-guide.md#author-a-shot-in-blood) or [build a room](pkg/graph/README.md#build-a-room) with `floki_graph.world.build_room`. Inspect the result with `floki_graph.world.audit`.

## Examples

| Project | Try it |
| --- | --- |
| [Tide Tower](docs/tide-tower.md) | Raise the drawbridge with a second player and replay both inputs. |
| [Kestrel](docs/station.md) | Audit an orbital fracture from two cameras. |
| [After Rain](docs/after-rain.md) | Compare a forest clearing in widescreen and portrait. |
| [Helio](docs/helio.md) | Export geometry, volumes, images and a stereo mix on the CPU. |
| [Spindrift](docs/spindrift.md) | Follow spray and foam over a submerged sill. |
| [Cinder](docs/cinder.md) | Track sparks from a splitting log through a firebox. |
| [Patina](docs/patina.md) | Slow down a raindrop striking a brass compass. |

See the [film transcripts and recording credits](docs/showcase.md) and [production guide](docs/production-guide.md) for scene inputs and capture commands.

## Capabilities

| Area | Packages and guides |
| --- | --- |
| Simulation | [Rigid bodies](pkg/rigid/README.md), [deformation](pkg/deformable/README.md), [vehicles](pkg/vehicle/README.md), [terrain and water](pkg/terrain/README.md) |
| Animation | [Rigs](pkg/rig/README.md), [cameras](pkg/cinema/README.md), [vector drawing](pkg/ink/README.md), [hair and cloth](docs/production-guide.md#keep-contact-stable-when-the-camera-moves) |
| Rendering | [GPU execution](pkg/gpu/README.md), [lighting and visibility](pkg/render/README.md), [film development](docs/film-studies.md) |
| Sound and delivery | [Audio](pkg/audio/README.md), [interchange](pkg/interop/README.md), [MOV files](docs/mux.md) |
| Tools | [Companion](pkg/companion/README.md), [agent sessions](docs/agent-session.md), [verification](pkg/verify/README.md) |

### Agent workflow

Open the sample room in a read-only [MCP session](docs/agent-session.md).

```sh
./floki daemon --stdio examples/room.json --name lab --read-only
```

The local [Companion](pkg/companion/README.md) keeps scene edits, applied revisions and displayed frames separate. Keep it on private loopback. The upstream Blood cryptography and TLS packages are pre-alpha and unaudited.

## Platforms

| Host | Toolchain | GPU backends |
| --- | --- | --- |
| Windows x64 | Clang, MSVC Build Tools, Windows SDK | [Direct3D 12 and DXR](docs/dxr-query.md), [Vulkan](pkg/cli/README.md#prepare-and-audit-an-offline-compute-program) |
| Apple silicon | Xcode Command Line Tools, macOS SDK | [Metal and VideoToolbox](docs/apple-probe.md) |
| Linux x86-64 | Blood and native toolchain | [CPU checks and offline planning](.github/workflows/ci.yml) |

### GPU backends

Hardware commands require explicit opt-in. See the [device guide](pkg/cli/README.md#render-on-a-supported-device) for supported render paths and the [backend matrix](docs/production-guide.md#gpu-backends) for individual probes.

## Architecture

The [workspace](workspace.blood) lists 50 packages in dependency order. The [DAG check](pkg/cli/dag.blood) verifies 213 direct dependency grants and runs 19 negative controls. The [source policy](docs/source-boundary.md) pins 59 reviewed files, including every workspace manifest, the lock, the shader builder and the standalone Metal client.

The [scene graph](pkg/graph/README.md) feeds simulation, rendering and audio.

### Film and color

The [film contract](pkg/film/README.md) defines the show-neutral film specification, schedule, and plan digest for the film pipeline in [ADR 0005](docs/adr/0005-film-pipeline.md) and [ADR 0008](docs/adr/0008-film-runtime-show-boundary.md); the pure Blood cinema core is specified in [ADR 0006](docs/adr/0006-cinema-core-pure-blood.md). The [film direction package](pkg/film_show/README.md) owns `FilmPlan`, `FilmShow`, `FilmParams` and exact shutter clocks. The [film host runtime](pkg/film_host/README.md) owns the generic one-binary runtime (`Painter` and DXR capture, offline reports and the film binary CLI), and the [Direct3D session](pkg/film_gpu/README.md) executes compiled scenes and dispatches 3D visibility on Windows. On Apple silicon, a standalone Git client can call [floki_film_metal.render](pkg/film_metal/README.md) for one exposure or use a [linear take](pkg/film_metal/README.md#render-a-take) to reuse the device and reflected pipelines across exposures. Use `floki film new DIR` to create a Blood project, then lock and fetch its packages. On Windows, `floki film check DIR` and `floki film build DIR` check the external show before provisioning the CLI's pinned native SDK in a temporary workspace. The published executable runs without an SDK checkout. See the [film build requirements](pkg/cli/README.md#scaffold-check-and-build-a-blood-film-project) for the complete sequence. Device commands require explicit `--enable-hardware INDEX`; `--deliver` encodes and muxes a verified render directory on Windows x64 NVENC hardware into a new delivery directory, and `--verify --deliver DIR` verifies it offline.

The CPU-only timeline commands `floki edit inspect`, `floki edit check`, `floki edit frame` and `floki edit roundtrip` validate canonical edit lists, map timeline frames to source segments and verify canonical JSON round trips without media decode, file writing or a device. The [color foundation](pkg/color/README.md) supplies linear RGB/XYZ conversion, chromatic adaptation, calibrated AgX and ACES fitted views, sRGB/Rec.709/PQ/HLG transfer curves, OKLCH gamut compression, strict color configuration parsing and transform evaluation, pure `.cube` and `.spi1d` text codecs, and deterministic 1D/3D LUT lattice baking for that core, and the [denoise reference](pkg/denoise/README.md) provides AOV-guided temporal and spatial CPU denoise with deterministic history keys. The CPU-only `floki color views`, `floki color inspect`, `floki color config-check FILE`, `floki color lut-check FILE` and `floki color bake OUTPUT.cube --space SPACE --view VIEW` commands report the built-in views and capabilities, validate configuration and LUT text, and bake a deterministic 3D view LUT without a device.

### Games

[Create a game](pkg/cli/README.md#plan-run-replay-and-package-a-game-scaffold) with `floki game new DIR`. The starter separates the title's Blood rules from the executable. The [title package](pkg/title/README.md) defines levels, actions, recordings and bundle verification. The [player](pkg/player/README.md) runs those rules at 240 simulation ticks per second of game time, with terminal input or scripted actions.

Use the [host API](pkg/player/README.md#drive-a-host) to advance a batch of ticks and read a validated picture, HUD and stereo PCM interval. To inspect the built starter, run `floki game agent DIR`, then send `frame`, `step_frame 1 1` and `quit` on separate lines. The first request leaves time unchanged. The second moves the marker and returns the next 200 audio sample frames. The [desktop workflow](.github/workflows/full.yml) compares these outputs and the replay trace with the extracted executable running without a toolchain.

Build a [portable agent](pkg/player/README.md#run-a-portable-agent) with `floki game build DIR --target wasm32-wasip1 --opt z`. A WASI Preview 1 runtime can run `out-wasi/game.wasm` over standard streams without a filesystem grant. The desktop executable stays in `out/`.

Embed the same player in an ARM64 app with [the native session interface](pkg/player/README.md#embed-a-native-session). The `android-arm64` target builds a shared library. The `ios-arm64` and `ios-sim-arm64` targets build separate static archives for iPhone and the ARM64 iOS Simulator. The app supplies input, display and sound.

Inspect a verified desktop build with `floki game view DIR --inspect` without opening a graphics or audio device. On Windows, `floki game play DIR --window --audio` builds and launches the player in one command. Use `floki game play DIR --probe-av` to check the same project's picture and sound together in a hidden window with silent output. The [viewer](pkg/cli/README.md#inspect-or-display-a-verified-player) documents the device measurements.

Use a trusted project for `game check`, `game plan`, `game build` and play. The CLI invokes Blood with locked dependencies. The build receipt records separate digests for the modules, dependency lock, compiler image, compiler version output and executable. Rebuild after changing source or dependencies. The [full workflow](.github/workflows/full.yml) checks, lints and tests the generated game project before exporting the desktop player.

Before creating game state, the player checks each [resource](pkg/title/README.md#supply-resources-before-play) against the title's content bindings and rejects missing prerequisites or cycles. It decodes and cooks every bound world. `game play` starts a text session. `game run` records actions and a state digest after each tick. `game replay` checks each digest and reports the first divergent tick. These commands exercise simulation without opening a display or audio device.

The [host library](pkg/host/README.md) provides scene, HUD and audio services. The [game CLI](pkg/cli/README.md#plan-run-replay-and-package-a-game-scaffold) also imports and cooks assets, verifies staged bundles and compares reference frames. Its job queue accepts only offline operations that need no child process.

Use [game agent](pkg/cli/README.md#drive-the-player-from-an-agent) to inspect a verified build, submit actions and record a reproducible session over standard input. [Desktop packaging](pkg/cli/README.md#package-a-desktop-build) with `--store itch` produces a deterministic `game.zip` with relative paths and executable permissions. The CLI reopens the ZIP and validates each file against the staged bundle. Upload and store installation are separate steps.

The [desktop export checks](.github/workflows/full.yml) build a native starter on Linux x64 and macOS arm64. Each runner extracts the ZIP, launches the executable with an empty tool search path and compares its agent output, actions and replay trace with the original session. These checks cover terminal play. They do not exercise graphics, audio hardware, Apple notarization or store delivery.

[Production pipeline](docs/production-guide.md#end-to-end-production-pipeline) · [Package map](docs/production-guide.md#workspace-dependency-graph) · [Companion design](docs/adr/0003-live-companion-viewport.md)

### Development

The [standalone Metal client](pkg/film_metal/README.md#verify-a-standalone-client) checks Git access to the typed renderer and tests exact HD pixels across three exposures on an authorized Apple silicon device. The [workspace validation job](.github/workflows/full.yml) creates a standalone film from the candidate Git commit. It resolves the complete dependency graph and runs the generated direction tests without a device. Native rendering requires its own platform checks.

To inspect a set, run `./floki plan --example gate.html` or `./floki plan examples/room.json room.html` with the built CLI. Open the new file in a browser. The [measured plan guide](docs/scene-plan.md) explains how to inspect a face, compare elevations and trace an obstruction.

Read [AGENTS.md](AGENTS.md) and follow the [build and verification steps](docs/production-guide.md#development). Use [the source checks](pkg/cli/README.md#source-standards) to review file size, folder layout and test visibility. The fast [CI workflow](.github/workflows/ci.yml) gates pull requests, merge groups and `main` pushes; the [full workflow](.github/workflows/full.yml) runs deep rewrite, validation and release test jobs on pull requests, `main` pushes, releases, the nightly schedule and manual dispatches. The full workflow checks the checkout before the type-checked rewrite passes so `leading-dot` reuses the synchronized store, and runs the native release suite in four parallel shards partitioned from the workspace test list with every selected test covered exactly once. On release, schedule and manual events without a push base commit, the full workflow resolves its comparison base to the parent of the checked-out commit. See the [code of conduct](CODE_OF_CONDUCT.md) and [security policy](.github/SECURITY.md).

## License

Dual-licensed under [MIT](LICENSE-MIT) or [Apache-2.0](LICENSE-APACHE).
