# Floki

Floki is an open-source engine for procedural filmmaking. Write a shot entirely in **[Blood](https://github.com/anomalyco/blood)**. Generate geometry, bind materials, advance a simulation at 240 Hz and sample the same performance through two cameras. Keep the scene recipe, its seed and its tests together.

**Release status** · The photorealistic film demo is pending. The public launch requires a GPU-rendered sequence with moving water, fire and smoke, physically based lighting and materials, and consistent motion across cuts. We still need to verify the simulation, render and decoded video on the target hardware.

Explore [After Rain](docs/after-rain.md), a ten-second forest study written in Blood. Follow the keeper's steps through water, the fuel in a burning wick and the light a glowing fungus casts on the keeper's face. Run `./floki rain-audit` after building the CLI to inspect the numbers behind both camera views.

## Author a shot in Blood

In this [executable example](pkg/cli/light_plate_tests.blood), a procedural solid becomes a light source. Start with geometry in metres.

```blood
let zero = floki_math.vec3(0.0, 0.0, 0.0)
let id = floki_graph.GraphId.named("source")
let mesh = floki_graph.box_mesh(id, floki_world.Geometry {
    id: "box", kind: "box", material: "lamp", texture: "plain",
    grime: 0.0, stain: 0.0, wear: 0.0, center: zero, rotation_deg: zero,
    size: floki_math.vec3(2.0, 2.0, 2.0),
})?
```

The example binds the lamp to its mesh, passes the geometry through GLB, traces a camera tile on the CPU and reads the resulting EXR back into the compositor. The center pixel preserves linear RGB `(8, 2, 0.5)` before grading. Run the test below, then try a different emitter color and update the expected center pixel.

| Build in Blood | Inspect or exchange |
| --- | --- |
| [Construct and edit geometry](pkg/graph/README.md) with stable point and face IDs | [GLB](pkg/interop/README.md#export-an-edited-polygon-mesh-to-glb) carries the mesh. [USDA](docs/interop.md#usda-text-layers) carries supported layer data. |
| [Step liquid, textiles and gas together](pkg/physics/README.md#commit-a-shared-room-tick) | [OpenVDB](docs/interop.md#openvdb) carries sparse fields. Keep solver checkpoints for replay. |
| [Light and trace a scene](pkg/render/README.md#cpu-materials-and-light-transport) | [OpenEXR](pkg/interop/README.md#openexr) carries linear plates and integer IDs into [compositing](docs/compositing.md). |
| [Plan jobs and edit a session](docs/agent-session.md) | The [CLI](pkg/cli/README.md) accepts JSON manifests for supported world fields. Agents use MCP over standard input and output. |

## Quickstart

Install [Blood 0.0.25](https://github.com/anomalyco/blood/releases/tag/v0.0.25) with its matching standard library. The native adapters require a C23-capable compiler. On Windows, install the Windows SDK, MSVC C++ Build Tools, Clang and `lld-link`. Run these commands from the workspace root. On Windows, use `-o floki.exe` and invoke `.\floki.exe`.

```sh
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store test pkg/cli/light_plate_tests.blood pkg/physics/room_effects_tests.blood
blood --frozen --read-only-store build floki_cli.main --dev -o floki
```

The first test follows the light through the pipeline. The [second](pkg/physics/room_effects_tests.blood) checks a shared simulation tick, rollback and replay. Both run on the CPU.

### Inspect a serialized scene

```sh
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

The two-second example places a sync cue at sample 18,000 and cuts from `wide` to `detail` at one second. The [distribution record](docs/provenance.md) identifies the original scene, block study and gray steps. Verify all three against their recipes with `blood test pkg/cli/provenance_tests.blood`. The example deliberately fails the default cue quota and the framing check. The neutral profile drops the quota and still checks framing. See the [CLI guide](pkg/cli/README.md) for the expected failure, media checks, output profiles and exit codes.

### Edit a lens over MCP

```sh
./floki daemon --stdio examples/room.json --name lab --state lab.session
```

Start with a fresh journal and send the [seven JSON lines](docs/helio.md#replay-the-agent-edit) on standard input. Save the original 35 mm lens, set it to 50 mm and restore it. The restored world has the original digest at revision 2. The [session guide](docs/agent-session.md) also shows how to do this through the CLI.

## Available on main

| Area | Implementation and boundaries |
| --- | --- |
| [Core](pkg/core/README.md) and [math](pkg/math/README.md) | Deterministic clocks, seeds, right-handed geometry and signed distances. World and native driver ABI 1 use the [original scalar layout](pkg/core/ffi.blood). The [frame v2 codec](pkg/core/frame_v2.blood) reads v1 records and preserves 64-bit frame numbers and explicit views. Lossy downgrades fail. |
| [Graph](pkg/graph) and [physics](pkg/physics) | [Layered geometry](pkg/graph/README.md), fixed steps, [liquid](docs/fluid.md), [combustion](docs/volumes.md), cloth, hair and [joint release](pkg/physics/README.md#release-welded-bodies-at-240-hz). [Kestrel](docs/station.md) checks two cameras, a breaking joint and the timing of the contact sound. [Tide Tower](docs/tide-tower.md) adds a fixed-step game loop, page streaming, replay and a first-person scene. Use the Blood APIs for explicit bindings. The [manifest preflight](pkg/physics/README.md) rejects unbound cloth, hair, contact and fracture directives. |
| [Rig](pkg/rig), [cinema](pkg/cinema) and [audio](pkg/audio) | Skeletal poses, facial motion, [versioned viseme import](pkg/cli/README.md#migrate-a-mouth-pose), paired cameras, [editing](pkg/cinema/README.md#edit-and-conform), [plate tracking](pkg/cinema/README.md#track-a-plate), [text animation](pkg/cinema/README.md#animate-text), cue timing, 48 kHz mixing and WAV output. |
| [GPU](pkg/gpu) and [render](pkg/render) | The CPU reference supports [indirect light, fire, water, skin and hair](docs/indirect.md), [ray tracing](pkg/render/README.md#cpu-materials-and-light-transport) and [rasterization](pkg/render/README.md#scene-v2-reference). It can also [bake asset maps and mesh levels](pkg/render/README.md#bake-an-asset-cell). The device renderer produces stylized frames. The [offline shader tools](pkg/cli/README.md#prepare-and-audit-an-offline-compute-program) generate and inspect compute programs independently of the active drivers. Windows has a D3D12 backend and an optional [Vulkan ray-query backend](pkg/gpu/vulkan/README.md). macOS has a Metal backend and a separate [inline query diagnostic](docs/metal-query.md). Encoder adapters exist for NVENC and VideoToolbox. The separate [paired NVENC API](docs/nvenc.md) has CPU callback coverage for H.264 and HEVC. It still needs a device run and independent decode. [Windows diagnostics](pkg/cli/README.md#inspect-a-windows-device) test Vulkan and DXGI capabilities on request. The [Apple diagnostic](docs/apple-probe.md) checks Metal transfer and a separate H.264 sample. |
| [Interchange](pkg/interop) | Format-specific codecs for [USDA, sparse OpenVDB, GLB and EXR](pkg/interop/README.md), PNG, glTF and BVH. The USDA round trip covers Floki's authored profile. |
| [Verification](pkg/verify) and [CLI](pkg/cli) | Room, pose, framing and media checks, JSON reports, shot inspection, scene export, device jobs and [MCP sessions](docs/agent-session.md). Only the CLI has filesystem, standard I/O and environment capabilities in the [workspace](workspace.blood). |

### Render a stylized frame on a device

On supported hardware, use D3D12 on Windows or Metal on macOS by default. Vulkan requires its own driver build on Windows.

```sh
./floki render examples/room.json opening.png --part 0 --shot wide --time-ns 0
./floki storyboard examples/room.json cuts
./floki bench examples/room.json --aspect vertical --iterations 3
```

`bench` checks repeated readbacks of one prepared frame. To compare machines, record the commit, scene, view, backend, device and driver. Measure full video production separately, including simulation, encoding and storage.

For a deterministic CPU regression, reproduce the [Helio run](docs/helio.md). Its stylized previews exercise geometry exchange, joint release and two camera gates. They use a static density field.

## Device and release work

The twelve packages share one [toolchain and dependency lock](package.lock). The standalone [Vulkan build program](scripts/compile_slang.blood) runs SDK tools outside the runtime packages. C, Objective-C and shader files remain at the device boundary. The [source and ABI inventory](docs/source-boundary.md) lists the reviewed files, their roles and the checks required to retire them.

Procedural authoring is pure Blood. The source tree still includes twelve native and shader files. Replacing them requires hardware comparisons for the rendered pixels, hit identities, resource lifetimes and decoded output.

The CPU reference supports a subset of OpenPBR, bounded path tracing, FLIP liquid, combustion and textile simulation. GPU parity, film validation, packaged PC gameplay and a live Roblox Studio asset bridge remain separate milestones. Roblox owns the hosted game runtime.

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
blood --frozen --read-only-store test pkg/core
```

Set `BLOOD_NO_VERDICT_CACHE=1` for fresh test verdicts. The [Linux workflow](.github/workflows/ci.yml) verifies the archive checksum, compiler version and store vintage. On toolchain changes it previews bundled migrations from the base revision. For a patch with no rewrite rules it verifies the empty API diff. Separate passes scan the source tree for obsolete namespace syntax and missing visibility markers. It reads `blood lint --json` using `schema_version` 1 and the `findings` array.

The last command selects core tests on the CPU. The full `blood --frozen --read-only-store test` suite can select device tests on Windows and macOS. Run it only on a machine reserved for hardware checks.

Update the relevant guides in the same pull request when changing a package, command, ABI, backend, build tool or verification procedure. The [guide check](pkg/cli/README.md#keep-guides-aligned-with-code) enforces coverage in CI. Include how to reproduce the result and which platforms were exercised. Keep machine-specific configuration and generated reports outside the repository.

## License

Floki is available under [MIT](LICENSE-MIT) or [Apache-2.0](LICENSE-APACHE). Preserve third-party notices, including the [NVENC header notice](pkg/gpu/win/floki_nvenc_abi.h).
