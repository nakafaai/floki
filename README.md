<h1 align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/assets/floki-dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="docs/assets/floki-light.svg">
    <img alt="Floki" src="docs/assets/floki-light.svg" width="320">
  </picture>
</h1>

<p align="center"><strong>Build procedural films and game worlds in <a href="https://github.com/anomalyco/blood">Blood</a>.</strong></p>

<p align="center">
  <a href="https://studio.nakafa.com">Website</a>&nbsp;·&nbsp;<a href="#get-started">Get&nbsp;started</a> ·
  <a href="#architecture">Architecture</a>&nbsp;·&nbsp;<a href="#examples">Examples</a>
</p>

<!-- Hero film. Replace this note with the approved MP4 only after a complete decode and picture and sound review. -->
> [!NOTE]
> **Pre-release.** You can run the [scene checks](#examples) on a CPU today. The short film will appear here after we decode the full GPU render, review the water, fire and sound, and get final approval from the project owner.

## Get started

Install [Blood 0.0.25](https://github.com/anomalyco/blood/releases/tag/v0.0.25) and its matching standard library. Check the [platform requirements](#platforms), then clone the repository and run the CPU test.

```sh
git clone https://github.com/nakafaai/floki.git
cd floki
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store test pkg/cli/first_shot_tests.blood --engine native
```

Expect one passing test. It simulates eight seconds of flight and checks the instant two solar wings break free. Once the dependencies are cached, the test needs no scene file, GPU or network service.

## Author a shot in Blood

In [Kestrel](docs/station.md), a wide camera follows the station and a close camera watches one joint. At four seconds the shot changes. Both cameras and the two contact microphones must agree on when the wings separate.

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

At 30 frames per second, frame 120 starts at simulation tick 960 and stereo sample 192,000. Try changing `.Release` to `.Hold` and the expected count to zero. Run `blood --frozen test pkg/cli/first_shot_tests.blood --engine native` again. The camera cut stays in place and the metal contacts disappear.

For a shot built from scratch, follow the [light plate](pkg/cli/light_plate_tests.blood). It constructs a box in metres, assigns an emitter, sends the mesh through GLB and recovers linear RGB `(8, 2, 0.5)` from a rendered EXR pixel. Scene construction is pure Blood. JSON is an interchange format for [supported world fields](pkg/cli/README.md).

## Examples

Build the [command line tool](pkg/cli/README.md) once. On Windows, use `-o floki.exe` and run `.\floki.exe` in PowerShell.

```sh
blood --frozen check
blood --frozen --read-only-store build floki_cli.main --dev -o floki
./floki station-audit
./floki rain-audit
./floki probe examples/room.json
```

| Example | What to look for |
| --- | --- |
| [Kestrel](docs/station.md) | `station-audit` checks 1,440 visibility samples across 240 frames and compares each block of sound with the full stereo track. |
| [After Rain](docs/after-rain.md) | `rain-audit` follows six footsteps through a pool, a burning wick and the light cast by a fungus. Both cameras share 2,400 simulation ticks and 480,000 samples per channel. |
| [Rainlight](docs/rainlight.md) | Trace water and fire through a macro lens on Windows DXR. Mix [field recordings and acoustic instruments](docs/rainlight-credits.md) against the eight-second camera edit. |
| [Calibration room](examples/room.json) | `probe` reports one set, one part and two shots. The room deliberately fails the default cue quota and framing checks. [Inspect the diagnostics](pkg/cli/README.md#inspect-a-scene-without-a-gpu). |
| [Tide Tower](docs/tide-tower.md) | Drive a drawbridge, stream a world and replay a save. Each 60 Hz game tick advances four physics steps. The [host](pkg/desktop/README.md) supplies the window, controls and display. |

The audit commands print numerical reports. For image files, run the [Helio CPU regression](docs/helio.md). The [device guide](pkg/cli/README.md#render-on-a-supported-device) covers stylized frames, storyboards and benchmarking on supported hardware.

## Set up an agent

Give a coding agent this prompt from a clean checkout.

```text
Read AGENTS.md. Confirm Blood 0.0.25 and the workspace lock. Fetch the
locked packages and run the first shot test in the README on the CPU.
Build the CLI. Inspect examples/room.json with probe and catalog.
Tell me the shot names and where the camera changes. Leave the source
and the scene untouched. Do not start a GPU job or contact a game service.
```

For an editor or agent that speaks MCP, connect over standard input and output in read-only mode.

```sh
./floki daemon --stdio examples/room.json --name lab --read-only
```

To try an edit, start a separate [journaled session](docs/agent-session.md). The [seven-message example](docs/helio.md#replay-the-agent-edit) changes a 35 mm lens to 50 mm and restores the original scene at revision 2.

## Architecture

The [workspace](workspace.blood) contains thirteen packages. A single simulation feeds both cameras and the audio mixer. Each stage has its own tests.

| Stage | What you can do |
| --- | --- |
| [Core](pkg/core/README.md) and [math](pkg/math/README.md) | Keep repeatable seeds, convert frame boundaries to sample positions and project points in a right-handed coordinate system. |
| [Graph](pkg/graph/README.md) and [physics](pkg/physics/README.md) | Extrude and cut solids, stream game objects and step [liquid](docs/fluid.md), [combustion](docs/volumes.md), cloth and breakable joints at 240 Hz. |
| [Rig](pkg/rig/README.md), [cinema](pkg/cinema/README.md) and [audio](pkg/audio/README.md) | Pose characters, time speech, cut between lenses, [composite plates](docs/compositing.md) and mix at 48 kHz. |
| [GPU](pkg/gpu/README.md) and [render](pkg/render/README.md) | Trace [indirect light](docs/indirect.md) on the CPU, bake material maps and inspect generated shader programs offline. |
| [Interchange](pkg/interop/README.md) | Read and write supported profiles of [USDA, OpenVDB, GLB and OpenEXR](docs/interop.md). |
| [Verify](pkg/verify/README.md) and [CLI](pkg/cli/README.md) | Check motion, framing, sound and [asset provenance](docs/provenance.md). Compare [recorded runs](docs/benchmark.md) and replay edits. |

## Platforms

| Host | Build requirements | Scope |
| --- | --- | --- |
| Linux x86-64 | Blood 0.0.25, its native toolchain and a matching standard library | [Linux CI](.github/workflows/ci.yml) builds the CLI and runs CPU tests on Ubuntu 24.04. Platform-specific tests are skipped. |
| Windows x64 | Clang with C23 support, `lld-link`, MSVC C++ Build Tools and the Windows SDK | CPU tests and CLI. Device paths include D3D12, optional [Vulkan](pkg/gpu/vulkan/README.md) and [NVENC](docs/nvenc.md). |
| macOS on Apple silicon | Blood arm64, Xcode Command Line Tools and the macOS SDK | [Metal](docs/apple-probe.md) and [VideoToolbox](docs/videotoolbox.md) require separate device checks. |

Twelve native and shader files remain at the [device boundary](docs/source-boundary.md). Photorealistic GPU output, paired hardware encoding, packaged PC gameplay and live Roblox Studio sync each require their own validation. Roblox hosts its game runtime.

## Development

See the [contributor guide](AGENTS.md) for package boundaries and device checks. Build the CLI as shown above. Blood 0.0.25 uses `--frozen` to require locked, cached dependencies. `blood --frozen check` still synchronizes the store with the checkout. Use `--read-only-store` for subsequent commands on the accepted snapshot. Repeat the check after any source edit.

The [lint configuration](blood-lint.json) enables the Blood lexicon. The [clock tests](pkg/verify/clock_properties_tests.blood) use Blood's `verify` package to compare frame and sample boundaries across rate changes. This dependency is available only in tests.

CI repeats the [offline package preflight](docs/candidate.md) against the committed listing. Its software bill of materials covers the staged files, workspace packages, device adapters and locked dependencies. The twelve remaining native files keep internal acceptance on hold.

The [dependency audit](pkg/cli/dag.blood) checks package folders, manifests, capability grants and the compiler map. CI prints the modules in each cycle before invoking the validator. The [source inventory](pkg/cli/source_audit.blood) checks the committed tree. Run both from the repository root.

```sh
blood --frozen check
blood --frozen --read-only-store map --deps --limit 100000 --json > map.json
./floki check-dag map.json
git ls-tree -r --full-tree HEAD > tree.txt
./floki audit-source tree.txt
blood --frozen --read-only-store lint
blood --frozen --read-only-store test pkg/core
```

Set `BLOOD_NO_VERDICT_CACHE=1` for fresh test verdicts. The [Linux workflow](.github/workflows/ci.yml) verifies the archive checksum, compiler version and store vintage. On toolchain changes it previews bundled migrations from the base revision. For a patch with no rewrite rules it verifies the empty API diff. Separate passes scan the source tree for obsolete namespace syntax and missing visibility markers. It reads `blood lint --json` using `schema_version` 1 and the `findings` array.

The last command selects core tests on the CPU. The full `blood --frozen --read-only-store test` suite can select device tests on Windows and macOS. Run it only on a machine reserved for hardware checks.

Update the relevant guides in the same pull request when changing a package, command, ABI, backend, build tool or verification procedure. The [guide check](pkg/cli/README.md#keep-guides-aligned-with-code) enforces coverage in CI. Include how to reproduce the result and which platforms were exercised. Keep machine-specific configuration and generated reports outside the repository.

See the [code of conduct](CODE_OF_CONDUCT.md) and [security reporting instructions](.github/SECURITY.md).

## License

Choose [MIT](LICENSE-MIT) or [Apache-2.0](LICENSE-APACHE) (`MIT OR Apache-2.0`). Preserve third-party notices, including the [NVENC header notice](pkg/gpu/win/floki_nvenc_abi.h).
