# Floki deformable

`floki_deformable` is the canonical 100% Pure Blood library package for Floki's high-density deformable simulation suite: dual-mode cloth (0-ULP realtime XPBD + cinema-grade Barrier-IPC anti-interpenetration cloth with physical edge tearing), tetrahedral volume-preserving Stable Neo-Hookean muscle and flesh soft bodies, and quaternion-framed Cosserat elastic rod hair and fur.

It declares zero host capabilities (`caps: []`), zero FFI imports, and zero `std.Unsafe`, building directly on `abi`, `floki_core`, `floki_math`, `floki_sim_core` (IPC barrier, swept-CCD broadphase, and two-way momentum coupling ledger), and `floki_cloth_xpbd` (0-ULP fast mode) with zero solver duplication.

## Exports

- **Cross-backend GPU ABI (`abi.blood`):** `@repr(C) @derive(Copy, Eq, abi.C, abi.Metal, abi.Hlsl)` records with exact 4-byte scalar layouts and little-endian codecs: `DeformableNode` (48 B), `TetElement` (64 B), `CosseratSegment` (64 B), `TearEvent` (48 B), and `DeformableDispatchParams` (48 B), alongside `c_header()`, `hlsl_header()`, and `metal_header()`.
- **Pure Blood GPU compute shaders (`shaders.blood`):** standalone C11 header (`DEFORMABLE_C_HEADER`), HLSL ABI header (`HLSL_DEFORMABLE_ABI_HEADER`), Direct3D 12 `cs_5_1`/`cs_6_0` compute kernels (`HLSL_TET_NEO_HOOKEAN_SRC`, `HLSL_COSSERAT_ROD_SRC`), and Metal 3 compute translation unit (`MSL_DEFORMABLE_SRC`).
- **Dual-mode cloth and physical tearing (`ipc_cloth.blood`):** `ClothMode` (`FastXpbd0Ulp` delegating directly to `floki_cloth_xpbd` with 0-ULP parity, and `HeroBarrierIpc`), anisotropic Baraff-Witkin stretch/shear + discrete dihedral bending, `floki_sim_core` logarithmic barrier + swept-CCD broadphase + continuous time-of-impact (`ccd_toi`) step clamping, independent `count_crossings` verifier, and mass/momentum-conserving edge tearing emitting `TearEvent` and `CouplingImpulse` records.
- **Tetrahedral soft bodies (`tet_soft.blood`):** 3D Stable Neo-Hookean FEM (`Young's modulus` Pa, `Poisson's ratio`, density `kg/m^3`, deformation gradient `F`, `J = det(F)`, shifted Lame parameters `mu`/`lambda`) with implicit projected-Newton integration, strict inversion protection (`det(F) > 0`), volume preservation, and `floki_sim_core` barrier contact + two-way `CouplingImpulse` emission on `PhysicsChannel.SoftBody`.
- **Cosserat elastic rod hair and fur (`cosserat_hair.blood`):** unit-quaternion Cosserat rod segments with stretch/shear and Darboux bend/twist stiffness, kinematic moving root attachment, aerodynamic drag, wetness mass scaling, solid obstacle barrier contact, and two-way `CouplingImpulse` emission on `PhysicsChannel.Hair`.

## Drive a tetrahedral recovery trial

[`TetDynamics`](tet_kernels.blood) uses the Stable Neo-Hookean element law from [`tet_soft.blood`](tet_soft.blood), lumped mass, damped symplectic Euler, unilateral tool contact and equal and opposite normal impulses at matched material samples. This explicit integrator is separate from the projected Newton solver in `TetSoftBody.step_tick`. Contacts here are frictionless and require corresponding material samples.

[`TetBatch`](tet_kernels_pack.blood) packs the rest elements, node boundaries, ordered corner incidence and tick inputs for [`tet_solver_source`](tet_kernels_source.blood). Dispatch `floki_tet_force` per element, then `floki_tet_predict` and `floki_tet_resolve` per node with a barrier between stages. Copy each resolved state before reuse. Check the returned positions, velocities, impulses and clocks against the reference before accepting device output.

## Offline verification

Run the CPU torture suite without a GPU or host capabilities:

```sh
blood --frozen test pkg/deformable
```
