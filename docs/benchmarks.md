# Floki Benchmarks

See [ADR 0004](adr/0004-gpu-unified-physics.md) for the device residency contract and the evidence required to add a solver result.

## Reproduce the physics checks

The [catalog](../pkg/verify/torture/plan.blood) defines 160 cases. Each run advances a five-second clock at 240 Hz. One CPU pass through every case advances 192,000 ticks. Intact twins, corrupted inputs and other controls run separately. A case number in either GPU column means that a physical GPU completed the dispatches and the returned history passed the reader. A shader compile, a buffer produced on the CPU or a rendered view of that buffer does not count as a device solve.

| Solver | Full CPU trajectories | RTX 4070 Ti, D3D12 | M3 Pro, Metal |
| --- | --- | --- | --- |
| [Sheet and drape](../pkg/cli/torture/cloth/trial.blood), [folds and layered fabrics](../pkg/cli/torture/layer/patterns_tests.blood), [impact](../pkg/cli/torture/impact/trial_tests.blood) and [tearing](../pkg/cli/torture/tear/trial_tests.blood) | C01 through C61 | C01 and C43 | C01 and C43 |
| [Tetrahedral solids](../pkg/cli/torture/soft/loads_tests.blood) | S01 through S59 | S01 through S59 | No measurement |
| [Ocean and buoyancy](../pkg/cli/torture/ocean/trial_tests.blood) | O01 through O08 | O01 through O08 | O01 |
| [Vehicles](../pkg/cli/torture/vehicle/trial_tests.blood) | V01 through V08 | V01 through V08 | No measurement |
| [Contact islands](../pkg/cli/torture/islands/trial_tests.blood) | I01 through I08 | I01 through I08 | I07 |
| [Rigid stacks](../pkg/cli/torture/pile/trial_tests.blood) | R01 through R08 | R01 through R08 | No measurement |
| [Fluid](../pkg/cli/torture/continuum/trial_tests.blood) and [effects](../pkg/cli/torture/effects_tests.blood) | E01 through E08 | E01 and E02 | No measurement |

Run these from the workspace with the matching Blood 0.0.30 standard library. The first test command excludes all device cases. The second requires a reserved supported device and selects its native backend.

```sh
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store test --release --engine native --skip-tag hardware pkg/cli/torture
blood --frozen --read-only-store test --release --engine native --show-output --tag hardware \
  pkg/cli/torture/device_tests.blood pkg/cli/torture/resident_tests.blood \
  pkg/cli/torture/dynamics_device_tests.blood pkg/cli/particle_device_tests.blood
```

The [particle tests](../pkg/cli/particle_device_tests.blood) exercise pool saturation, expiry, reuse and collision on both devices. They cover 36 dispatches over three ticks plus 12 for a collision with one death and two births. These short tests are separate from E01 through E08.

### Command sweep on D3D12

At [`f119237`](https://github.com/nakafaai/floki/commit/f119237141de47fec8609d829627f726a9a1517b), the [CLI](../pkg/cli/torture/run.blood) completed each of the 95 catalog cases in the D3D12 column plus the C43 intact control on an RTX 4070 Ti with driver 621.47. The readers verified all 1,200 ticks of each run, covering 284,400 dispatches in 2,298 completed batches. The runs returned 10,240,639,232 bytes in total. The largest single history was S59 at 1,574,400,000 bytes.

With an authorized DXGI adapter 0, build and run a case from the checkout on Windows.

```powershell
blood --frozen --read-only-store build floki_cli.main --release -o floki.exe
.\floki.exe torture run I04 d3d12 --enable-hardware 0
.\floki.exe torture run O06 d3d12 --enable-hardware 0
.\floki.exe torture run C43 d3d12 --enable-hardware 0 --strong
```

Check `observation.event_tick` and `observation.readback_bytes` in the returned JSON. The [island checks](../pkg/cli/torture/resident_tests.blood) observed I04 sleep on tick 313, I05 wake on tick 156 and I06 impact on tick 17. O06 recorded a crest on tick 206 and returned 315,187,200 bytes. C43 opened on tick 106. Its intact control returned a null event. For Metal, substitute `metal --enable-hardware default` on an Apple silicon host. The Metal column records earlier measurements at the revisions below.

### Device observations

The [dynamics tests](../pkg/cli/torture/dynamics_device_tests.blood) added after [v0.2.0](https://github.com/nakafaai/floki/releases/tag/v0.2.0) ran at [`e6bcb72`](https://github.com/nakafaai/floki/commit/e6bcb72c71f6f1550c2fac1aa19b7999421380fd). The table shows the D3D12 dispatch and fence counts on an RTX 4070 Ti with driver 621.47. The device retained its state for all 1,200 ticks of each case.

| Case | Dispatches | Fences | First observed event |
| --- | ---: | ---: | --- |
| S01 | 3,600 | 29 | Rebound on tick 145 |
| R01 | 1,200 | 10 | Support contact on tick 1 |
| R07 | 1,200 | 10 | Lintel bond breaks on tick 28 |
| V01 | 1,200 | 10 | Drive force falls from a peak on tick 2 |
| V02 | 1,200 | 10 | Braking force falls from a peak on tick 29 |
| E01 | 6,000 | 48 | Leading edge crosses 1.2 m on tick 77 |
| E02 | 2,400 | 19 | Hot smoke reaches 0.4 m on tick 118 |

S01 compares each node with an independent trajectory. Both rigid stacks reproduce every integer state byte. The vehicle reader reconstructs contact from the chassis and wheel histories. The [transport kernels](../pkg/continuum/README.md#compute-contract) reduce liquid and gas observations on the GPU. Each observation matches the reference, as does each byte of the final field. Changing one mass unit at tick 601 fails both readers even when the final fields remain intact.

### Earlier device observations

At [`1c97eae`](https://github.com/nakafaai/floki/commit/1c97eae89ec54d28e1c925ce968afd4eb9a4bf28), both backends reproduced all 1,200 scalar checkpoints of C01. The 300-vertex sheet first touched the sphere on tick 231. The decoded FCS1 stream contained 17,404,800 bytes with SHA-256 `e07663c2ea2d74004eedea80d5d656056ec0ed414ca76669851fa4588d658497`. The two drivers grouped the work differently. These timings describe one capture per device and cannot establish a relative speed.

| Host | Measured scope | Result |
| --- | --- | --- |
| Windows x64, RTX 4070 Ti, driver 621.47 | One calibrated C01 batch | 630,343,680 ns on the device |
| macOS 27.2.1, Apple M3 Pro, 14 GPU cores | Ten calibrated C01 batches | 1,374,989,624 ns in device intervals and 1,411,613,833 ns from first submit to final wait |

On the M3 Pro, the [Metal run at `9b61115`](https://github.com/nakafaai/floki/commit/9b611155a1d8ce1c5c3b5ca202027127bf5b19a3) also passed the [resident tests](../pkg/cli/torture/resident_tests.blood). The reader checked 1,200 ticks of I07 and O01 and both substeps of every C43 tick. The weaker seam split 28 vertices on the second substep of tick 106. The stronger seam stayed intact. The position errors below come from the RTX run.

On the RTX 4070 Ti, the [resident tests](../pkg/cli/torture/resident_tests.blood) recorded all 1,200 ticks of the following workloads. Each batch ended with a completed fence. C43 uses two substeps per tick. The two runs share the same rest geometry. Only the strength changes.

| Case | Dispatches | Batches | Observation |
| --- | ---: | ---: | --- |
| I07 | 1,200 | 10 | Wall impact on tick 3 |
| O01 | 3,600 | 29 | Equilibrium check on tick 1 |
| C43, weaker seam | 2,400 | 19 | Seam opens on tick 106. Peak position error 2.783 µm |
| C43, stronger seam | 2,400 | 19 | Seam remains intact. Peak position error 0.0763 µm |

An earlier intact-seam run failed at substep 897. Using 28 cells per metre and 480 substeps per second directly in the [shader](../pkg/deformable/ipc/kernels.blood) avoided reciprocals of rounded intervals. The corrected run passed the same 0.30 µm position limit.

The [independent comparison protocol](benchmark.md) requires paired runs, an idle host and review of the outputs. The [internal candidate audit](candidate.md) remains on hold. It requires four reviewed comparisons, a compatible rollback installation and access to a private asset destination. The source and film release documents the observed results without claiming a deployment or a speedup.

## Host scene preparation micro-benchmarks

`blood --frozen --read-only-store bench` measures host preparation in [scene_bench.blood](../pkg/cli/film/scene_bench.blood) without shader compilation, GPU upload, ray traversal, or file encoding.

| Benchmark | Source | Scope |
| --- | --- | --- |
| `floki_cli.bench_spindrift_crest` | [scene_bench.blood](../pkg/cli/film/scene_bench.blood) | Build crest triangle stream, sunlight flux, and air volume at 2.00 s (`Spindrift.new()` hoisted) |
| `floki_cli.bench_cinder_scene` | [scene_bench.blood](../pkg/cli/film/scene_bench.blood) | Construct and release full wood/firebox geometry and 4,153,344-voxel medium at 2.20 s |
| `floki_cli.bench_rainlight_foliage` | [scene_bench.blood](../pkg/cli/film/scene_bench.blood) | Generate foliage mesh vertices and shading inputs at 1.65 s with a reused buffer |

## Reproducing these CPU measurements

Run all CPU audits, scene preparation micro-benchmarks, and parity suites from a synced Blood `0.0.30` store with `BLOOD_NO_VERDICT_CACHE=1` for fresh verdicts (on Windows, pass `-o floki.exe` and invoke `.\floki.exe`):

```sh
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store build floki_cli.main --release -o floki
./floki probe builtin:calibration-studio
./floki catalog builtin:calibration-studio
./floki scout builtin:calibration-studio 0 wide
./floki station-audit
./floki rain-audit
./floki helio out-helio
./floki export web-wasm builtin:calibration-studio out-web --opt z --lto full
blood --frozen --read-only-store bench pkg/cli/film/scene_bench.blood -k bench_spindrift_crest --samples 6
blood --frozen --read-only-store bench pkg/cli/film/scene_bench.blood -k bench_cinder_scene --samples 5
blood --frozen --read-only-store bench pkg/cli/film/scene_bench.blood -k bench_rainlight_foliage --samples 5
BLOOD_NO_VERDICT_CACHE=1 blood --frozen --read-only-store test --release --engine native --slowest 10 \
  pkg/visibility pkg/gpu/visibility_parity_tests.blood \
  pkg/cloth_xpbd pkg/physics/cloth_xpbd_parity_tests.blood \
  pkg/cli/first_shot_tests.blood pkg/cli/helio/demo_tests.blood
BLOOD_NO_VERDICT_CACHE=1 blood --frozen --read-only-store test --release --engine native --slowest 10 \
  pkg/render/g6_dual_proof_tests.blood pkg/companion/g6_live_preview_proof_tests.blood \
  pkg/mobile_web/g6_export_proof_tests.blood
```

## Interactive AAA Game Renderer (Wave G5) Live 5-Platform Benchmarks

All measurements below come from live hardware and simulator runs on Floki's unified Pure Blood resident world stack (`FLKW` binary transport, `S3DC` one-time resident catalog, `S3DF` per-frame delta, canonical 25+7 `VisPixel`, and single shared [`GpuWorld`](../pkg/gpu/world/types.blood) shaders across D3D12, Metal 3.1, Vulkan 1.4, WebGPU, iOS Metal 3, and Android GLES 3.0). Each desktop run enables full GPU API validation (`FLOKI_DX12_DEBUG_LAYER=1` or `MTL_DEBUG_LAYER=1`) and verifies zero validation errors or warnings.

| Platform & Host | Revision | API & Pipeline | Resolution | Live Measured Result | Residency & Memory Efficiency |
| --- | --- | --- | --- | --- | --- |
| **Windows x64** (`NVIDIA GeForce RTX 4070 Ti`, 12 GB, vendor `0x10DE`, device `0x2782`, FL `0xc000`) | [`aec0be7`](https://github.com/nakafaai/floki/commit/aec0be703a9838852d2f21141babe675c5b05f98) (`#419`) | Direct3D 12 (`DxShaderModel.Sm66Dxil`, [`DxWorldPresenter`](../pkg/gpu/dx/present/hardware_tests.blood), Flip-Model swapchain, zero D3D11) | `1920x1080` | `OpenPbr = 1.273 ms`, `RetroVhs = 1.537 ms`, `SootCel = 1.206 ms`, `OpenBeam = 1.209 ms`; flashlight shadow darkening `153 -> 117` (`-36` luma); `floki game view starter --readback` and `--probe-av` bit-identical RGBA SHA-256 across 3 ticks (`present=accepted`, `backend=wasapi`) | Static upload `13,232 B` on Frame 0, **`0 B`** on Frames 1 and 2; dynamic `1,536-1,664 B/frame`; placed-heap VRAM aliasing via `GetResourceAllocationInfo`: `59,584 KiB` vs `121,024 KiB` (**`50.77%` savings**) |
| **macOS arm64** (`Apple M3 Pro`, 14 GPU cores, macOS 27.2.1) | [`1bb8e7e`](https://github.com/nakafaai/floki/commit/1bb8e7ee2a90cf029865dd3935bfab5b45e91fef) (`#418`) | Metal 3.1 hardware raster + single-encoder TBDR `MTLStorageModeMemoryless` + `@objc` `MacAppKitDriver` `NSWindow`/`CAMetalLayer` ([`device_tests.blood`](../pkg/gpu/apple/present/device_tests.blood)) | `320x180`, `640x360`, `1920x1080` | `20/20` passed (`MTL_DEBUG_LAYER=1` clean); `320x180` GPU `RetroVhs = 2.09 ms`, `OpenPbr = 1.18 ms`, `SootCel = 1.66 ms`; `1920x1080` standalone `22.51 / 24.26 / 25.01 ms`; `MacAppKitDriver.open_hidden` + `CAMetalLayer` (`backing_scale = 2.0`, `activation_steps = 6`); flashlight shadow `103.707 -> 84.098` | **`memoryless_dram_bytes = 0`** (`0 B` physical DRAM for `16.59 MB` raw `VisBuf`+`Depth` at 1080p, **`71.42%` TBDR DRAM savings**); **`0 B`** static upload on Frames 1 and 2 |
| **Web WebGPU** (`Google Chrome 159`, Apple M3 Pro Metal backend, COOP/COEP + non-COOP JSPI) | [`9ee2264`](https://github.com/nakafaai/floki/commit/9ee22645e252a7cf9532d6a7c7b53332d508559d) (`#409`) | Unmodified stock `floki game web-bundle` (`web-itch.zip`, `289,878 B`: `game.wasm` WASI + [`world_renderer.blood`](../pkg/mobile_web/web/world_renderer.blood) WGSL) | `1280x720` | `0` JS exceptions, `0` console errors/warnings, `0` unhandled rejections, `0` WebGPU validation errors, `0` HTTP 404s; linearized AgX `min_luma = 2.86`, `mean_luma = 62.86`; LookBin diffs `18.42-30.90`; motion diff `56.69`; 48 kHz WebAudio active (`347,936` nonzero samples) | One-time `S3DC` (`641,895 B`) upload on load, **`0 B`** steady-state static upload; `S3DF = 2,460 B/frame` |
| **iOS Metal 3** (`iPhone 17` Simulator, iOS 27.2, Xcode 27.3) | [`2911873`](https://github.com/nakafaai/floki/commit/2911873a17d656bd193f266d7184846f04667b95) (`#407`) | Pure Blood `libfloki_game.a` (6-export C-ABI) + Metal 3 + AVAudioEngine 48 kHz stereo | `1206x2622` (`@3x`) | Sustained interactive session (`Tick 3139 \| Metal 3 \| Rev 1 \| 48kHz:ON \| Nominal`), MikkTSpace normal mapping, volumetric spotlight shadow occlusion, zero crashes | `S3DC = 641,895 B` once (`Rev 1`), **`0 B`** steady-state static upload; `S3DF = 2,460 B/frame` |
| **Android GLES 3.0** (`Pixel 9` Emulator, Android 16.0 API 36, NDK 28.2) | [`2911873`](https://github.com/nakafaai/floki/commit/2911873a17d656bd193f266d7184846f04667b95) (`#407`) | Pure Blood `libfloki_game.so` (16 KB `PT_LOAD` aligned, `zipalign -P 16`, APK v3) + GLES 3.0 + AAudio 48 kHz stereo | `1080x2424` | Visual and LookBin parity with iOS Metal 3, per-tile `GL_SCISSOR_TEST` shadow atlas isolation, zero crashes | `S3DC = 641,895 B` once (`Rev 1`), **`0 B`** steady-state static upload; `S3DF = 2,460 B/frame` |

### Reproducing interactive renderer hardware checks

```powershell
# Windows x64 (NVIDIA RTX 4070 Ti, D3D12 SM 6.6 DXIL + Debug Layer)
$env:FLOKI_DX12_DEBUG_LAYER = "1"
$env:FLOKI_DX12_PRESENT_HARDWARE = "1"
$env:BLOOD_NO_VERDICT_CACHE = "1"
blood --frozen --read-only-store test --engine native --tag hardware --show-output `
  pkg/gpu/dx/present/hardware_tests.blood `
  pkg/gpu/desktop/canvas_tests.blood `
  pkg/cli/game/presentation/parity_tests.blood
```

```sh
# macOS arm64 (Apple Silicon, Metal 3.1 TBDR Memoryless + AppKit CAMetalLayer)
MTL_DEBUG_LAYER=1 BLOOD_NO_VERDICT_CACHE=1 blood --frozen --read-only-store test --engine native --show-output \
  pkg/gpu/apple/present pkg/gpu/world
```

## Opt-in GPU benchmarks and ABBA protocol

Floki publishes only directly measured hardware results. To benchmark GPU execution on an authorized host:

1. **Offline work budgets:** Inspect deterministic shutter submission and primary ray budgets before opening a device with `./floki study <name> plan WIDTH SAMPLES`.
2. **Single-frame GPU submission and readback:** Measure prepared `floki-npr` submission-to-readback latencies (excluding setup, simulation, verification, and PNG encoding) with `./floki bench builtin:calibration-studio --backend d3d12 --iterations 10` (or `--backend vulkan` / `--backend metal` with explicit `--enable-hardware`). Note that `floki bench` measures synchronous GPU execution plus a full-frame CPU readback stall, distinct from interactive swapchain presentation without per-frame readback.
3. **Apple Silicon Metal 3 Visibility Buffer and TBDR suites:** Run the live Metal 3.1 pipelines directly on `MTLDevice` with `MTL_DEBUG_LAYER=1 blood --frozen --read-only-store test --engine native pkg/gpu/visbuf/apple_device_tests.blood pkg/gpu/apple/present`.
4. **Formal two-build regression comparisons:** Collect paired A-B-B-A legs on a genuinely idle host (`CPU <= 15%`, `GPU <= 10%`) and verify them with `floki abba plan`, `floki abba trace`, and `floki abba review` per [benchmark.md](benchmark.md).

Earlier Blood `0.0.25` (`f0e66b1`) and Blood `0.0.26` (`21eeb94`, `92367b3`) reference snapshots are preserved in Git history; release or optimization claims require fresh Blood `0.0.30` measurements under [benchmark.md](benchmark.md).
