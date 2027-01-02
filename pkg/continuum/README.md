# Floki continuum

`floki_continuum` is the Pure Blood 240 Hz continuum simulation library for APIC/FLIP liquids, MLS-MPM snow/mud/sand/rubber solids, sparse smoke/fire combustion, GPU resident sparse solvers, and fixed-domain dam/plume trials.

- **Capabilities (`package.blood`):** `caps: []` (zero host capabilities, zero FFI, zero `std.Unsafe`).
- **Dependencies:** `abi` (`.Blood`), `floki_core`, `floki_math`, `floki_sim_core` (`SolverBudget` ceilings and two-way Newton's 3rd Law `CouplingLedger`).
- **Benchmarks and contracts:** see [measured benchmarks](../../docs/benchmarks.md). Standalone shader declarations, CPU worlds, the [resident sparse solver](#resident-sparse-continuum), and the bounded dam/plume trials keep distinct layouts and evidence contracts.

## Module map

| Area | Modules | Purpose |
| --- | --- | --- |
| ABI and standalone shaders | [`abi.blood`](abi.blood), [`shaders/headers.blood`](shaders/headers.blood), [`shaders/hlsl.blood`](shaders/hlsl.blood), [`shaders/metal.blood`](shaders/metal.blood) | `@repr(C)` `ContinuumParticle` (64 B), `SparseBrickHeader` (32 B), `PyroVoxelCell` (32 B), `ContinuumDispatchParams` (48 B); C11/HLSL/Metal headers and `floki_continuum_*` / `floki_pyro_advect` kernels |
| Sparse brick grid | [`sparse_grid.blood`](sparse_grid.blood) | Spatial-hashed 8x8x8 sparse brick allocator with negative-coordinate floor division, `SolverBudget` VRAM ceilings, quadratic B-splines, and non-allocating trilinear sampling |
| CPU MPM and Pyro reference | [`mpm/constitutive.blood`](mpm/constitutive.blood), [`mpm/world.blood`](mpm/world.blood), [`mpm/step.blood`](mpm/step.blood), [`pyro/state.blood`](pyro/state.blood), [`pyro/step.blood`](pyro/step.blood), [`pyro/checkpoint.blood`](pyro/checkpoint.blood) | APIC/FLIP liquid with sparse pressure and `CouplingLedger` impulses; MLS-MPM snow/mud/sand/Neo-Hookean (`floki_math.svd3`, `det(F) > 0`); sparse MacCormack Pyro with BLAKE3 `ContinuumCheckpoint` |
| Resident sparse GPU solver | [`resident/topology.blood`](resident/topology.blood), [`resident/particle.blood`](resident/particle.blood), [`resident/program.blood`](resident/program.blood), [`resident/transfer.blood`](resident/transfer.blood), [`resident/multigrid.blood`](resident/multigrid.blood), [`resident/constitutive.blood`](resident/constitutive.blood), [`resident/combustion.blood`](resident/combustion.blood) | Procedural sparse 1..64 brick 240 Hz GPU solver for liquids, MPM solids, and combustion |
| Live fluid bridge and emitter | [`bridge/splat_abi.blood`](bridge/splat_abi.blood), [`bridge/anisotropic.blood`](bridge/anisotropic.blood), [`bridge/emitter.blood`](bridge/emitter.blood) | Exact 64 B `ContinuumFluidSplat` matching `floki_gpu.FluidSplatParticle`, O(N) spatial-hashed Yu & Turk (2010) PCA anisotropic ellipsoid packer (`floki_math.svd3`, stretch `<= 4.0`, `@budget(max_heap_allocs: 0)`), and `SolverBudget`-bounded dynamic spawn, exponential replication, and runtime mutation APIs |
| Bounded dam and plume trials | [`effects/dam.blood`](effects/dam.blood), [`effects/plume.blood`](effects/plume.blood), [`effects/kernels.blood`](effects/kernels.blood), [`effects/observation.blood`](effects/observation.blood) | Fixed-domain 1,200-tick `DamBreak` (E01) and `RisingPlume` (E02) integer-layout CPU/GPU trials |

## Resident sparse continuum

[`resident/topology.blood`](resident/topology.blood) advances one medium on a fixed set of `1..=64` 8x8x8 bricks for `1..=1,200` ticks at 240 Hz using [generated shaders](resident/program.blood) and a matching `SparsePhase` in [`../gpu/solver/sparse.blood`](../gpu/solver/sparse.blood) (see checked inputs in [`../cli/continuum/fixtures_tests.blood`](../cli/continuum/fixtures_tests.blood)):

1. Pick unique brick coordinates in `-4096..=4095` and pitch in `0.01..=1.0 m` covering every particle's quadratic support over the entire run; unallocated gas faces are closed except open top vents.
2. Encode the domain with `SparseDomain.encode(medium, particle_count)` (40-byte records, X-fastest within each brick; pass `0` particles for fire).
3. Append `1..=65,536` [points](resident/particle.blood) in ID order (`point.encode(mut state)?`, materials `0` liquid, `1` snow, `2` mud, `3` sand, `4` rubber) or one `CombustionCell` per node (`cell.encode(id, mut state)?`) starting at tick zero.
4. Plan with `floki_gpu.solver_sparse(target, move input, budget)?` for `.Dxil` or `.MetalSource` (SPIR-V is unsupported by this recorder) and submit via [`../cli/continuum/device_tests.blood`](../cli/continuum/device_tests.blood).
5. Verify completion with `plan.verify(completion)?`, then read terminal outputs and trailing 4-byte fault word via `plan.outputs()`.

**Model limits:** [`resident/transfer.blood`](resident/transfer.blood) accumulates grid mass/momentum in `2^-20` fixed units (overflow past `2^30 - 1` sets a fault) under `9.81 m/s^2` gravity. [`resident/multigrid.blood`](resident/multigrid.blood) runs 6 V-cycles (2 fine SOR `1.25` + 4 coarse red-black GS + 3 fine sweeps; 126 passes/tick) on `4x4x4` coarse tiles. [`resident/constitutive.blood`](resident/constitutive.blood) rejects trial/returned `det(F) <= 1e-5` (corotated snow `[0.975, 1.0075]`, Neo-Hookean rubber, von Mises mud, 32-degree Drucker-Prager sand). [`resident/combustion.blood`](resident/combustion.blood) burns at `8 s^-1` above `450 K` (`1 kg/m^3` smoke, `0.6` soot, `1,800 K` heat, vorticity confinement, Planck 610/550/465 nm radiance; outgoing flux > 1 cell/tick faults; no oxygen chemistry or radiative cooling).

### Numerical verification

- **Oracles and tolerances:** [`../cli/continuum/oracle_tests.blood`](../cli/continuum/oracle_tests.blood) and [`../cli/continuum/pressure_tests.blood`](../cli/continuum/pressure_tests.blood) check dense `f64` CG pressure at 125 and 62.5 mm (`L2 < 1e-4`, residual/divergence `< 1%`, peak divergence `< 1e-4 s^-1`, mass within `1e-12 kg`, momentum within `1e-6 kg m/s`). Endpoint readers enforce `5%` relative + `1e-5 m/s` RMS over occupied nodes, `27` half-quanta + `1 ppm` mass bounds, and `2e-5` relative Planck radiance (`0` soot => `0` emission).
- **Transport and time-step controls:** [`../cli/continuum/transport_tests.blood`](../cli/continuum/transport_tests.blood) checks 3-axis negative flow across 125 / 62.5 / 31.25 mm; [`../gpu/continuum/observations_tests.blood`](../gpu/continuum/observations_tests.blood) brackets reader tolerances; test-only `f64` checks in [`reference/pressure_tests.blood`](reference/pressure_tests.blood), [`reference/transfer_tests.blood`](reference/transfer_tests.blood), [`reference/plasticity_tests.blood`](reference/plasticity_tests.blood), and [`reference/combustion_tests.blood`](reference/combustion_tests.blood) (referenced by [CPU time-step checks](../cli/README.md#compare-cpu-time-steps)) never generate device state.

Run the native device suite only with exclusive access to an authorized device after `blood --frozen check`:

```sh
blood --frozen --read-only-store test --release --engine native --show-output pkg/cli/continuum/device_tests.blood
```

## Bounded liquid and fire trials

[`DamBreak`](effects/dam.blood) (E01: `32x48x16` water particles at 25 mm pitch in a `48x32x16` halo grid, 36 kPa pure-APIC, gate opening after tick 48) and [`RisingPlume`](effects/plume.blood) (E02: `32x64x32` at 25 mm pitch, bottom burner until tick 564, insulated sides, open top) run 1,200 ticks at 240 Hz with fixed-point integer layouts for exact CPU replay.

### Compute contract

Generate shaders with [`effect_hlsl_source(plume)` or `effect_metal_source(plume)`](effects/kernels.blood) (`false` for dam, `true` for plume). Dispatch 64 threads/group along X with a storage barrier after every pass. Bind storage buffers at HLSL `u0`/`u1` (Metal `6`/`7`) and per-tick [observation](effects/observation.blood) records at HLSL `u2` (Metal `8`: 12,288 B/tick dam, 32,768 B/tick plume; observe dam after gather, plume before buffer swap):

| Entry | Groups | Buffer 1 (`u0`/M6) | Buffer 2 (`u1`/M7) |
| --- | ---: | --- | --- |
| `floki_dam_clear` | 384 | Unbound | Clear 24,576 x 16 B nodes |
| `floki_dam_scatter` | 384 | Read 80 B liquid rows | Atomic node mass and momentum |
| `floki_dam_grid` | 384 | Read tick | Normalize and update node velocities |
| `floki_dam_gather` | 384 | Update liquid rows in place | Read nodes |
| `floki_dam_observe` | 6 | Read updated liquid rows | Unbound |
| `floki_plume_step` | 1,024 | Read prior 32 B cells | Write next 32 B cells |
| `floki_plume_observe` | 16 | Unbound | Read updated cells |

Fixed-point row layouts (`80 B` liquid, `32 B` plume, `32 B` observation) live in [`effects/kernels.blood`](effects/kernels.blood) and [`effects/observation.blood`](effects/observation.blood). [`../gpu/solver/transport.blood`](../gpu/solver/transport.blood) reconciles per-tick mass balance against the terminal field; [`../gpu/solver/continuum.blood`](../gpu/solver/continuum.blood) pins the complete shader including observation passes. CPU reference observers and pinned digests live in [`../cli/torture/continuum/metrics.blood`](../cli/torture/continuum/metrics.blood) and [`../cli/torture/continuum/trial_tests.blood`](../cli/torture/continuum/trial_tests.blood).

## Offline verification

Run the CPU suite without a GPU or host capabilities:

```sh
blood --frozen test pkg/continuum
```
