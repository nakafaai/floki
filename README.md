# Floki

Floki is an open-source scene and animation engine for programmable filmmaking. Describe a world in JSON, inspect a shot, simulate motion and render two views of the same performance. The current renderer produces stylized frames. The vNext roadmap extends the engine to cinema, visual effects and interactive games.

## Quickstart

Install [Blood 0.0.25](https://github.com/anomalyco/blood/releases/tag/v0.0.25) with its matching standard library. The native adapters require a C23-capable compiler. On Windows, install the Windows SDK, MSVC C++ Build Tools, Clang and `lld-link`. Run these commands from the workspace root. On Windows, use `-o floki.exe` and invoke `.\floki.exe`.

```sh
blood pkg fetch
blood --frozen build floki_cli.main --dev -o floki
./floki probe examples/room.json
```

The [calibration studio](examples/room.json) needs no GPU for inspection. The probe evaluates both cameras at the start of each shot and prints this result.

```json
{"abi":1,"sets":1,"parts":1,"shots":2}
```

List the shots, inspect the opening of `wide`, then write a USDA layer and check the round trip.

```sh
./floki catalog examples/room.json
./floki scout examples/room.json 0 wide
./floki export-usda examples/room.json calibration.usda
```

The two-second example places a sync cue at sample 18,000 and cuts from `wide` to `detail` at one second. The [distribution record](docs/provenance.md) identifies the original scene, block study and gray steps. Verify all three against their recipes with `blood test pkg/cli/provenance_tests.blood`. The studio also exercises rejection under the current editorial preflight. See the [CLI guide](pkg/cli/README.md) for the expected failure, media checks, output profiles and exit codes.

## Available on main

| Area | Implementation and boundaries |
| --- | --- |
| [Core](pkg/core/README.md) and [math](pkg/math/README.md) | Deterministic clocks, seeds, right-handed geometry and signed distances. World and native driver ABI 1 use the [original scalar layout](pkg/core/ffi.blood). The [frame v2 codec](pkg/core/frame_v2.blood) reads v1 records and preserves 64-bit frame numbers and explicit views. Lossy downgrades fail. |
| [Graph](pkg/graph) and [physics](pkg/physics) | Manifest evaluation, [procedural geometry and layered stages](pkg/graph/README.md), half-open shots and fixed-step simulation. The [world solver](pkg/physics/world_solver.blood) handles wind, rain, smoke, fire and fluid. The [directive preflight](pkg/physics/README.md) rejects cloth, hair, contact and fracture in manifests before playback. Wind alone activates simulation. |
| [Rig](pkg/rig), [cinema](pkg/cinema) and [audio](pkg/audio) | Skeletal poses, facial motion, [versioned viseme import](pkg/cli/README.md#migrate-a-mouth-pose), paired cameras, cue timing, 48 kHz mixing and WAV output. |
| [GPU](pkg/gpu) and [render](pkg/render) | Scene assembly, stylized shading, ink, lighting and readback. The [offline shader tools](pkg/cli/README.md#prepare-and-audit-an-offline-compute-program) generate and inspect compute programs independently of the active drivers. Windows has a D3D12 backend and an optional [Vulkan ray-query backend](pkg/gpu/vulkan/README.md). macOS has a Metal backend. Encoder adapters exist for NVENC and VideoToolbox. [Windows diagnostics](pkg/cli/README.md#inspect-a-windows-device) test Vulkan and DXGI capabilities on request. |
| [Interchange](pkg/interop) | Format-specific codecs for USDA, EXR, PNG, glTF and BVH. The USDA round trip covers Floki's authored profile. |
| [Verification](pkg/verify) and [CLI](pkg/cli) | Room, pose, framing and media checks, JSON reports, shot inspection, scene export and device jobs. Only the CLI has filesystem, standard I/O and environment capabilities in the [workspace](workspace.blood). |

### Render a frame

On supported hardware, use D3D12 on Windows or Metal on macOS by default. Vulkan requires its own driver build on Windows.

```sh
./floki render examples/room.json opening.png --part 0 --shot wide --time-ns 0
./floki storyboard examples/room.json cuts
./floki bench examples/room.json --aspect vertical --iterations 3
```

`bench` checks repeated readbacks of one prepared frame. To compare machines, record the commit, scene, view, backend, device and driver. Measure full video production separately, including simulation, encoding and storage.

## Floki vNext roadmap

**The source goal is 100% Blood.** The current tree still includes C, Objective-C, shader sources and a TypeScript shader build tool. Native adapters remain in use while their replacements undergo compatibility and device testing. The twelve packages share one [pinned toolchain and dependency lock](package.lock). The [source and ABI inventory](docs/source-boundary.md) lists the remaining adapter boundaries and their removal tests.

| Stage | Planned work and acceptance |
| --- | --- |
| W0 and W1 | Freeze compatibility and provenance rules. Check timing, media identity, solver dispatch and native ABI probes. |
| W2 and W3 | Build a typed procedural stage, shader compiler, sparse volumes, rig and simulation workflows, linear compositing and an agent API. |
| W4 and W5 | Integrate physically based and stylized rendering, transport, fluids, asset baking, a game runtime and a fracture demonstration. |
| W6 through W8 | Verify character and water shots, packaged PC gameplay and a Roblox Studio asset bridge. Check multi-machine replay, distribution rights, migration and recovery before release. |

A platform target stays on the roadmap until it has a working implementation and a reproducible test on that platform. Roblox owns the hosted game runtime.

## Development

See the [contributor guide](AGENTS.md) for package boundaries and device checks. Build the CLI as shown above. Blood 0.0.25 uses `--frozen` to require locked, cached dependencies. `blood --frozen check` still synchronizes the store with the checkout. Use `--read-only-store` for subsequent commands on the accepted snapshot. Repeat the check after any source edit.

The [dependency audit](pkg/cli/dag.blood) checks package folders, manifests, capability grants and the compiler map. CI prints the modules in each cycle before invoking the validator. The [source inventory](pkg/cli/source_audit.blood) checks the committed tree. Run both from the repository root.

```sh
blood --frozen check
blood --frozen --read-only-store map --deps --limit 100000 --json > map.json
./floki check-dag map.json
git ls-tree -r --full-tree HEAD > tree.txt
./floki audit-source tree.txt
blood --frozen --read-only-store lint
blood --frozen --read-only-store test
```

Set `BLOOD_NO_VERDICT_CACHE=1` for fresh test verdicts. The [Linux workflow](.github/workflows/ci.yml) verifies the archive checksum, compiler version and store vintage. On toolchain changes it previews bundled migrations from the base revision. For a patch with no rewrite rules it verifies the empty API diff. Separate passes scan the source tree for obsolete namespace syntax and missing visibility markers. It reads `blood lint --json` using `schema_version` 1 and the `findings` array.

Full Windows and macOS suites also select device tests. Run them on compatible hardware. Use `blood --frozen test pkg/core` for a focused CPU check.

Update the relevant guides in the same pull request when changing a package, command, ABI, backend, build tool or verification procedure. The [guide check](pkg/cli/README.md#keep-guides-aligned-with-code) enforces coverage in CI. Include how to reproduce the result and which platforms were exercised. Keep machine-specific configuration and generated reports outside the repository.

## License

Floki is available under [MIT](LICENSE-MIT) or [Apache-2.0](LICENSE-APACHE). Preserve third-party notices, including the [NVENC header notice](pkg/gpu/win/floki_nvenc_abi.h).
