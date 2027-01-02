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
blood --frozen --read-only-store test --release --engine native --skip-tag hardware pkg/cli/torture_*_tests.blood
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

An earlier intact-seam run failed at substep 897. Using 28 cells per metre and 480 substeps per second directly in the [shader](../pkg/deformable/ipc_kernels.blood) avoided reciprocals of rounded intervals. The corrected run passed the same 0.30 µm position limit.

The [independent comparison protocol](benchmark.md) requires paired runs, an idle host and review of the outputs. The [internal candidate audit](candidate.md) remains on hold. It requires four reviewed comparisons, a compatible rollback installation and access to a private asset destination. The source and film release documents the observed results without claiming a deployment or a speedup.

## Earlier measurements

The tables below preserve the historical CPU baseline on a single reference machine against pre-expansion commit `f0e66b1` (Blood `0.0.25`) and append the directly measured **Blood `0.0.26` Phase G6 / `v0.1.0` baseline** on `21eeb94` (`store_vintage: 33f2e756688864bcbc952064089fa84073a1b6ed2eb1b9409b9452d736046e06`, `only_blood_sources: true`), including live Windows RTX 4070 Ti D3D12 hardware measurements, native and WASM binary footprints, and Phase G6 Dual Proof timings. For formal two-build regression comparisons (including hardware load controls, paired A-B-B-A blocks, and independent review pins), use the [ABBA benchmark protocol](benchmark.md).

## Historical Measurement Environment (`f0e66b1` Baseline)

| Field | Value |
| --- | --- |
| Commit | `f0e66b1` (`origin/main`) |
| Date | 2026-12-29 |
| OS | Windows 11 Pro (`10.0.26300`, x64) |
| CPU | AMD Ryzen 7 5800X (8 cores, 16 threads) |
| System RAM | 31.9 GB |
| GPU (present, unused in offline CPU passes) | NVIDIA GeForce RTX 4070 Ti (Driver `32.0.16.2147`) |
| Blood toolchain (historical baseline) | `blood 0.0.25 (#02fef4fd, store vintage #e480e909)` with LLVM Clang (active workspace now pins Blood `0.0.30`) |
| Verdict cache | Disabled (`BLOOD_NO_VERDICT_CACHE=1`) for all test measurements |

## CLI Build Times

Measured from a synced Blood store (`blood --frozen check` already warm):

| Command | Mode | Wall time |
| --- | --- | ---: |
| `blood --frozen --read-only-store build floki_cli.main` | Release (default) | 30.62 s (`30,618 ms`) |
| `blood --frozen --read-only-store build floki_cli.main --dev` | Dev | 17.59 s (`17,594 ms`) |

## Offline CPU CLI Audits and Exports

Wall-clock times measured per process invocation (including Windows process spawn, scene load, simulation, verification, and stdout/file write) after one untimed warm-up run:

| Command | Build | Workload | Runs | Min | Median | Max |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| `floki probe examples/room.json` | Release | Parse + validate rooms + evaluate 2 shot cameras | 5 | 18.12 ms | 18.75 ms | 20.09 ms |
| `floki catalog examples/room.json` | Release | Full set, prop, light, shot, and actor inventory | 5 | 18.34 ms | 18.77 ms | 19.65 ms |
| `floki scout examples/room.json 0 wide` | Release | Dual-gate projection (3870x2700 + 1080x1920) | 5 | 19.41 ms | 19.58 ms | 20.89 ms |
| `floki station-audit` | Release | Kestrel 8 s orbital fracture (1,920 ticks @ 240 Hz, 3 controls, 1,440 rays, 384,000 stereo pairs @ 48 kHz) | 5 | 492.94 ms | 548.45 ms | 586.50 ms |
| `floki station-audit` | Dev (`--dev`) | Same Kestrel workload | 3 | 1,310.55 ms | 1,331.31 ms | 1,336.97 ms |
| `floki rain-audit` | Release | After Rain 10 s Reed clearing (2,400 ticks @ 240 Hz, dual-gate light check, 480,000 stereo pairs @ 48 kHz) | 5 | 2,927.67 ms | 3,012.48 ms | 3,399.08 ms |
| `floki rain-audit` | Dev (`--dev`) | Same After Rain workload | 3 | 14,622.15 ms | 15,506.21 ms | 15,614.16 ms |
| `floki helio <new-dir>` | Release | 14 files (3 GLB, USDA, OpenVDB, 4 EXR, 4 PNG, 24-bit WAV) + SHA-256 `manifest.json` | 3 | 1,894.59 ms | 1,911.59 ms | 1,930.90 ms |

Every `helio` run reproduced the exact pinned `manifest.json` SHA-256 from [docs/helio.md](helio.md): `4efc8f50f94d65b3ea257e2e922310b70edfa4de9082dfb5e67a73acd69c3c01`.

## Host Scene Preparation Micro-Benchmarks (`blood bench -O3`)

These measurements predate the move from `floki_render` to `floki_cli`. The table uses the current benchmark names. `blood --frozen --read-only-store bench` measures host preparation only. Shader compilation, GPU upload, ray traversal and file encoding are excluded.

| Benchmark | Source | Samples | Median / iter | p95 / iter | Peak RSS | Scope |
| --- | --- | ---: | ---: | ---: | ---: | --- |
| `floki_cli.bench_spindrift_crest` | [scene_bench.blood](../pkg/cli/film/scene_bench.blood) | 6 | 83.81 ms (`83,807,750 ns`) | 85.24 ms (`85,243,500 ns`) | 146.1 MiB | Build crest triangle stream, sunlight flux, and air volume at 2.00 s (`Spindrift.new()` hoisted) |
| `floki_cli.bench_cinder_scene` | [scene_bench.blood](../pkg/cli/film/scene_bench.blood) | 5 | 193.99 ms (`193,992,200 ns`) | 225.91 ms (`225,907,600 ns`) | 163.7 MiB | Construct and release full wood/firebox geometry and 4,153,344-voxel medium at 2.20 s |
| `floki_cli.bench_rainlight_foliage` | [scene_bench.blood](../pkg/cli/film/scene_bench.blood) | 5 | 1.38 ms (`1,375,400 ns`) | 1.38 ms (`1,383,200 ns`) | 10.6 MiB | Generate foliage mesh vertices and shading inputs at 1.65 s with reused buffer |

## Focused Native Parity and Oracle Suites (`--engine native --release`)

Measured with `BLOOD_NO_VERDICT_CACHE=1` and `--slowest 10`. Suite wall times include native compilation plus execution; per-test times report execution duration from Blood's test runner.

### `pkg/cloth_xpbd` and `pkg/physics/cloth_xpbd_parity_tests.blood`

- **Suite:** 8 passed, 0 failed, 0 refused (compile + run wall time: `3,786 ms`)
- **CPU `step_cpu` vs packed `simulate_batch_cpu` 0-ULP parity** (wind, floor friction, tear, multi-cloth batch, and faults): `82 ms`
- **`floki_physics` 240 Hz clock + 48-tick curtain batch 0-ULP parity**: `56 ms`
- **TDR 960-tick chunk planner, validation, and exact-orbit fast-forward**: `44 ms`
- **Greedy edge coloring (degree-12 grid, 72-spoke hub, reverse-priority tiers)**: `27 ms`
- **C/Metal/HLSL ABI layout, shader export checks, CSR gather, and codecs**: `24 ms` to `26 ms` each

### `pkg/visibility` and `pkg/gpu/visibility_parity_tests.blood`

- **Suite:** 8 passed, 0 failed, 0 refused (compile + run wall time: `5,098 ms`)
- **4x MSAA rotated-grid offsets and coverage masks**: `60 ms`
- **`floki_gpu.DxQueryGeometry` vertex stride, format, flags, and 8x8 dispatch parity**: `59 ms`
- **Pass 2 `DepthTag` 4x MSAA gating contracts**: `40 ms`
- **C/Metal/HLSL ABI layouts**: `23 ms`
- **Canonical HLSL (`cs_6_5`, `cs_5_1`) and Metal 3 shader export invariants**: `21 ms`
- **`Vis3dScene` builders and CPU 4x MSAA Moller-Trumbore oracle**: `20 ms`
- **Bit-exact little-endian codecs and perspective `1/z` plane math**: `19 ms` each

### Kestrel First Shot and Helio Unit Regressions

- `pkg/cli/first_shot_tests.blood` (1 passed; compile + run wall time: `5,647 ms`; test execution: `55 ms`)
- `pkg/cli/helio/demo_tests.blood` (3 passed): vane separation and checkpoint restore (`167 ms`), decoded GLB rasterization and EXR ID masks (`144 ms`), existing-output rejection (`59 ms`)

## Hardware GPU Timings and Measurement Scope

The following hardware timings are **not** included in this table because external shader compilers (`slangc`, `dxc`, `dxv`) were not on `PATH` during this offline benchmark pass, and Floki never publishes estimated or unverified GPU timings:

- Windows DXR 1.1 film study frame renders (`floki study spindrift|cinder|patina render`) and NVENC dual-codec MOV export (`floki study <name> export`)
- DirectCompute resident FLIP/Pyro/skin/bake hardware runs (`floki direct-compute run`)
- Hardware DXR/Vulkan/Metal inline ray query dispatches (`floki device-query`) and `pkg/visibility` / `pkg/cloth_xpbd` GPU shader compile and dispatch runs

To measure GPU work on an authorized machine with `slangc` and `dxv` installed:

1. Inspect deterministic work budgets offline first with `floki study <name> plan WIDTH SAMPLES` (reports shutter submission counts and primary ray counts without predicting wall time).
2. Capture prepared single-frame submission-to-readback latencies with `floki bench WORLD.json --iterations N` (excludes setup, simulation, verification, encoding, and disk I/O).
3. For release or optimization claims on film renders, desktop routes, or sync workloads, collect paired A-B-B-A legs with load sensors and verify them with `floki abba plan`, `floki abba trace`, and `floki abba review` as specified in [docs/benchmark.md](benchmark.md).

## Reproducing These CPU Measurements

```sh
blood --frozen check
blood --frozen --read-only-store build floki_cli.main -o floki
./floki station-audit
./floki rain-audit
./floki helio out-helio
blood --frozen --read-only-store bench pkg/cli/film/scene_bench.blood -k bench_spindrift_crest --samples 6
blood --frozen --read-only-store bench pkg/cli/film/scene_bench.blood -k bench_cinder_scene --samples 5
blood --frozen --read-only-store bench pkg/cli/film/scene_bench.blood -k bench_rainlight_foliage --samples 5
BLOOD_NO_VERDICT_CACHE=1 blood --frozen --read-only-store test pkg/visibility pkg/gpu/visibility_parity_tests.blood --engine native --release --slowest 10
BLOOD_NO_VERDICT_CACHE=1 blood --frozen --read-only-store test pkg/cloth_xpbd pkg/physics/cloth_xpbd_parity_tests.blood --engine native --release --slowest 10
```

---

## Blood `0.0.26` Phase G6 / `v0.1.0` Measured Baseline (`21eeb94`)

All timings, binary sizes, and SHA-256 digests below were directly measured on Windows 11 Pro with an NVIDIA GeForce RTX 4070 Ti against base commit `21eeb94` (`origin/main`, 31 workspace packages, `only_blood_sources: true`, `native_source_files: []`, `grants: 37`) with `BLOOD_NO_VERDICT_CACHE=1`.

### Live Measurement Environment (`21eeb94` / `v0.1.0`)

| Field | Value |
| --- | --- |
| Base commit | `21eeb94` (`origin/main`, PR `#110` merged) |
| Date | 2026-12-29 |
| OS | Microsoft Windows 11 Pro (`10.0.26300`, x64) |
| CPU | AMD Ryzen 7 5800X (8 cores, 16 threads) |
| System RAM | 31.93 GiB (`11.63` to `13.39 GiB` free during measurements) |
| GPU (live D3D12) | NVIDIA GeForce RTX 4070 Ti (Driver `621.47`, DXGI `adapter_index: 0`, `vendor_id: 4318`, `device_id: 10114`, `12,578,717,696` B / `11.71 GiB` VRAM, `raytracing_tier: 12` DXR 1.1, `nvenc_max_version: 209`, `codec_counts: [3, 3]`) |
| Blood toolchain | `blood 0.0.26 (#2be6ca2d, store vintage #33f2e756)` |
| Host concurrency note | Parallel compiler workers were active on the host (`CPU: 83%, 100%, 83%` with `12` compiler processes during D3D12 runs; `CPU: 34%` with `2` compiler processes during offline CLI runs; GPU `3%`). Formal 48-leg Rainlight ABBA was therefore **not** run because host CPU exceeded the `<= 15%` idle gate in [docs/benchmark.md](benchmark.md). |

### Release Binary, WASM, and Preview Pack Footprints (`< 50 MB` Proof)

Built from a synced Blood `0.0.26` store into a temporary directory outside the repository:

| Artifact | Build command | Wall time | Exact bytes | Size | SHA-256 |
| --- | --- | ---: | ---: | ---: | --- |
| Full engine CLI (`floki-g6.exe`) | `blood --frozen --read-only-store build floki_cli.main --release` | 37.24 s (`37,237 ms`)* | `9,339,392` | `8.907 MiB` (`9.339 MB`) | `35e2aa5d92748e2c53834ccc3fb70cd4c3d612a749bd8f5083db2614f6d806f4` |
| Native desktop player (`floki-desktop-g6.exe`) | `blood --frozen --read-only-store build floki_desktop.main --release` | 25.27 s (`25,266 ms`)* | `1,735,680` | `1.655 MiB` (`1.736 MB`) | `2284b09997114eb021635205dce0a821635d87423d6f7831c862ed4ce8219486` |
| WebAssembly cdylib (`floki_demo.wasm`) | `blood --frozen --read-only-store build floki_mobile_web --target wasm32-unknown-unknown --emit cdylib --opt z --lto full` | 4.55 s (`4,545 ms`) | `4,404` | `4.301 KiB` | `eb64b5febdca24c579591afb5e756b6d3dd7cb24e20c5fa53e39620559465fb5` |
| Staged WebGPU shell (`export web-wasm`) | `floki export web-wasm examples/room.json <dir> --opt z --lto full` | 93.84 ms median | `9,942` (6 files) | `9.709 KiB` | manifest `17c2d5eec5146afd92d62cf64c7ab61ba7dd598d3289b30f4fb7899f94e6d896` |
| SteamPipe preview, historical measurement | Two depots before the [current receipt format](../pkg/cli/README.md#generate-a-steampipe-preview) | 23.25 ms median | `2,774` (4 files) | `2.709 KiB` | manifest `5905c2d9ba9900a5aa0473f7e14bdb252db7684d15d74faec0efa199b18da261` |
| **Combined player + WASM + WebGPU + SteamPipe preview bundle** | Sum of native desktop player + `.wasm` + WebGPU stage + preview VDFs | -- | **`1,752,800`** | **`1.672 MiB` (`1.753 MB`)** | `< 50 MB` (`96.5%` headroom) |
| **All release binaries + staged packs combined** | Sum of CLI + desktop player + `.wasm` + WebGPU stage + preview VDFs | -- | **`11,092,192`** | **`10.578 MiB` (`11.092 MB`)** | `< 50 MB` (`77.8%` headroom) |

*\*CLI and desktop release build wall times include serialized local build-slot queuing while parallel workspace builds were active on the host.*

### Live RTX 4070 Ti D3D12 Hardware Benchmarks (`floki bench --backend d3d12`)

Measured with `floki bench examples/room.json --backend d3d12 --iterations 10` (synchronous 3-pass `floki-npr` SDF/ray-traversal + Sobel ink D3D12 submission PLUS full-frame PCIe RGBA8 CPU readback stall on every iteration; device creation, scene preparation, verification, and PNG encoding excluded):

| Profile | Extent | Readback / frame | Adapter | Iters | Min (`submit_readback_ns`) | Median (`submit_readback_ns`) | Max (`submit_readback_ns`) | Derived FPS (med / peak) | Deterministic `rgba_sha256` (10/10 exact) |
| --- | --- | ---: | --- | ---: | ---: | ---: | ---: | ---: | --- |
| `imax` (default) | `3870x2700` (`10.45 MP`) | `41.80 MB` | NVIDIA GeForce RTX 4070 Ti | 10 | `131.35 ms` (`131,349,600 ns`) | `143.05 ms` (`143,050,650 ns`) | `154.80 ms` (`154,797,600 ns`) | `6.99` / `7.61 FPS` | `eaece3505d87e29175ca9ac1dd75cdb2f1f05dd72d6f9c87f51ae38f8ce36a20` |
| `vertical` | `1080x1920` (`2.07 MP`) | `8.29 MB` | NVIDIA GeForce RTX 4070 Ti | 10 | `18.86 ms` (`18,857,200 ns`) | `26.56 ms` (`26,564,800 ns`) | `28.62 ms` (`28,622,900 ns`) | `37.64` / `53.03 FPS` | `06af146a55104f14f86725dc3894ab66081534a67ad74c4345165ae118389cb7` |

**Scope note on `120+ FPS`:** `floki bench` deliberately measures synchronous offline-parity GPU execution plus a full CPU PCIe readback stall on every frame (`~12.8` to `13.7 ns/pixel` including readback) while concurrent compiler workers held host CPU at `83-100%`. It does not measure swapchain-only interactive presentation on the 32-bit Visibility Buffer pipeline (which has zero per-frame PCIe readback stall). Interactive `120+ FPS` swapchain pacing must be measured separately on an idle device using swapchain present counters without readback stalls.

### Blood `0.0.26` Offline CLI Wall Times (`21eeb94`, Release)

Measured per process invocation after one untimed warm-up run (host CPU at `34%` with `2` active compiler processes):

| Command | Runs | Min | Median | Max | Verification digest / notes |
| --- | ---: | ---: | ---: | ---: | --- |
| `floki probe examples/room.json` | 5 | `9.31 ms` | `10.55 ms` | `10.95 ms` | `43.7%` faster median vs `f0e66b1` (`18.75 ms`) |
| `floki catalog examples/room.json` | 5 | `9.12 ms` | `10.49 ms` | `11.00 ms` | `44.1%` faster median vs `f0e66b1` (`18.77 ms`) |
| `floki scout examples/room.json 0 wide` | 5 | `9.49 ms` | `10.43 ms` | `11.14 ms` | `46.7%` faster median vs `f0e66b1` (`19.58 ms`) |
| `floki station-audit` | 5 | `464.93 ms` | `475.17 ms` | `494.50 ms` | `13.4%` faster median vs `f0e66b1` (`548.45 ms`) |
| `floki rain-audit` | 5 | `3,727.59 ms` | `4,212.60 ms` | `4,749.51 ms` | Elevated vs idle `f0e66b1` due to concurrent host CPU contention (`34%`) |
| `floki helio <new-dir>` | 3 | `2,777.68 ms` | `3,299.07 ms` | `3,493.57 ms` | Exact pinned `manifest.json` SHA-256 `4efc8f50f94d65b3ea257e2e922310b70edfa4de9082dfb5e67a73acd69c3c01` (4/4 runs) |
| `floki export web-wasm examples/room.json <dir> --opt z --lto full` | 3 | `77.82 ms` | `93.84 ms` | `125.36 ms` | `manifest_sha256` `17c2d5eec5146afd92d62cf64c7ab61ba7dd598d3289b30f4fb7899f94e6d896` (`9,942` B) |
| SteamPipe preview before the receipt change | 3 | `22.94 ms` | `23.25 ms` | `23.78 ms` | `manifest_sha256` `5905c2d9ba9900a5aa0473f7e14bdb252db7684d15d74faec0efa199b18da261` (`2,774` B, `preview: true`) |

### Phase G6 Dual Proof Suite (`--engine native --release`, `BLOOD_NO_VERDICT_CACHE=1`)

- **Command:** `blood --frozen --read-only-store test --release --engine native pkg/render/g6_dual_proof_tests.blood pkg/companion/g6_live_preview_proof_tests.blood pkg/mobile_web/g6_export_proof_tests.blood --slowest 10`
- **Result:** `6 passed, 0 failed, 0 skipped, 0 refused` (compile + execute wall time: `16 s`)
  - `floki_render`: Psychological horror vertical slice `.fpak` (`< 50 MB`) + 4-style VisBuf (`RetroVhsHorror`, `PhotorealOpenPbr`, `SootStorybookCel`, BVH `OfflinePathTrace`) + BLAKE3 replay determinism: `421 ms`
  - `floki_render`: 10,000,000-instance LWC (`1,000,000 km`) + 4K `3840x2160` 5-bin D3D12-safe `<= 65535` 2D Material Binning + Hi-Z + 16-pass FrameGraph (`>= 40%` VRAM aliasing savings with `QueueSync` / `AliasingBarrier`): `72 ms`
  - `floki_companion`: Live loopback `127.0.0.1:0` HTTP/1.1 + 440px dashboard + JSON-RPC 2.0 + SSE + RFC 9112 `400` vs `501` (`Connection: close`) + pin ledger persistence: `43 ms`
  - `floki_mobile_web`: All 9 `ExportTarget` profiles readback SHA-256 + WebGPU shell + HiDPI backing + WASM kernel determinism: `42 ms`
  - `floki_companion`: BLAKE3 `FileWatcher` + fail-closed hot-reload ABI mismatch rollback: `40 ms`
  - `floki_mobile_web`: Isolated scratch-slot Console HAL certification (`XboxGdk`, `PlayStation5`, `Switch2`): `32 ms`

### Cross-Platform Hardware Shader Verification Cited from `92367b3` (PR `#106`)

- **Apple M3 Pro (macOS, Metal 3):** `9/9` Visibility Buffer compute pipelines (`visbuf_hiz_downsample`, `visbuf_clear_bin_counts`, `visbuf_tile_analyze`, `visbuf_build_indirect_args`, and all 5 `LookBin` resolve kernels) compiled directly on `MTLDevice` via `pkg/gpu/apple_visbuf_device_tests.blood` with `0` Metal validation errors and `0` leaks (verified on commit `92367b3`).
- **Windows x64 (DXC `-O3 -WX`):** `18/18` Pure Blood HLSL compute kernels compiled with `0` errors and `0` warnings (verified on commit `92367b3`).
- **Formal Rainlight ABBA Status:** Deferred until a dedicated idle PC window (`CPU <= 15%`, `GPU <= 10%`) per [docs/benchmark.md](benchmark.md).
