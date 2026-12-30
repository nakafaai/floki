# Floki deformable

`floki_deformable` is the canonical 100% Pure Blood library package for Floki's high-density deformable simulation suite: dual-mode cloth (0-ULP realtime XPBD + cinema-grade Barrier-IPC anti-interpenetration cloth with physical edge tearing), tetrahedral volume-preserving Stable Neo-Hookean muscle and flesh soft bodies, and quaternion-framed Cosserat elastic rod hair and fur.

It declares zero host capabilities (`caps: []`), zero FFI imports, and zero `std.Unsafe`, building directly on `abi`, `floki_core`, `floki_math`, `floki_sim_core` (IPC barrier, swept-CCD broadphase, and two-way momentum coupling ledger), and `floki_cloth_xpbd` (0-ULP fast mode) with zero solver duplication.

## Exports

- **Cross-backend GPU ABI (`abi.blood`):** `@repr(C) @derive(Copy, Eq, abi.C, abi.Metal, abi.Hlsl)` records with exact 4-byte scalar layouts and little-endian codecs: `DeformableNode` (48 B), `TetElement` (64 B), `CosseratSegment` (64 B), `TearEvent` (48 B), and `DeformableDispatchParams` (48 B), alongside `c_header()`, `hlsl_header()`, and `metal_header()`.
- **Pure Blood GPU compute shaders (`shaders.blood`):** standalone C11 header (`DEFORMABLE_C_HEADER`), HLSL ABI header (`HLSL_DEFORMABLE_ABI_HEADER`), Direct3D 12 `cs_5_1`/`cs_6_0` compute kernels (`HLSL_TET_NEO_HOOKEAN_SRC`, `HLSL_COSSERAT_ROD_SRC`), and Metal 3 compute translation unit (`MSL_DEFORMABLE_SRC`).
- **Dual-mode cloth and physical tearing (`ipc_cloth.blood`):** `ClothMode` (`FastXpbd0Ulp` delegating directly to `floki_cloth_xpbd` with 0-ULP parity, and `HeroBarrierIpc`), anisotropic Baraff-Witkin stretch/shear + discrete dihedral bending, `floki_sim_core` logarithmic barrier + swept-CCD broadphase + continuous time-of-impact (`ccd_toi`) step clamping, independent `count_crossings` verifier, and mass/momentum-conserving edge tearing emitting `TearEvent` and `CouplingImpulse` records.
- **Tetrahedral soft bodies (`tet_soft.blood`):** 3D Stable Neo-Hookean FEM (`Young's modulus` Pa, `Poisson's ratio`, density `kg/m^3`, deformation gradient `F`, `J = det(F)`, shifted Lame parameters `mu`/`lambda`) with implicit projected-Newton integration, strict inversion protection (`det(F) > 0`), volume preservation, and `floki_sim_core` barrier contact + two-way `CouplingImpulse` emission on `PhysicsChannel.SoftBody`.
- **Cosserat elastic rod hair and fur (`cosserat_hair.blood`):** unit-quaternion Cosserat rod segments with stretch/shear and Darboux bend/twist stiffness, kinematic moving root attachment, aerodynamic drag, wetness mass scaling, solid obstacle barrier contact, and two-way `CouplingImpulse` emission on `PhysicsChannel.Hair`.

## Physical seam tearing

[`IpcCloth.step_tick`](ipc_cloth.blood) solves at 240 Hz. The line search uses swept boxes, sort-and-sweep and a diagonal separating axis to reject distant pairs before continuous collision detection. The independent crossing count at tick boundaries computes fresh bounds from the current vertices.

Each substep measures the separating force from both incident triangles **before** changing any edge. An edge breaks only when the mean outward force divided by its rest length strictly exceeds its strength in N/m. Adjacent edges reuse shared endpoints. Each new vertex produces one [`TearEvent`](abi.blood) and a pair of opposite [coupling impulses](../sim_core/coupling.blood). The [uniform-load test](ipc_cloth_tests.blood) checks equality at 16 N/m and a three-edge break with four appended vertices just below that strength.

Set `capture_substeps` to retain converged positions and velocities in `history` for the latest tick. A sample with a split also holds the positions and velocities immediately after opening. Capture is off by default.

The [C43 CPU fixture](../cli/torture_tear.blood) pulls a 20 by 28 sheet by 35 mm across a 19/28 m span. The nominal strain is 5.16%. With a warp stiffness of 64 N/m, the two half-cell triangles predict 1.65 N/m at uniform extension. The paired strengths are 0.8 and 3.6 N/m. To [calibrate the fixture](../cli/torture_tear_tests.blood), compare two substeps per tick with four near rupture. Check the 10% limit locally on both sides of the split. Nominal extension alone misses the transient peak. The [fracture checks](../cli/torture_tear_fracture.blood) verify connectivity and conservation, and [independent sweeps](../cli/torture_tear_sweeps.blood) check vertex-face and edge-edge motion.

### Planar seam inputs

[`planar_seam_upload`](ipc_kernels_upload.blood) accepts the initial C43 sheet at either strength. It validates the complete rest mesh, material, contact parameters, masses and zero velocities before indexing any faces. It rejects a previous solve, a folded sheet or a mixed-strength seam. The four little-endian arrays contain 2,400 substep jobs, 560 rest nodes, 1,026 faces and 560 incident-face lists. Both jobs for a tick carry the same absolute grip target. Pinning ends at tick 436. The [packing tests](ipc_kernels_upload_tests.blood) check every drive sample and all incidences.

## Offline verification

Run the CPU torture suite without a GPU or host capabilities:

```sh
blood --frozen test pkg/deformable
```
