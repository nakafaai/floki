<div align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/floki-dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="docs/assets/floki-light.svg">
    <img alt="Floki" src="docs/assets/floki-light.svg" width="320">
  </picture>

  <p><strong>Build games and films in Pure <a href="https://github.com/anomalyco/blood">Blood</a> with GPU physics, rendering, and audio.</strong></p>

  <p>
    <a href="#showcase">Showcase</a> · <a href="#build-a-game">Games</a> · <a href="#make-a-film">Films</a> · <a href="#get-started">Get started</a> · <a href="#capabilities">Capabilities</a> · <a href="#platforms">Platforms</a> · <a href="#architecture">Architecture</a>
  </p>
</div>

Floki is a game and film engine written entirely in [Blood](https://github.com/anomalyco/blood). Write interactive worlds, animated shorts, or feature-length films in one codebase, preview and edit them live with coding agents, and compile the result into a single native executable.

## Showcase

Watch the courier duck under the winch in [Ink Harbor](docs/showcase.md#ink-harbor) ([4K MP4 with sound](https://github.com/nakafaai/floki/releases/download/v0.2.0/floki-warden-4k.mp4)) or follow a searchlight across the swell in [Emulsion Rescue](docs/showcase.md#emulsion-rescue) ([4K MP4 with sound](https://github.com/nakafaai/floki/releases/download/v0.2.0/floki-signal-4k.mp4)).

- **Games and films in one engine.** Physics, cameras, rendering, and sound stay locked to one deterministic timeline, so every replay and frame matches bit for bit.
- **Pure Blood end to end.** Native GPU rendering and compute run straight from Blood without C, Objective-C, or external runtime bloat.
- **One native binary.** Compile your game or film into a standalone executable for desktop, or build portable game targets for web and mobile.
- **Built for coding agents.** Inspect scenes, make live edits, and replay changes through the CLI, MCP, and a local Live Companion preview.

## Build a game

Create a standalone game project, edit the rules and presentation in Blood, and build or play it from the terminal:

```sh
floki game new starter
cd starter
blood pkg lock
blood pkg fetch
floki game check .
floki game build .
floki game play .
```

Play in the terminal or open a native window with sound and the Clay-powered Pause/Settings HUD (`floki game play . --window --audio`) across Windows (D3D12), macOS (Metal 3 TBDR), and Linux (Vulkan 1.4), drive frames from a coding agent (`floki game agent .`), verify deterministic replays (`floki game run` and `floki game replay`), cook `.fpak`/`.fanim`/`.ffont` assets, and package slim standalone desktop (`floki_runtime`), WebGPU/WASI, Android, or iOS builds. See the [game CLI guide](pkg/cli/README.md#plan-run-replay-and-package-a-game-scaffold), [standalone runtime guide](pkg/runtime/README.md), and [title guide](pkg/title/README.md).

## Make a film

Create a standalone film project, write scenes, cameras, and sound in Blood, and compile one film binary:

```sh
floki film new starter
cd starter
blood pkg lock
blood pkg fetch
floki film check .
floki film build .
out/film.exe --lint
```

Inspect layouts and look parameters on any CPU (`out/film --lint` on macOS and Linux), render stills and frame sequences on supported GPUs, verify completed renders offline, deliver MOV masters, and convert approved AVC/HEVC masters into fast-start MP4 (`floki film remux`). See the [film CLI guide](pkg/cli/README.md#scaffold-check-and-build-a-blood-film-project), [film runtime guide](pkg/film_host/README.md), and [Apple Metal guide](pkg/film_metal/README.md).

## Get started

### Start with a coding agent

Paste this prompt into Codex, Claude Code, Antigravity, or OpenCode to set up Floki, connect the read-only MCP server, and run local CPU and GPU checks. See [docs/agent-quickstart.md](docs/agent-quickstart.md) for the full walkthrough.

```text
Bootstrap Floki from https://github.com/nakafaai/floki and follow docs/agent-quickstart.md and AGENTS.md. Run each check below in order and report exact commands with observed local output.

1. Use Blood 0.0.30 with its matching standard library, clone nakafaai/floki, and run `blood pkg fetch` then `blood --frozen check`.
2. Build the CLI with `blood --frozen --read-only-store build floki_cli.main --dev -o floki` (use `-o floki.exe` on Windows).
3. Start `./floki daemon --stdio builtin:calibration-studio --name lab --read-only`, query the scene over MCP, and report its cameras and entities.
4. Run `./floki station-audit` and confirm the separation ticks and camera checks pass.
5. Ask for my device permission before running hardware commands unless already granted. If approved, run `./floki torture run E01 d3d12 --enable-hardware 0` on Windows D3D12 or `./floki torture run E01 metal --enable-hardware default` on Apple silicon Metal, plus `./floki render builtin:calibration-studio opening.png --part 0 --shot wide --time-ns 0`. Report the adapter, output path, and verification result, or state clearly when hardware checks are skipped.
```

### Run the checks yourself

Install [Blood 0.0.30](https://github.com/anomalyco/blood/releases/tag/v0.0.30) and its matching standard library, then check the workspace and run the first CPU shot test:

```sh
git clone https://github.com/nakafaai/floki.git
cd floki
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store test pkg/cli/first_shot_tests.blood --engine native
```

Build the [CLI](pkg/cli/README.md) (use `-o floki.exe` and `.\floki.exe` on Windows) to inspect the sample room:

```sh
blood --frozen --read-only-store build floki_cli.main --dev -o floki
./floki probe builtin:calibration-studio
./floki catalog builtin:calibration-studio
./floki scout builtin:calibration-studio 0 wide
```

### Author a shot in Blood

Follow [Write your first shot](docs/production-guide.md#author-a-shot-in-blood) or [build a room](pkg/graph/README.md#build-a-room) directly in Blood.

## Examples

| Project | What it demonstrates |
| --- | --- |
| [Kestrel](docs/station.md) | Two-camera orbital fracture audited on the CPU. |
| [After Rain](docs/after-rain.md) | Forest clearing framed for both widescreen and portrait. |
| [Helio](docs/helio.md) | Offline CPU export of meshes, volumes, EXR plates, PNGs, and stereo audio. |
| [Spindrift](docs/spindrift.md) | Breaking wave, spray, and refracted sunlight over a rock sill. |
| [Cinder](docs/cinder.md) | Splitting log, embers, and rising smoke inside a firebox. |
| [Patina](docs/patina.md) | Slow-motion raindrop striking a brass ship's compass. |

See [docs/showcase.md](docs/showcase.md) for transcripts and credits, and [docs/production-guide.md](docs/production-guide.md) for capture commands.

## Capabilities

| Area | Guides |
| --- | --- |
| Games | [Titles](pkg/title/README.md), [player](pkg/player/README.md), [standalone runtime](pkg/runtime/README.md), [gameplay](pkg/game/README.md), [narrative](pkg/narrative/README.md), [HUD (Clay zero-alloc layout, MSDF/MTSDF fonts, standard menus)](pkg/hud/README.md), [2D](pkg/engine2d/README.md), [AI and nav](pkg/ai_nav/README.md), [netcode](pkg/netcode/README.md), [scripting](pkg/scripting/README.md), [Steam](pkg/steam/README.md), [XR](pkg/xr/README.md) |
| Cinema and color | [Film contract](pkg/film/README.md), [show interface](pkg/film_show/README.md), [film host](pkg/film_host/README.md), [cameras and edits](pkg/cinema/README.md), [color and LUTs](pkg/color/README.md), [denoise](pkg/denoise/README.md) |
| Physics and worlds | [Simulation bus](pkg/sim_core/README.md), [rigid bodies](pkg/rigid/README.md), [cloth and soft bodies](pkg/deformable/README.md), [liquids and fire](pkg/continuum/README.md), [vehicles](pkg/vehicle/README.md), [terrain](pkg/terrain/README.md), [VFX](pkg/vfx/README.md), [scene graph](pkg/graph/README.md), [rigs (`.fanim` skeletal animation, motion matching, FABRIK)](pkg/rig/README.md), [ink](pkg/ink/README.md) |
| Rendering and media | [GPU backends (Metal 3 TBDR, Vulkan 1.4, D3D12/DXR)](pkg/gpu/README.md), [render pipeline](pkg/render/README.md), [audio (48 kHz mastering, QOA spatial mixer)](pkg/audio/README.md), [interchange and containers](pkg/interop/README.md), [MOV and MP4](docs/mux.md), [multi-platform export](pkg/mobile_web/README.md) |
| Agents and verification | [Live Companion](pkg/companion/README.md), [MCP sessions](docs/agent-session.md), [verification](pkg/verify/README.md), [CLI](pkg/cli/README.md) |

## Platforms

- **Windows:** Direct3D 12 (`DxWorldPresenter`), DXR, Vulkan 1.4, NVENC, zero-DLL slim standalone shipping (`floki_runtime`), and native desktop game playback with WASAPI audio and Pause/Settings HUD ([Windows guide](docs/dxr-query.md), [game viewer](pkg/cli/README.md#plan-run-replay-and-package-a-game-scaffold)).
- **Apple silicon:** Metal 3 TBDR (`AppleWorldPresenter`), VideoToolbox, AudioToolbox, native Metal film host capture/delivery, and standalone Metal film takes ([Apple guide](docs/apple-probe.md), [film host guide](pkg/film_host/README.md), [Metal film guide](pkg/film_metal/README.md)).
- **Linux:** Vulkan 1.4 (`VkWorldPresenter` via POSIX `dlopen`), live desktop window/input/audio host, CPU verification, and desktop game builds ([CI workflow](.github/workflows/ci.yml)).
- **Web, mobile, and consoles:** Portable WASI + WebGPU resident PBR over the canonical `FLKW` binary wire (`S3DC`/`S3DF` with Reverse-Z PCF shadows and linearized AgX/ACES post-FX), Android (GLES 3.0) and iOS (Metal 3) resident PBR hosts bound to the 6-export native game bridge (`floki_game_open`, `floki_game_bindings`, `floki_game_catalog`, `floki_game_step`, `floki_game_frame`, `floki_game_close`), and NDA-clean console HAL adapters ([export guide](pkg/mobile_web/README.md)).

Hardware execution requires explicit `--enable-hardware` opt-in. See the [backend matrix](docs/production-guide.md#gpu-backends) and [device guide](pkg/cli/README.md#render-on-a-supported-device).

## Architecture

Floki is organized as a strict acyclic Blood workspace where core engine libraries stay free of host I/O and platform drivers live at the edges.

- [Canonical 6-layer, 50-package architecture](ARCHITECTURE.md) (227 direct grants, machine-checked by `floki check-arch`)
- [Production pipeline and package map](docs/production-guide.md#workspace-dependency-graph)
- [Source boundary and Pure Blood inventory](docs/source-boundary.md)
- [Architecture decisions](docs/adr/0002-unified-game-cinema-companion.md) ([Companion](docs/adr/0003-live-companion-viewport.md) · [Film pipeline](docs/adr/0005-film-pipeline.md) · [Cinema core](docs/adr/0006-cinema-core-pure-blood.md) · [Game pipeline](docs/adr/0007-game-pipeline.md) · [Film show boundary](docs/adr/0008-film-runtime-show-boundary.md))
- [Measured benchmarks](docs/benchmarks.md) · [Current limits](docs/limits.md)

### Development

Read [AGENTS.md](AGENTS.md) and follow the [build and verification steps](docs/production-guide.md#development). Inspect a dressed set in a browser with `./floki plan --example gate.html` ([scene plans](docs/scene-plan.md)), verify architecture parity with `./floki check-arch` ([ARCHITECTURE.md](ARCHITECTURE.md)), enforce zero-finding strict lint (`allow: []`, `lexicon: true`, explicit `affine` GPU/session handles in [blood-lint.json](blood-lint.json), and CI `.count == 0` in [.github/workflows/ci.yml](.github/workflows/ci.yml) and [.github/workflows/full.yml](.github/workflows/full.yml)) with `blood --frozen --read-only-store lint --json`, check module standards with [`floki check-standards`](pkg/cli/README.md#source-standards), validate guide coverage and Markdown/Mermaid syntax with [`floki check-docs` and `floki check-docs --all`](pkg/cli/README.md#keep-guides-aligned-with-code), and review the [code of conduct](CODE_OF_CONDUCT.md) and [security policy](.github/SECURITY.md).

## License

Dual-licensed under [MIT](LICENSE-MIT) or [Apache-2.0](LICENSE-APACHE).
