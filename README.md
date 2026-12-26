# floki

**floki** is a general-purpose physics animation engine that turns 3D scenes into hand-painted 2D frames using non-photorealistic rendering (NPR). A JSON manifest describes the sets, performances, camera moves and lighting. Both cameras sample the same simulation, so reframing a shot for portrait keeps the motion and timing intact.

The engine logic across all 12 runtime packages is 100% [Blood 0.0.23](https://github.com/anomalyco/blood/releases/tag/v0.0.23). Native GPU bindings and shaders handle device-specific work.

## Quickstart

Install Blood with its matching standard library and Clang 16 or newer. The native GPU bindings require a compiler that accepts `-std=c23`. Windows builds also need `lld-link`, the MSVC C++ Build Tools and the Windows SDK.

Run these commands from the workspace root. On Windows, use `-o floki.exe` and invoke `.\floki.exe`.

```sh
blood pkg fetch
blood build floki_cli.main --dev -o floki
./floki probe examples/room.json
```

The [sample gallery](examples/room.json) needs no GPU for inspection. The probe checks the rooms and evaluates both cameras at the start of each shot. Expect this JSON result.

```json
{"abi":1,"sets":1,"parts":1,"shots":2}
```

List the available shots, inspect the opening of `wide` in part zero, then export a stage and check its round trip.

```sh
./floki catalog examples/room.json
./floki scout examples/room.json 0 wide
./floki export-usda examples/room.json gallery.usda
```

For a stricter preflight, run `./floki verify examples/room.json`. **This example intentionally exits with status 1.** It contains one tension cue where the verifier requires at least four per part. Inspect the JSON report for `tension.quota` and framing failures. For your own scenes, pass `--png FRAME.png` or `--pcm MIX.f32le` to check decoded media as well.

### Render and measure

On Windows, the default backend is `d3d12`. On macOS, it is `metal`. To select `--backend vulkan` on Windows, [build the Vulkan driver](pkg/gpu/vulkan/README.md) and place its DLL beside the executable or set `FLOKI_VK_DLL` to its absolute path.

```sh
./floki render examples/room.json opening.png --part 0 --shot wide --time-ns 0
./floki storyboard examples/room.json cuts
./floki bench examples/room.json --aspect vertical --iterations 3
```

`render` writes one PNG. Times are nanoseconds from the start of the selected part. `storyboard` writes the opening frame of every shot in both views. Select `--aspect imax` (3870x2700) or `--aspect vertical` (1080x1920) to limit output to one view.

`bench` repeats a prepared frame and rejects differing readbacks. Each `submit_readback_ns` sample covers GPU submission through completed readback. Device setup, scene preparation, image verification, compression and disk I/O fall outside that interval.

See the [CLI reference](pkg/cli/README.md) for flags and media requirements. Commands return `0` on success, `1` for failed checks, invalid input, unavailable devices or I/O errors, and `2` for incorrect usage.

## Architecture

The [workspace](workspace.blood) forms a strict directed acyclic graph (DAG). The table follows dependency order. Only the CLI has runtime filesystem, environment and standard I/O permissions.

| Package | Responsibility |
| --- | --- |
| [pkg/core](pkg/core) | [`ABI_VERSION = 1`](pkg/core/core.blood), deterministic clocks, seeds, style parameters and [scalar GPU layouts](pkg/core/ffi.blood) |
| [pkg/math](pkg/math) | Right-handed geometry in metres, Y up, camera projection and signed distance functions |
| [pkg/graph](pkg/graph) | World manifests, procedural rooms and half-open shot intervals |
| [pkg/physics](pkg/physics) | 240 Hz simulation, fluids, heat, weather, cloth, hair, contact and fracture |
| [pkg/rig](pkg/rig) | Skeletons, inverse kinematics, facial animation and speech poses |
| [pkg/cinema](pkg/cinema) | Camera moves, paired lenses, portrait reframing and exposure |
| [pkg/audio](pkg/audio) | Cue scheduling, 48 kHz mixing, loudness and WAV output |
| [pkg/gpu](pkg/gpu) | Device budgets, D3D12 with dual NVENC sessions, Vulkan 1.4 RT with a single Slang source for SPIR-V and HLSL, Metal 3 with VideoToolbox |
| [pkg/render](pkg/render) | Scene assembly, cel shading, ink contours, surface texture and frame readback |
| [pkg/interop](pkg/interop) | OpenUSD (USDA), OpenEXR HALF, PNG, glTF 2.0 and BVH codecs |
| [pkg/verify](pkg/verify) | Room, framing, pose, audio and image checks, plus decoded media hashes |
| [pkg/cli](pkg/cli) | Command parsing, file access, simulation orchestration and JSON reports |

## Verification and benchmarks

Recorded hardware measurements on an NVIDIA GeForce RTX 4070 Ti using Vulkan 1.4 RT cover individual frames. End-to-end video throughput also depends on the scene, simulation, encoding and storage.

| View | Resolution | Approximate time per frame |
| --- | --- | ---: |
| `imax` | 3870x2700 | 22.1 ms |
| `vertical` | 1080x1920 | 5.14 ms |

Previous validation runs recorded these results.

- **Windows workspace** passed 213/213 tests with the verdict cache disabled.
- **Apple M3 Pro** passed the Metal 3 and VideoToolbox hardware checks.
- **Interchange** passed 30 OpenUSD validators, OpenEXR 3.5.5 checks and the Khronos glTF Validator.

### Run the checks

Install [Bun](https://bun.com/docs/installation) for the [dependency audit](scripts/check-dag.ts). It compares package manifests with the compiler's dependency map and exercises eight negative controls.

```sh
bun run scripts/check-dag.ts
blood check
blood lint
blood test
```

[CI](.github/workflows/ci.yml) runs the Linux suite. Blood selects hardware tests by target OS, so the Windows and macOS device checks require separate runs on compatible hardware. Set `BLOOD_NO_VERDICT_CACHE=1` to force fresh test verdicts.

## License

Choose either the [MIT License](LICENSE-MIT) or the [Apache License 2.0](LICENSE-APACHE).

The SPDX license expression is `MIT OR Apache-2.0`.
