<h1 align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/floki-dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="docs/assets/floki-light.svg">
    <img alt="Floki" src="docs/assets/floki-light.svg" width="320">
  </picture>
</h1>

<p align="center">
  <a href="https://github.com/nakafaai/floki/releases/tag/v0.2.0"><img alt="Floki v0.2.0" src="https://img.shields.io/badge/Floki-v0.2.0-black"></a>
  <a href="https://github.com/anomalyco/blood/releases/tag/v0.0.26"><img alt="Blood 0.0.26" src="https://img.shields.io/badge/Blood-0.0.26-black"></a>
  <a href="docs/source-boundary.md"><img alt="100% Pure Blood" src="https://img.shields.io/badge/100%25_Pure_Blood-black"></a>
  <a href="#platforms"><img alt="macOS, Linux and Windows" src="https://img.shields.io/badge/macOS_%C2%B7_Linux_%C2%B7_Windows-black"></a>
  <a href="#license"><img alt="MIT or Apache-2.0" src="https://img.shields.io/badge/MIT_%2F_Apache--2.0-black"></a>
</p>

<p align="center"><strong>Agent-native procedural 3D, simulation, GPU rendering, and recorded sound in <a href="https://github.com/anomalyco/blood">Blood</a>.</strong></p>

<p align="center">
  <a href="#showcase">Showcase</a>&nbsp;·&nbsp;<a href="#get-started">Get started</a>&nbsp;·&nbsp;<a href="#examples">Examples</a>&nbsp;·&nbsp;<a href="#capabilities">Capabilities</a>&nbsp;·&nbsp;<a href="#platforms">Platforms</a>&nbsp;·&nbsp;<a href="#architecture">Architecture</a>
</p>

## Showcase

<p align="center">
  <a href="docs/showcase.md#emulsion-rescue"><img src="docs/assets/floki-signal.webp" width="800" alt="A lighthouse beam sweeps over the towline between two boats in heavy swells."></a><br>
  <strong>Emulsion Rescue</strong> · Follow the searchlight across the swell · <a href="https://github.com/nakafaai/floki/releases/download/v0.2.0/floki-signal-4k.mp4">4K + sound</a>
</p>

### Physics

<table>
  <tr>
    <td align="center" valign="top" width="33%">
      <img src="docs/assets/physics/cloth-tear.webp" width="260" alt="A red and gold weave splits along the seam as the clamps pull apart."><br>
      <strong>Cloth tear</strong>
    </td>
    <td align="center" valign="top" width="33%">
      <img src="docs/assets/physics/studio-press.webp" width="260" alt="A steel die presses a tall amber sample flat. It expands sideways, then springs upright."><br>
      <strong>Studio Press</strong>
    </td>
    <td align="center" valign="top" width="33%">
      <img src="docs/assets/physics/ocean-bow.webp" width="260" alt="The bow of a twin-hulled boat pitches into a swell and throws up spray."><br>
      <strong>Bow wave</strong>
    </td>
  </tr>
  <tr>
    <td align="center" valign="top" width="33%">
      <img src="docs/assets/physics/vehicle-brake.webp" width="260" alt="A wheel slides under hard braking as the steel skid throws sparks behind it."><br>
      <strong>Wheel lock</strong>
    </td>
    <td align="center" valign="top" width="33%">
      <img src="docs/assets/physics/rigid-break.webp" width="260" alt="A falling load breaks a stone span and scatters chips onto the floor."><br>
      <strong>Span fracture</strong>
    </td>
    <td align="center" valign="top" width="33%">
      <img src="docs/assets/physics/spray-fan.webp" width="260" alt="A bright fan of water hits the catch plate and scatters into beads."><br>
      <strong>Spray impact</strong>
    </td>
  </tr>
</table>

[How the six studies work](docs/showcase.md#physics-studies) · [Capture a chapter](pkg/cli/README.md#capture-a-physics-preview) · [Original press film in 4K with sound](https://github.com/nakafaai/floki/releases/download/v0.2.0/floki-press-4k.mp4)

### Ink Harbor

<p align="center">
  <a href="docs/showcase.md#ink-harbor"><img src="docs/assets/floki-warden.webp" width="800" alt="A masked courier in a red scarf ducks beneath a swinging block beside a painted winch."></a><br>
  Two dodges for every turn of the winch · <a href="https://github.com/nakafaai/floki/releases/download/v0.2.0/floki-warden-4k.mp4">4K + sound</a>
</p>

- **One clock for picture and sound.** A 240 Hz simulation shares its timeline with the camera and 48 kHz stereo mix.
- **Reproducible shots.** Replay a decision from its seed, inspect the camera at a cut and compare the resulting frames.
- **Native rendering.** Develop an exposure on the GPU with motion blur, focus and a choice of film stock.
- **Agent editing.** Change a scene through the CLI or MCP and replay the edit from the session journal.

## Get started

Install [Blood 0.0.26](https://github.com/anomalyco/blood/releases/tag/v0.0.26) and the matching standard library. The first test runs on the CPU and checks when two solar wings separate from an orbiting station.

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

The [scene graph](pkg/graph/README.md) feeds simulation, rendering and audio. The [workspace](workspace.blood) lists the packages in dependency order. The [source policy](docs/source-boundary.md) checks the boundary between Blood code and native devices.

[Production pipeline](docs/production-guide.md#end-to-end-production-pipeline) · [Package map](docs/production-guide.md#workspace-dependency-graph) · [Companion design](docs/adr/0003-live-companion-viewport.md)

### Development

Read [AGENTS.md](AGENTS.md) and follow the [build and verification steps](docs/production-guide.md#development). See the [code of conduct](CODE_OF_CONDUCT.md) and [security policy](.github/SECURITY.md).

## License

Dual-licensed under [MIT](LICENSE-MIT) or [Apache-2.0](LICENSE-APACHE).
