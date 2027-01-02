# Floki deformable

`floki_deformable` is the Pure Blood deformable simulation library for dual-mode cloth (0-ULP realtime XPBD and cinema Barrier-IPC with physical seam tearing), tetrahedral Stable Neo-Hookean soft bodies, finite-cell volume presses, and Cosserat elastic rod hair.

- **Capabilities (`package.blood`):** `caps: []` (zero host capabilities, zero FFI, zero `std.Unsafe`).
- **Dependencies:** `math` (`.Blood`), `abi` (`.Blood`), `floki_core`, `floki_math`, `floki_sim_core` (IPC barrier, swept-CCD broadphase, `CouplingLedger`), `floki_cloth_xpbd` (shared 0-ULP fast mode).
- **Guides:** [ADR 0004](../../docs/adr/0004-gpu-unified-physics.md), [measured benchmarks](../../docs/benchmarks.md).

## Module map

| Area | Modules | Purpose |
| --- | --- | --- |
| ABI and shaders | [`abi.blood`](abi.blood), [`shaders.blood`](shaders.blood) | `@repr(C)` `DeformableNode` (48 B), `TetElement` (64 B), `CosseratSegment` (64 B), `TearEvent` (48 B), `DeformableDispatchParams` (48 B); C11/HLSL/Metal kernels |
| Cloth and IPC tearing | [`ipc/cloth.blood`](ipc/cloth.blood), [`ipc/crossings.blood`](ipc/crossings.blood), [`ipc/energy.blood`](ipc/energy.blood), [`ipc/upload.blood`](ipc/upload.blood), [`ipc/kernels.blood`](ipc/kernels.blood), [`ipc/read.blood`](ipc/read.blood), [`ipc/replay.blood`](ipc/replay.blood) | `ClothMode` (`FastXpbd0Ulp`/`HeroBarrierIpc`), Baraff-Witkin stretch/shear/bend, swept crossing audits, seam tearing, planar IPC GPU kernels/replay |
| Contact, drape, layers | [`contact/events.blood`](contact/events.blood), [`contact/distance.blood`](contact/distance.blood), [`drape/mesh.blood`](drape/mesh.blood), [`fracture/panel.blood`](fracture/panel.blood), [`fracture/stream.blood`](fracture/stream.blood), [`impact.blood`](impact.blood), [`impact_kernels.blood`](impact_kernels.blood), [`layer.blood`](layer.blood), [`layer_kernels.blood`](layer_kernels.blood) | Cubic/sextic swept contact roots, drape fixtures, fracture panels, thin impact sheets, registered sheet contact |
| Finite cells and Schwarz | [`cell/surface.blood`](cell/surface.blood), [`cell/lattice.blood`](cell/lattice.blood), [`cell/embedding.blood`](cell/embedding.blood), [`cell/layout.blood`](cell/layout.blood), [`schwarz/partition.blood`](schwarz/partition.blood), [`schwarz/assembly.blood`](schwarz/assembly.blood), [`schwarz/packing.blood`](schwarz/packing.blood), [`schwarz/serialization.blood`](schwarz/serialization.blood) | Generalized-winding finite-cell tet embedding (<= 128 cells/axis, 2M total) and two-level overlapping Schwarz preconditioner (<= 16 patches x 32 nodes) |
| Volume press | [`press/rest.blood`](press/rest.blood), [`press/upload.blood`](press/upload.blood), [`press/program.blood`](press/program.blood), [`press/relax.blood`](press/relax.blood), [`press/correction.blood`](press/correction.blood), [`press/observation.blood`](press/observation.blood) | Stable Neo-Hookean 8-color vertex-block relaxation, two-level Armijo correction, `PressSolid.observe` |
| Bend, untangle, hair | [`bend/hinges.blood`](bend/hinges.blood), [`bend/upload.blood`](bend/upload.blood), [`untangle/winding.blood`](untangle/winding.blood), [`untangle/patch.blood`](untangle/patch.blood), [`untangle/upload.blood`](untangle/upload.blood), [`cosserat_hair.blood`](cosserat_hair.blood), [`hair/layout.blood`](hair/layout.blood), [`hair/upload.blood`](hair/upload.blood) | Isometric/curved bending hinges, fast winding repair, local contour untangle, offline and GPU Cosserat rods |
| Tetrahedral soft bodies | [`tet/soft.blood`](tet/soft.blood), [`tet/kernels.blood`](tet/kernels.blood), [`tet/pack.blood`](tet/pack.blood), [`tet/source.blood`](tet/source.blood) | Projected-Newton Stable Neo-Hookean FEM (`TetSoftBody`, `det(F) > 0`) and explicit `TetDynamics` / `TetBatch` |

## Embedded finite cells and Schwarz preconditioner

- **Finite-cell embedding ([`cell/embedding.blood`](cell/embedding.blood), [`cell/layout.blood`](cell/layout.blood)):** Shells must be closed and outward-facing. Subcell sampling (`1..=8`/axis) scales the five tetrahedra per occupied cell and splits shared corners across disconnected components. Validate supplied buffers with `FiniteCellGpuMesh.validate`.
- **Two-level Schwarz ([`schwarz/partition.blood`](schwarz/partition.blood), [`schwarz/assembly.blood`](schwarz/assembly.blood)):** Up to 16 overlapping patches (<= 16 owned vertices, 32 total/patch; dense rest ceiling `768 x 768` `f64`). Each core needs three non-collinear vertices for 6 rigid coarse modes; every rounded Cholesky pivot squared must exceed 32 binary32 epsilons times its original diagonal.

## Check a volume press

[`PressSolid.embed`](press/rest.blood) binds virtual nodes, lumped mass, and embedded skin from a finite-cell mesh and assembles the rest stiffness once (excluding moving platen barriers). Pass 240 Hz platen height pairs to [`PressSolid.upload`](press/upload.blood) (up to 1,920 ticks; planes separated by `> 2x` contact margin).

### Inspect the embedded stroke

The [resident program](press/program.blood) runs up to 24 sweeps of [8-color vertex-block relaxation](press/relax.blood) plus a [two-level correction](press/correction.blood) (up to 24 halvings, Armijo `0.0001`; rejection preserves relaxed state).

The [device trials](../cli/press/device_tests.blood) compress a 200 mm cube (125 nodes, 320 tets, 8 skin vertices) on 48-tick cubic `3t^2 - 2t^3` ramps with a 4-tick hold:

- **Specimen height trial:** bottom `-1 mm`, top `201 -> 53 -> 201 mm` (2 mm band, 100 ticks) targeting 50 mm height.
- **Platen gap trial:** bottom `0 mm`, top `200 -> 50 -> 200 mm` (1 mm band, 101 ticks), checking [ADR 0004](../../docs/adr/0004-gpu-unified-physics.md#implementation-and-acceptance-order) with binary32 fixture pins in [`../cli/press/fixture_tests.blood`](../cli/press/fixture_tests.blood).

[`PressSolid.observe`](press/observation.blood) enforces residuals `<= 0.00001 + 0.001 * ||rhs||_2`, 1 um integration accuracy, `det > 0.5` during hold/release, hold height error `< 2 mm`, volume error `< 5%` hold / `< 3%` release, and rebound `> 150 mm` (`> 2.5x` compressed). CPU step refinement (`101/202/404`) lives in [`press/compression_tests.blood`](press/compression_tests.blood).

## Cloth crossings, tearing, and curved fabric

- **Crossings and CCD ([`ipc/crossings.blood`](ipc/crossings.blood), [`contact/events.blood`](contact/events.blood)):** `count_crossings` pairs exact predicates from [`../math/geometry/predicates.blood`](../math/geometry/predicates.blood) with a 1 nm proximity guard. `count_swept_crossings` isolates moving vertex-face, edge-edge, and sphere-offset roots in `f64` and returns `first_toi`.
- **Dual-mode cloth and tearing ([`ipc/cloth.blood`](ipc/cloth.blood)):** `FastXpbd0Ulp` delegates to `floki_cloth_xpbd`; `HeroBarrierIpc` solves at 240 Hz, validates pin segments (`ipc_cloth.pin_path`), rounds `f64` swept bounds outward for [`../sim_core/broadphase.blood`](../sim_core/broadphase.blood), tears exposed seam edges only when mean outward force per rest length exceeds strength (N/m), and rolls back state/topology/impulses atomically on failure. Keep drape normals and wind dot products in f32 (`ClothVec3.cross`, `cloth_dot_f32`) for bit-exact CPU/GPU parity.
- **Planar IPC compute ([`ipc/upload.blood`](ipc/upload.blood), [`ipc/kernels.blood`](ipc/kernels.blood), [`ipc/replay.blood`](ipc/replay.blood)):** `planar_seam_hlsl`/`planar_seam_metal` run `floki_ipc_planar_seam` (`128 x 1 x 1` group per 1/480 s substep, 28 cells/m, no fast-math) for the [C43 tear fixture](../cli/torture/tear/trial.blood). Verify full histories in order with `PlanarSeamReader.new(cloth)` -> `read` -> `finish` against `f64` `IpcCloth.step_tick`.
- **Impact sheets, layers, and explicit tet recovery:** [`impact.blood`](impact.blood)/[`impact_kernels.blood`](impact_kernels.blood) sweep transverse sheets; [`layer.blood`](layer.blood)/[`layer_kernels.blood`](layer_kernels.blood) preserve sheet ordering without arbitrary sliding; [`tet/pack.blood`](tet/pack.blood)/[`tet/source.blood`](tet/source.blood) dispatch `floki_tet_force`, `floki_tet_predict`, and `floki_tet_resolve` with inter-stage barriers.

### Upload a fabric solve

| Operation | Device inputs and contract |
| --- | --- |
| [`BendMesh.upload`](bend/upload.blood) | Positions (m), probe, mobility (m/N; zero pins vertex). Evaluates gradients and stiffness product per sweep (no inertia/gravity). |
| [`WindingMesh.upload`](untangle/upload.blood) | Closed outward collider with preorder subtree escapes. Projects interior points by clearance (m) via exact winding; on-surface queries fail. |
| [`contour_upload`](untangle/patch.blood) | Local patch of `<= 64` disjoint face pairs; relaxes contour length locally (does not certify global crossing-free sheets). |
| [`WarpLaneHair.upload`](hair/upload.blood) | Strands sorted by descending segment count, input-order root targets, and drive. Runs 12 projection passes/240 Hz tick with optional skin plane; offline obstacle barriers stay in [`cosserat_hair.blood`](cosserat_hair.blood). |

Run strand time-step checks via [`../cli/fabric/refinement_tests.blood`](../cli/fabric/refinement_tests.blood) and [CPU time-step checks](../cli/README.md#compare-cpu-time-steps).

## Offline verification

```sh
blood --frozen test pkg/deformable
```
