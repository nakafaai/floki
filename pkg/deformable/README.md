# Floki deformable

`floki_deformable` is the canonical 100% Pure Blood library package for Floki's high-density deformable simulation suite: dual-mode cloth (0-ULP realtime XPBD + cinema-grade Barrier-IPC anti-interpenetration cloth with physical edge tearing), tetrahedral volume-preserving Stable Neo-Hookean muscle and flesh soft bodies, and quaternion-framed Cosserat elastic rod hair and fur.

It declares zero host capabilities (`caps: []`), zero FFI imports, and zero `std.Unsafe`, building directly on `abi`, `floki_core`, `floki_math`, `floki_sim_core` (IPC barrier, swept-CCD broadphase, and two-way momentum coupling ledger), and `floki_cloth_xpbd` (0-ULP fast mode) with zero solver duplication.

## Exports

- **Cross-backend GPU ABI (`abi.blood`):** `@repr(C) @derive(Copy, Eq, abi.C, abi.Metal, abi.Hlsl)` records with exact 4-byte scalar layouts and little-endian codecs: `DeformableNode` (48 B), `TetElement` (64 B), `CosseratSegment` (64 B), `TearEvent` (48 B), and `DeformableDispatchParams` (48 B), alongside `c_header()`, `hlsl_header()`, and `metal_header()`.
- **Pure Blood GPU compute shaders (`shaders.blood`):** standalone C11 header (`DEFORMABLE_C_HEADER`), HLSL ABI header (`HLSL_DEFORMABLE_ABI_HEADER`), Direct3D 12 `cs_5_1`/`cs_6_0` compute kernels (`HLSL_TET_NEO_HOOKEAN_SRC`, `HLSL_COSSERAT_ROD_SRC`), and Metal 3 compute translation unit (`MSL_DEFORMABLE_SRC`).
- **Dual-mode cloth and physical tearing (`ipc_cloth.blood`):** `ClothMode` (`FastXpbd0Ulp` delegating directly to `floki_cloth_xpbd` with 0-ULP parity, and `HeroBarrierIpc`), anisotropic Baraff-Witkin stretch/shear + discrete dihedral bending, `floki_sim_core` logarithmic barrier + swept-CCD broadphase + continuous time-of-impact (`ccd_toi`) step clamping, independent `count_crossings` verifier, and mass/momentum-conserving edge tearing emitting `TearEvent` and `CouplingImpulse` records.
- **Tetrahedral soft bodies (`tet_soft.blood`):** 3D Stable Neo-Hookean FEM (`Young's modulus` Pa, `Poisson's ratio`, density `kg/m^3`, deformation gradient `F`, `J = det(F)`, shifted Lame parameters `mu`/`lambda`) with implicit projected-Newton integration, strict inversion protection (`det(F) > 0`), volume preservation, and `floki_sim_core` barrier contact + two-way `CouplingImpulse` emission on `PhysicsChannel.SoftBody`.
- **Cosserat elastic rod hair and fur (`cosserat_hair.blood`):** unit-quaternion Cosserat rod segments with stretch/shear and Darboux bend/twist stiffness, kinematic moving root attachment, aerodynamic drag, wetness mass scaling, solid obstacle barrier contact, and two-way `CouplingImpulse` emission on `PhysicsChannel.Hair`.

## Solve transverse cloth contact

A [layer grid](layer.blood) tracks normal motion on registered material charts. Fixed folds and opposing panels share a contact normal. The solve preserves sheet ordering and limits stretch on each link. It assumes correspondence in the tangent plane, so it cannot model arbitrary sliding. The [device kernels](layer_kernels.blood) advance one tick at a time and preserve the last completed state across batches.

## Physical seam tearing

[`IpcCloth.step_tick`](ipc_cloth.blood) solves at 240 Hz. Every substep interpolates pins from their positions at the start of the tick. The solver checks the prescribed segment before the Newton solve, including motion between clear endpoints. If continuous collision detection cannot certify the full pin path, the tick fails with `ipc_cloth.pin_path`. The solver computes swept bounds and contact margins in binary64, then rounds the bounds outward for the binary32 [sort-and-sweep pass](../sim_core/broadphase.blood). The crossing count at tick boundaries computes fresh bounds from the current vertices.

Each substep measures the separating force from both incident triangles **before** changing any edge. An edge breaks only when the mean outward force divided by its rest length strictly exceeds its strength in N/m. A crack advances from an exposed tip along the ordered seam strip. Both faces of an intact edge keep their shared vertices. A loaded run bounded by intact edges at both ends is tested again on the next substep.

Each failed edge emits at least one [`TearEvent`](abi.blood). Each appended vertex has one event and one pair of opposite [coupling impulses](../sim_core/coupling.blood). The solver validates the full fracture batch before changing connectivity or the caller's ledger.

At each tip the solver starts from the right face and follows the surviving hinges incident to that vertex. This keeps the connected faces together when the sheet bends across the seam plane.

Set `capture_substeps` to retain converged positions and velocities in `history` for the latest successful tick. A sample with a split also holds the positions and velocities immediately after opening. Capture is off by default. A failed tick restores vertex state, connectivity, event IDs and the incoming ledger, even after an earlier substep opened a seam. The [regression tests](ipc_cloth_tests.blood) cover a bent strip, crossing layers, ledger exhaustion and a retry from the original pin positions.

The [C43 CPU fixture](../cli/torture_tear.blood) pulls a 20 by 28 sheet by 35 mm across a 19/28 m span. The nominal strain is 5.16%. With a warp stiffness of 64 N/m, the two half-cell triangles predict 1.65 N/m at uniform extension. The paired strengths are 0.8 and 3.6 N/m. The [calibration tests](../cli/torture_tear_tests.blood) compare two substeps per tick with four on the same pin path through tick 125. Both resolutions open the weaker seam at tick 106. Check the 10% limit locally on both sides of the split. Nominal extension alone misses the transient peak. The [fracture checks](../cli/torture_tear_fracture.blood) verify connectivity and conservation. The [independent sweeps](../cli/torture_tear_sweeps.blood) retain the [verifier's 0.1 nm contact margin](../verify/torture_metrics.blood) for vertex-face and edge-edge motion.

## Offline verification

Run the CPU torture suite without a GPU or host capabilities:

```sh
blood --frozen test pkg/deformable
```
