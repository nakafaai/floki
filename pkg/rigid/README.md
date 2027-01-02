# Floki rigid

`floki_rigid` is the Pure Blood rigid-body dynamics library for large-scale 6-DoF rigid bodies, sleeping constraint islands, sequential-impulse and joint solving, bonded stress-tensor fracture, persistent debris chips, guided pile compute kernels, and convex rigid contact programs.

- **Capabilities (`package.blood`):** `caps: []` (zero host capabilities, zero FFI, zero `std.Unsafe`).
- **Dependencies:** `abi` (`.Blood`), `floki_core`, `floki_math`, `floki_sim_core` (shared swept-CCD broadphase, `SolverBudget`, and two-way `CouplingLedger`).

## Module map

| Area | Modules | Purpose |
| --- | --- | --- |
| ABI and compute shaders | [`abi.blood`](abi.blood), [`shaders/headers.blood`](shaders/headers.blood), [`shaders/hlsl_integrate.blood`](shaders/hlsl_integrate.blood), [`shaders/hlsl_contact.blood`](shaders/hlsl_contact.blood), [`shaders/metal.blood`](shaders/metal.blood) | `@repr(C)` `RigidBodyState`, `RigidShape`, `ContactConstraint`, `BondedLink`, `DebrisChip` (64 B each), `RigidDispatchParams` (48 B); LE codecs via [`../core/binary_le.blood`](../core/binary_le.blood); C/HLSL/Metal shaders |
| Islands, fracture, debris | [`islands.blood`](islands.blood), [`fracture.blood`](fracture.blood), [`debris.blood`](debris.blood) | Union-Find sleeping islands + greedy contact graph coloring; 6-DOF `FractureBond` stress-tensor yield (`Concrete`, `Wood`, `Stone`, `Glass`); Philox-4x32-10 persistent `DebrisChip`s |
| 6-DoF rigid solver | [`solver/types.blood`](solver/types.blood), [`solver/world.blood`](solver/world.blood), [`solver/body.blood`](solver/body.blood), [`solver/shapes.blood`](solver/shapes.blood), [`solver/inertia.blood`](solver/inertia.blood), [`solver/sat_clip.blood`](solver/sat_clip.blood), [`solver/narrowphase.blood`](solver/narrowphase.blood), [`solver/pgs.blood`](solver/pgs.blood), [`solver/joints.blood`](solver/joints.blood), [`solver/step.blood`](solver/step.blood), [`solver/checkpoint.blood`](solver/checkpoint.blood), [`solver/checkpoint_decode.blood`](solver/checkpoint_decode.blood) | `RigidWorld`, `world_inertia`, Sphere/Box/ConvexHull/StaticPlane 3D SAT + Sutherland-Hodgman narrowphase, split-impulse PGS + Coulomb friction, joints, 48 kHz impact onsets, BLAKE3 `RigidCheckpoint` |
| Guided pile kernels | [`pile_kernels/scene.blood`](pile_kernels/scene.blood), [`pile_kernels/pack.blood`](pile_kernels/pack.blood), [`pile_kernels/solve.blood`](pile_kernels/solve.blood), [`pile_kernels/shader.blood`](pile_kernels/shader.blood) | 240 Hz frictionless guided-cube fixtures (`R01..R08`), fixed-point batch packing, CPU solve, HLSL/Metal `floki_pile_step` |
| Convex contact GPU program | [`contact/scene.blood`](contact/scene.blood), [`contact/convex.blood`](contact/convex.blood), [`contact/constraints.blood`](contact/constraints.blood), [`contact/fracture.blood`](contact/fracture.blood), [`contact/program.blood`](contact/program.blood) | Oriented-box chains (up to 131,072 pieces), 15-axis SAT + GJK/EPA + colored PGS + chain weld splitting |

## 6-DoF solver, fracture, and debris contracts

- **World dynamics and checkpoints (`solver/`, `islands.blood`):** `RigidWorld` partitions contacts, joints, and intact bonds with canonical Union-Find islands for O(active) sleep/wake transitions without stack jitter, colors constraints greedily for parallel solves, integrates inertia tensors via `floki_math.Mat3` (`world_inertia` / `world_inv_inertia`), emits 48 kHz Foley impact onsets, and serializes bit-exact BLAKE3-verified `RigidCheckpoint` snapshots.
- **Bonded fracture and debris ([`fracture.blood`](fracture.blood), [`debris.blood`](debris.blood)):** Pre-fractured compounds join shards via 6-DOF `FractureBond` welds evaluated against combined compressive, tensile, shear, and torque yield limits while preserving equilibrium under gravity and conserving momentum on split. `DebrisChip` spawning uses stateless Philox-4x32-10 counters with persistent 64-bit lineage IDs bounded by `SolverBudget` and `std.i64.MAX` lifetime once settled.

## Guided pile dynamics

[`PileScene`](pile_kernels/scene.blood) models 0.25 m rigid cubes in frictionless guides at 240 Hz across the eight torture cases (`R01..R08`: unsupported tower, pyramid keystone, 256-channel hopper, stacked caps, tilted rack, bridge shutters, stone cantilevers with 800 N tip shear welds, and 128-shoe wake spray; use `RigidWorld` for free 6-DoF bodies). Unilateral contacts resolve bottom-up and propagate impulses top-down, splitting load across level dual supports.

- **Resident dispatch:** Validate uploads with `scene.validate_batch(batch)` ([`pile_kernels/pack.blood`](pile_kernels/pack.blood) defines the fixed-point LE input/state layouts). Emit HLSL (`cs_6_6`) with `pile_source(false)` or Metal with `pile_source(true)` (entry `floki_pile_step`, `batch.groups` x 64 threads/group, `t0`/Metal `3` input, `u0`/Metal `6` resident state, write barrier after every tick).
- **Readback and plans:** Unpack snapshots (max 131,072 B) with `scene.unpack` and stream in tick order. Use [`solver_pile`](../gpu/solver/pile.blood) for GPU resident plans and [`../cli/torture/dynamics_device_tests.blood`](../cli/torture/dynamics_device_tests.blood) for device validation.

## Convex rigid contact

[`ContactScene`](contact/scene.blood) packs `2..=131,072` oriented boxes (zero mass = static; positive [`weld limits`](contact/fracture.blood) link chains of up to 32 dynamic pieces) for `1..=1,200` ticks at 240 Hz with `1..=8` colors and `1..=32` iterations (max 64 color passes/tick). See [GPU contact data](../gpu/README.md#rigid-contact-data) and [physical fixtures](../cli/README.md#rigid-contact-fixtures).

- **Solver pipeline ([`contact/program.blood`](contact/program.blood)):** Appends six entries to the shared Morton broadphase, sweeps 15-axis box intervals, runs [GJK/EPA](contact/convex.blood) for support contacts, assigns colors in sorted pair order on one lane, warm-starts persistent contacts within the 10 um margin at 90% normal impulse, and solves colored Coulomb-disk [impulses](contact/constraints.blood) in parallel. Saturated color masks or unresolved simplices fault the run.
- **Chain welds:** Evaluates prefix force/moment equilibrium against the combined Euclidean tension/compression/shear/moment criterion (N, N*m); all cuts in a tick share the intact motion and retain the first broken tick (tick-average load, no fractional audio onset).

## Offline verification

Test-only double-precision reference checks live under `reference/` (e.g., [`reference/impulses_tests.blood`](reference/impulses_tests.blood), [`reference/thresholds_tests.blood`](reference/thresholds_tests.blood), [`reference/welds_tests.blood`](reference/welds_tests.blood)) and never feed solver submissions.

Run the CPU suite without a GPU or host capabilities:

```sh
blood --frozen test pkg/rigid
```
