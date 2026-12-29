<h1 align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/floki-dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="docs/assets/floki-light.svg">
    <img alt="Floki" src="docs/assets/floki-light.svg" width="320">
  </picture>
</h1>

<p align="center"><strong>Agent-native procedural 3D, simulation, GPU rendering, and recorded sound in <a href="https://github.com/anomalyco/blood">Blood</a>.</strong></p>

<p align="center">
  <a href="https://studio.nakafa.com">Website</a>&nbsp;·&nbsp;<a href="#get-started">Get&nbsp;started</a>&nbsp;·&nbsp;<a href="#examples">Examples</a>&nbsp;·&nbsp;<a href="#agent-workflow">Agent&nbsp;workflow</a>&nbsp;·&nbsp;<a href="#gpu-backends">GPU&nbsp;backends</a>&nbsp;·&nbsp;<a href="#architecture">Architecture</a>
</p>

Floki runs on [Blood 0.0.25](https://github.com/anomalyco/blood/releases/tag/v0.0.25). A single deterministic timeline pairs a 240 Hz simulation clock with exact rational frame rates and 48 kHz stereo audio, so multiple cameras, CPU checks, GPU renderers, and audio mixes agree on every cut and contact.

Author scenes directly in Blood, or inspect and edit serialized worlds through the CLI and stdio MCP server. The repository holds 1,260 Blood files across 13 workspace packages and 12 native adapter and shader files at the [device boundary](docs/source-boundary.md).

## Get started

Install [Blood 0.0.25](https://github.com/anomalyco/blood/releases/tag/v0.0.25) with its matching standard library and check the [platform requirements](#platforms). Clone the repository, fetch the locked dependencies, and run the Kestrel CPU test.

```sh
git clone https://github.com/nakafaai/floki.git
cd floki
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store test pkg/cli/first_shot_tests.blood --engine native
```

Expect one passing test. It simulates eight seconds of orbital flight and verifies the instant two solar wings break free. Once the dependencies are cached, the test needs no scene file, GPU, or network access.

To inspect scenes and run offline audits on the CPU, build the [CLI](pkg/cli/README.md) once. On Windows, use `-o floki.exe` and run `.\floki.exe` in PowerShell.

```sh
blood --frozen --read-only-store build floki_cli.main --dev -o floki
./floki station-audit
./floki rain-audit
./floki probe examples/room.json
./floki catalog examples/room.json
./floki scout examples/room.json 0 wide
```

These commands print structured JSON reports without opening a graphics device. For offline image, mesh, volume, and WAV output on the CPU, run `./floki helio out-helio` (see [Helio](docs/helio.md)).

## Author a shot in Blood

In [Kestrel](docs/station.md), a wide survey camera follows the station while a close camera tracks one socket. The cut falls at four seconds. Both cameras and the two contact pickups must agree on when the wings separate.

Here is the complete [first shot test](pkg/cli/first_shot_tests.blood).

```blood
namespace floki_cli

test "two wings break on the first sample of the cut" {
    let take = StationTake.solve(StationConfig { branch: .Release, seed: 4197 })?
    let cut = take.exposure(120)?
    assert cut.tick == 960 && cut.audio.first_sample == 192000
    assert cut.lens(.Survey).time == cut.lens(.Joint).time

    let hits = take.contacts()?
    assert hits.len() == 2
    for hit in hits {
        assert hit.event.sample_idx == cut.audio.first_sample
    }
}
```

At 30 frames per second, frame 120 starts at simulation tick 960 and stereo sample 192,000. Change `.Release` to `.Hold` and the expected contact count to `0`, then re-run `blood --frozen test pkg/cli/first_shot_tests.blood --engine native`. The camera cut stays in place while the metal contacts drop to zero.

For a procedural shot built from geometry through compositing, see the [light plate test](pkg/cli/light_plate_tests.blood). It creates a 2 m box, binds an emissive material, round-trips the mesh through GLB, traces it on the CPU, writes a mixed-precision OpenEXR, and recovers linear RGB `(8, 2, 0.5)` at the center pixel. JSON world files are an interchange format for [supported scene fields](pkg/cli/README.md).

## Examples

### Five-second film studies

Three five-second shots share the [DXR film camera and DirectCompute development pipeline](docs/film-studies.md) at 30 frames per second (150 frames, 240,000 stereo pairs at 48 kHz) and mix verified CC0 [field recordings](docs/field-recordings.md).

| Study | Subject and physics | Event frame | Stereo pair |
| --- | --- | ---: | ---: |
| [Spindrift](docs/spindrift.md) | Shallow-water wave crossing a rock sill, breaking lip, ballistic spray, foam transport, and refracted sunlight on sand. | 60 | 96,000 |
| [Cinder](docs/cinder.md) | Pressurized wood split in a brick firebox, buoyant reactive gas plume, cooling carbon sparks, and glowing clinker. | 66 | 105,600 |
| [Patina](docs/patina.md) | Roof drop striking a brass ship's compass with slow-motion rim spreading, ejected beads, and editable finish parameters. | 75 | 120,000 |

Planning, audio mixing, and receipt verification run offline on any host. Frame rendering requires an authorized Windows x64 DXR adapter.

```sh
./floki study spindrift plan
./floki study patina plan 1280 64
./floki study cinder sound TAKES OUT_DIR
```

### Scenes, audits, and interactive world

| Example | Scope | How to run |
| --- | --- | --- |
| [Kestrel](docs/station.md) | Eight-second two-camera orbital fracture with 1,440 visibility samples across 240 frames, conserved momentum checks, and 240 dry stereo blocks. | `./floki station-audit` |
| [After Rain](docs/after-rain.md) | Ten-second dusk clearing take across 43:30 and 9:16 gates sharing 2,400 simulation ticks, 480,000 stereo pairs, and paired light checks. | `./floki rain-audit` |
| [Rainlight](docs/rainlight.md) | Eight-second macro lamp and pool on Windows DXR paired with 15 pinned CC0 [field and acoustic instrument recordings](docs/rainlight-credits.md). | `./floki rainlight sound RECORDINGS OUT_DIR` |
| [Tide Tower](docs/tide-tower.md) | Deterministic 60 Hz drawbridge simulation (240 Hz physics, save v2, cooperative reconciliation) with a [Windows D3D11/WASAPI desktop host](pkg/desktop/README.md) and [offline Steam packaging checks](docs/steam.md). | `blood --frozen --read-only-store test pkg/graph pkg/render/tide_view_tests.blood` |
| [Helio](docs/helio.md) | Self-contained CPU regression writing GLB snapshots, USDA and OpenVDB volume, mixed-precision EXR plates, composited PNGs, 24-bit WAV, and a SHA-256 manifest. | `./floki helio out-helio` |
| [Calibration room](examples/room.json) | Serialized two-shot room for [CPU inspection](pkg/cli/README.md#inspect-a-scene-without-a-gpu) and agent sessions; fails default cue quota and framing gates by design. Tracked in [asset provenance](docs/provenance.md). | `./floki probe examples/room.json` |

## Agent workflow

Floki exposes scenes to coding agents and external editors through one-shot CLI commands (`floki session`) and a warm stdio MCP server (`floki daemon --stdio`). Both modes run in-process on a validated world and never spawn subprocesses, open network sockets, or allocate a GPU.

The MCP server handles newline-delimited JSON-RPC under both tested protocol profiles: [2026-07-28](https://modelcontextprotocol.io/specification/2026-07-28/server/discover) (`server/discover`, `tools/list`, `tools/call`) and [2025-11-25](https://modelcontextprotocol.io/specification/2025-11-25/basic/lifecycle) (`initialize`, `notifications/initialized`, `tools/call`).

Connect in read-only mode to inspect a scene while blocking all mutations:

```sh
./floki daemon --stdio examples/room.json --name lab --read-only
```

For reversible edits, attach a private journal with `--state`:

```sh
./floki daemon --stdio examples/room.json --name lab --state lab.session
```

Write tools (`floki_edit`, `floki_script`, `floki_snapshot_save`, `floki_snapshot_restore`) require the current `expectedRev` and a unique `opId` for optimistic concurrency and idempotent retries. Edits accept structured field paths or a bounded Psychoscript subset covering exposure, camera lens, and light energy. The [seven-message MCP replay](docs/helio.md#replay-the-agent-edit) saves snapshot `base` at revision 0, changes `/parts/0/shots/0/camera/focal_mm` from 35 mm to 50 mm at revision 1, and restores `base` at revision 2 back to 35 mm with the original world digest. Reopening the journal with `--read-only` returns 35 mm on queries and rejects edit attempts while leaving `examples/room.json` untouched on disk. See [agent sessions](docs/agent-session.md) for the full tool catalog, journal recovery, and Blood planner API.

Give a coding agent this prompt from a clean checkout:

```text
Read AGENTS.md. Confirm Blood 0.0.25 and the workspace lock. Fetch the
locked packages and run the first shot test in the README on the CPU.
Build the CLI. Inspect examples/room.json with probe and catalog.
Tell me the shot names and where the camera changes. Leave the source
and the scene untouched. Do not start a GPU job or contact a game service.
```

## GPU backends

Shader generation, reflection auditing, scene packing, and CPU tests run offline without a graphics device. Hardware execution requires explicit opt-in (`--enable-hardware`) on a supported adapter.

| Backend | Platform | Capabilities and guides |
| --- | --- | --- |
| Direct3D 12, DXR, DirectCompute, and NVENC | Windows x64 | [DXR inline ray queries](docs/dxr-query.md), linear [film camera and DirectCompute development](docs/film-studies.md), [resident DirectCompute chains](docs/direct-compute.md) (FLIP, Pyro, skinning, baking), [DXGI/NVENC probes](docs/windows-probe.md), [paired H.264/HEVC NVENC encoding](docs/nvenc.md), and the [D3D11 desktop player](pkg/desktop/README.md). |
| Vulkan 1.4 compute and ray queries | Windows x64 | [Offline Slang-to-SPIR-V build plans](pkg/cli/README.md#prepare-and-audit-an-offline-compute-program), [resident Vulkan compute chains](docs/vulkan-compute.md), [inline ray queries](docs/vulkan-query.md), [Vulkan v1 frame preparation](docs/vulkan-frame.md), [loader diagnostics](docs/vulkan-probe.md), and the [standalone Vulkan RT library](pkg/gpu/vulkan/README.md). |
| Apple Metal 3 and VideoToolbox | macOS on Apple silicon | [Metal 3 and VideoToolbox diagnostics](docs/apple-probe.md), [Metal inline ray queries](docs/metal-query.md), [paired H.264/HEVC VideoToolbox encoding](docs/videotoolbox.md) (shared BGRA IOSurface or NV12 upload), and the [opt-in Blood Metal v1 renderer](pkg/gpu/README.md#render-a-v1-scene-on-apple-silicon). |

For single-frame rendering, storyboards, and device benchmarking through the CLI, see the [device guide](pkg/cli/README.md#render-on-a-supported-device). Supporting pipeline guides cover [paired MOV muxing](docs/mux.md), [two-camera frame sharding](docs/shards.md), [ABBA benchmark review](docs/benchmark.md), and the offline [Roblox asset forge and Studio bridge](docs/roblox-bridge.md).

## Recorded sound

The five-second film studies, Rainlight, and Tide Tower mix verified CC0 location recordings, Foley, and acoustic instrument takes at 48 kHz; no third-party audio is bundled in Git. Each prepared float32 cut is verified by byte length and SHA-256 before mixing to 24-bit WAV output, with premaster stems and -14 LUFS masters for the film studies and Rainlight.

| Production | Sources and verification | Credits and pins |
| --- | --- | --- |
| Spindrift, Cinder, and Patina | 14 CC0 Freesound recordings and 15 pinned cuts (240,000 stereo pairs per 5 s study). | [Field recordings](docs/field-recordings.md) |
| Rainlight | 15 CC0 field recordings and VSCO 2 Community Edition acoustic takes (384,000 stereo pairs). | [Rainlight recording credits](docs/rainlight-credits.md) |
| Tide Tower | 12 CC0 Freesound cuts for [offline 180 s CPU export](pkg/cli/README.md#export-recorded-sound) and [optional Windows WASAPI playback](pkg/desktop/README.md#enable-local-sound). | [Tide Tower recording credits](docs/tide-recordings.md) |

Kestrel, After Rain, and Helio generate procedural CPU Foley directly in code so their offline verification commands require no external audio pack.

## Architecture

The [workspace](workspace.blood) organizes 13 Blood packages in strict acyclic dependency order, with four external Blood 0.0.25 packages pinned in [package.lock](package.lock) (`abi`, `timeline`, `color`, and test-only `verify`). One simulation clock feeds multiple cameras and the audio mixer, and each layer has its own CPU tests.

| Packages | Responsibility |
| --- | --- |
| [core](pkg/core/README.md), [math](pkg/math/README.md) | Repeatable seeds, exact rational frame-to-tick and frame-to-sample clocks, scalar FFI layouts, and double-precision right-handed cameras. |
| [graph](pkg/graph/README.md), [physics](pkg/physics/README.md) | Procedural solids, scene stages, ECS world streaming, and 240 Hz solvers for [liquid](docs/fluid.md), [combustion](docs/volumes.md), cloth, strands, and breakable joints. |
| [rig](pkg/rig/README.md), [cinema](pkg/cinema/README.md), [audio](pkg/audio/README.md) | Articulated morphology, facial actions, viseme migration, dual-gate edits (43:30 and 9:16), [compositing](docs/compositing.md), and 48 kHz mixing with BS.1770-4 metering. |
| [gpu](pkg/gpu/README.md), [render](pkg/render/README.md) | Typed shader IR, Slang/HLSL/MSL emission, DXR/Vulkan/Metal/DirectCompute/NVENC/VideoToolbox hosts, [CPU indirect light transport](docs/indirect.md), material baking, and film and game scene builders. |
| [interop](pkg/interop/README.md) | Supported profiles of [USDA, OpenVDB, GLB, OpenEXR, PNG](docs/interop.md), and [MOV muxing](docs/mux.md). |
| [verify](pkg/verify/README.md), [cli](pkg/cli/README.md) | Framing, motion, audio, [asset provenance](docs/provenance.md), [ABBA review](docs/benchmark.md), MCP sessions, and workspace audits. |
| [desktop](pkg/desktop/README.md) | Standalone Windows D3D11 and WASAPI application host for interactive Tide Tower play, offscreen capture, and timed route runs. |

Every native adapter and shader file (`C`, `Objective-C`, `HLSL`, and `Slang`), package manifest, and build script is pinned by Git blob in [source_audit.blood](pkg/cli/source_audit.blood) and documented at the [device boundary](docs/source-boundary.md).

## Platforms

| Host | Build requirements | Scope |
| --- | --- | --- |
| Linux x86-64 | Blood 0.0.25, its native toolchain, and matching standard library | [Linux CI](.github/workflows/ci.yml) builds the CLI and runs CPU tests, linting, DAG validation, source audits, and guide checks on Ubuntu 24.04. Platform-specific device tests are skipped. |
| Windows x64 | Clang with C23 support, `lld-link`, MSVC C++ Build Tools, and Windows SDK | CPU tests, CLI, and Tide Tower desktop player. Opt-in device paths cover D3D12/DXR, DirectCompute, optional [Vulkan](pkg/gpu/vulkan/README.md), and [NVENC](docs/nvenc.md). |
| macOS on Apple silicon | Blood arm64, Xcode Command Line Tools, and macOS SDK | CPU tests and CLI. [Metal](docs/apple-probe.md), [inline ray queries](docs/metal-query.md), and [VideoToolbox](docs/videotoolbox.md) require separate device runs on an authorized Mac. |

Roblox hosts its own game runtime; the [Studio bridge](docs/roblox-bridge.md) prepares assets and requests offline.

## Development

Read [AGENTS.md](AGENTS.md) before changing code or guides. Blood 0.0.25 uses `--frozen` to enforce locked, cached dependencies. `blood --frozen check` synchronizes the store with the checkout. Pass `--read-only-store` on subsequent commands against that snapshot and repeat `check` after any edit.

The [lint configuration](blood-lint.json) enables the Blood lexicon. The [clock property tests](pkg/verify/clock_properties_tests.blood) exercise rational frame and sample boundaries with Blood's test-only `verify` package.

The [dependency audit](pkg/cli/dag.blood) verifies package folders, manifests, capability grants, and the full compiler dependency graph. The [source audit](pkg/cli/source_audit.blood) checks every committed file against pinned manifests, artwork, and native adapter blobs. Run the local workspace checks from the repository root:

```sh
blood --frozen check
blood --frozen --read-only-store build floki_cli.main --dev -o floki
blood --frozen --read-only-store map --deps --limit 100000 --json > map.json
./floki check-dag map.json
git ls-tree -r --full-tree HEAD > tree.txt
./floki audit-source tree.txt
blood --frozen --read-only-store lint
blood --frozen --read-only-store test pkg/core
```

Set `BLOOD_NO_VERDICT_CACHE=1` for fresh test verdicts. The last command targets CPU tests in `pkg/core`. Running the full `blood --frozen --read-only-store test` suite on Windows or macOS selects hardware tests, so reserve full runs for machines configured for device checks.

The [Linux workflow](.github/workflows/ci.yml) verifies the Blood archive checksum, store vintage, source conventions (`namespace-semicolon`, `explicit-visibility`), standalone shader builder, DAG, committed source tree, guide coverage, lint findings (`schema_version` 1), and CPU test suite.

Update matching guides in the same pull request whenever changing a package, command, ABI, backend, build tool, or verification step. CI enforces coverage through [check-docs](pkg/cli/README.md#keep-guides-aligned-with-code). Keep machine-specific paths and generated reports outside Git.

See the [code of conduct](CODE_OF_CONDUCT.md) and [security policy](.github/SECURITY.md).

## License

Choose [MIT](LICENSE-MIT) or [Apache-2.0](LICENSE-APACHE) (`MIT OR Apache-2.0`). Preserve third-party notices, including the [NVENC header notice](pkg/gpu/win/floki_nvenc_abi.h).
