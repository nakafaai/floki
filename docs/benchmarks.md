# Floki Benchmarks

The table below preserves the directly measured historical CPU baseline on a single reference machine against pre-expansion commit `f0e66b1` (Blood `0.0.25`). Active `main` builds run on **Blood `0.0.26`** (`store_vintage: 33f2e756688864bcbc952064089fa84073a1b6ed2eb1b9409b9452d736046e06`, `only_blood_sources: true`); fresh Blood `0.0.26` Phase G6 / `v0.1.0` CPU and RTX 4070 Ti GPU measurements will be appended upon Phase G6 completion. For formal two-build regression comparisons (including hardware load controls, paired A-B-B-A blocks, and independent review pins), use the [ABBA benchmark protocol](benchmark.md).

## Historical Measurement Environment (`f0e66b1` Baseline)

| Field | Value |
| --- | --- |
| Commit | `f0e66b1` (`origin/main`) |
| Date | 2026-12-29 |
| OS | Windows 11 Pro (`10.0.26300`, x64) |
| CPU | AMD Ryzen 7 5800X (8 cores, 16 threads) |
| System RAM | 31.9 GB |
| GPU (present, unused in offline CPU passes) | NVIDIA GeForce RTX 4070 Ti (Driver `32.0.16.2147`) |
| Blood toolchain (historical baseline) | `blood 0.0.25 (#02fef4fd, store vintage #e480e909)` with LLVM Clang (active workspace now pins Blood `0.0.26`) |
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

Measured with `blood --frozen --read-only-store bench` (`-O3`), isolating pure Blood host preparation (excluding shader compilation, GPU upload, ray traversal, and file encoding):

| Benchmark | Source | Samples | Median / iter | p95 / iter | Peak RSS | Scope |
| --- | --- | ---: | ---: | ---: | ---: | --- |
| `floki_render.bench_spindrift_crest` | [spindrift_bench.blood](../pkg/render/spindrift_bench.blood) | 6 | 83.81 ms (`83,807,750 ns`) | 85.24 ms (`85,243,500 ns`) | 146.1 MiB | Build crest triangle stream, sunlight flux, and air volume at 2.00 s (`Spindrift.new()` hoisted) |
| `floki_render.bench_cinder_scene` | [cinder_bench.blood](../pkg/render/cinder_bench.blood) | 5 | 193.99 ms (`193,992,200 ns`) | 225.91 ms (`225,907,600 ns`) | 163.7 MiB | Construct and release full wood/firebox geometry and 4,153,344-voxel medium at 2.20 s |
| `floki_render.bench_rainlight_foliage` | [rainlight_bench.blood](../pkg/render/rainlight_bench.blood) | 5 | 1.38 ms (`1,375,400 ns`) | 1.38 ms (`1,383,200 ns`) | 10.6 MiB | Generate foliage mesh vertices and shading inputs at 1.65 s with reused buffer |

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
- `pkg/cli/helio_tests.blood` (3 passed): vane separation and checkpoint restore (`167 ms`), decoded GLB rasterization and EXR ID masks (`144 ms`), existing-output rejection (`59 ms`)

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
blood --frozen --read-only-store bench pkg/render/spindrift_bench.blood --samples 6
blood --frozen --read-only-store bench pkg/render/cinder_bench.blood --samples 5
blood --frozen --read-only-store bench pkg/render/rainlight_bench.blood --samples 5
BLOOD_NO_VERDICT_CACHE=1 blood --frozen --read-only-store test pkg/visibility pkg/gpu/visibility_parity_tests.blood --engine native --release --slowest 10
BLOOD_NO_VERDICT_CACHE=1 blood --frozen --read-only-store test pkg/cloth_xpbd pkg/physics/cloth_xpbd_parity_tests.blood --engine native --release --slowest 10
```
