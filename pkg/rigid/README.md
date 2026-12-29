# Floki rigid

`floki_rigid` is the canonical 100% Pure Blood library package for Floki's large-scale rigid body dynamics, sleeping constraint islands, sequential-impulse and XPBD joint solver, bonded stress-tensor fracture, persistent debris chips, and exact 48 kHz Foley impact onset events.

It declares zero host capabilities (`caps: []`), zero FFI imports, and zero `std.Unsafe`, building directly on `abi`, `floki_core`, `floki_math`, and `floki_sim_core` (Swept-CCD broadphase, `SolverBudget`, and two-way Newton's 3rd Law `CouplingLedger`) with zero broadphase or coupling duplication.

## Exports

- **Cross-backend GPU ABI (`abi.blood`):** `@repr(C) @derive(Copy, Eq, abi.C, abi.Metal, abi.Hlsl)` records with exact 4-byte scalar layouts and little-endian codecs: `RigidBodyState` (64 B), `RigidShape` (64 B), `ContactConstraint` (64 B), `BondedLink` (64 B), `DebrisChip` (64 B), and `RigidDispatchParams` (48 B), plus `c_header()`, `hlsl_header()`, and `metal_header()`.
- **Pure Blood GPU compute shaders (`shaders.blood`):** standalone C11 header (`RIGID_C_HEADER`), HLSL ABI header (`HLSL_RIGID_ABI_HEADER`), Direct3D 12 `cs_5_1`/`cs_6_0` compute kernels (`HLSL_RIGID_INTEGRATE_AABB_SRC`, `HLSL_RIGID_CONTACT_SOLVE_SRC`, `HLSL_RIGID_JACOBI_CONTACT_SRC`), and Metal 3 compute translation unit (`MSL_RIGID_SRC`).
- **Deterministic constraint islands and sleep/wake (`islands.blood`):** canonical Union-Find island partitioning across active contacts, joints, and intact bonds, O(active) island sleep/wake transitions with zero stack jitter, and deterministic greedy contact graph coloring for parallel GPU solves.
- **Rigid dynamics, narrowphase, joints, impact onset, and checkpoints (`solver.blood`):** analytic Sphere, Box, ConvexHull, and StaticPlane narrowphase (3D SAT + Sutherland-Hodgman face clipping + EPA depth clamping + warm-started persistent contact manifolds), Sequential-Impulse / projected Gauss-Seidel solver with split-impulse stabilization, isotropic Coulomb friction cone, restitution combine rules (`Average`, `Min`, `Max`, `Product`), joint primitives (`Fixed`, `Distance`, `Hinge`, `ConeTwist`, `Spring6D` with independent `break_force_n` and `break_torque_nm` limits), exact 48 kHz impact onset emission via `floki_sim_core.CouplingLedger`, and bit-exact BLAKE3-verified `RigidCheckpoint` serialization.
- **Bonded stress-tensor fracture (`fracture.blood`):** pre-fractured bonded compounds connected by 6-DOF weld `FractureBond` links with material presets (`Concrete`, `Wood`, `Stone`, `Glass`), compressive/tensile/shear/torque yield criteria preserving structural equilibrium under gravity, momentum-conserving shard separation, and `FractureEvent` records.
- **Persistent deterministic debris chips (`debris.blood`):** stateless Philox-4x32-10 counter-based RNG spawning persistent 64-bit debris chip IDs with contiguous lineage spans, `SolverBudget`-bounded spawning, ballistic bounce integration, and `std.i64.MAX` lifetime upon settling.

## Offline verification

Run the CPU torture suite without a GPU or host capabilities:

```sh
blood --frozen test pkg/rigid
```
