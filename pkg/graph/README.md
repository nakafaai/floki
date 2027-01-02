# Procedural geometry and stages

`floki_graph` is the Pure Blood procedural scene library for room building, built-in study worlds, solid modeling and mesh editing, layered stage composition, incremental `CookCache` evaluation, zero-copy BLAS/TLAS refit planning, 10M-instance LOD, physical box placement, generic SoA ECS, and Large World Coordinates World Partition.

- **Capabilities (`package.blood`):** `caps: []` (`test_caps: [.Fs]`).
- **Dependencies:** `math` (`.Blood`), `abi` (`.Blood`), `floki_core`, `floki_math`, `floki_ink`.
- **Canonical guides:** [scene plans](../../docs/scene-plan.md), [CLI guide](../cli/README.md), [light plate example](../cli/light_plate_tests.blood).

## Module map

| Area | Modules | Purpose |
| --- | --- | --- |
| Rooms and study worlds | [`world.blood`](world.blood), [`manifest.blood`](manifest.blood) | `floki_graph.world.build_room`/`audit`, in-memory `calibration_studio()`, `block_study()`, `builtin_world(spec)` |
| Dual-lens projection | [`camera/projection.blood`](camera/projection.blood), [`camera/opening.blood`](camera/opening.blood), [`camera/aperture.blood`](camera/aperture.blood), [`camera/sight.blood`](camera/sight.blood), [`camera/support.blood`](camera/support.blood), [`camera/volume.blood`](camera/volume.blood) | `ArtCamera.from_lens_pair`, `art_depth_clip`, axial `ArtSpace.depth` vs sightline distance |
| Solids and mesh edits | [`mesh.blood`](mesh.blood), [`extrude.blood`](extrude.blood), [`cut.blood`](cut.blood), [`binding.blood`](binding.blood), [`edge_edit.blood`](edge_edit.blood), [`subdivision.blood`](subdivision.blood), [`sculpt.blood`](sculpt.blood) | `extrude`, `box_mesh`, `clip_mesh`, `SopMesh.fan_root`, `GraphId`/`binding` digests, `MeshEdit` split/join/bevel/subdivide/sculpt |
| Stage, scatter, and cook | [`stage.blood`](stage.blood), [`compose.blood`](compose.blood), [`scatter.blood`](scatter.blood), [`plan.blood`](plan.blood), [`cook.blood`](cook.blood), [`dependencies.blood`](dependencies.blood), [`operators.blood`](operators.blood), [`timeline.blood`](timeline.blood) | Layered prim composition (in-memory profile, no external OpenUSD), `scatter`, 240 Hz `plan_cook`, bounded `CookCache` |
| GPU refit and 10M LOD | [`blas_refit.blood`](blas_refit.blood), [`instancing.blood`](instancing.blood) | Zero-copy `BlasRefitPlanner` (`host_readback_bytes == 0`), 64 B `GpuInstanceDesc`, `HierarchicalInstanceWorld`, HLSL/Metal `floki_instanced_cull_lod` |
| Placement, ECS, LWC | [`placement/solid.blood`](placement/solid.blood), [`world_ecs/world.blood`](world_ecs/world.blood), [`world_ecs/components.blood`](world_ecs/components.blood), [`world_ecs/transforms.blood`](world_ecs/transforms.blood), [`world_ecs/relationships.blood`](world_ecs/relationships.blood), [`world_ecs/commands.blood`](world_ecs/commands.blood), [`world_partition.blood`](world_partition.blood) | `LocalBox` / `place_boxes` / `bearing_on`, SoA `WorldEcs`, non-fragmenting `RelIndex`, `WorldCommandBuffer`, `i64` mm `CellCoord` / `WorldPartition` |

## Build a room

The [room builder](world.blood) lives in `floki_graph.world` (update legacy `floki_world` references to `floki_graph.world`). Given a `floki_graph.SetRoom`, build and audit geometry directly in Blood:

```blood
let geometry = floki_graph.world.build_room(room)?
let gate = floki_graph.world.audit(room, geometry)
```

For disk-free tests and presets, [`manifest.blood`](manifest.blood) provides `calibration_studio()`, `block_study()`, and `builtin_world(spec)` (`"builtin:calibration-studio"`, `"preset:calibration-studio"`, `"preset:room"`, `"builtin:block-study"`, `"preset:block-study"`).

## Modeling, stage cooking, and GPU instancing contracts

- **Dual-lens projection (`camera/`):** Construct `ArtCamera.from_lens_pair(pair, format)` from [`../math/camera/lens.blood`](../math/camera/lens.blood) and run `art_depth_clip` before projecting vertices. Axial `ArtSpace.depth` differs off-axis from `ContactShape.ray_depth` measured from `ArtCamera.world_eye()`.
- **Solids and edits (`mesh.blood`, `extrude.blood`, `cut.blood`, `edge_edit.blood`):** `extrude` requires counterclockwise convex profiles in metres; `clip_mesh` seals convex single-rim cuts and rejects open/misoriented meshes. `SopMesh.fan_root` pins deterministic triangulation winding shared with [GLB export](../interop/README.md#export-an-edited-polygon-mesh-to-glb). Use `binding` content digests for exact revision checks; stale sculpt strokes fail after topology changes.
- **Layered stage and `CookCache` (`stage.blood`, `plan.blood`, `cook.blood`):** Asset/shot/session layers resolve later opinions first within a strength class while retaining provenance. `plan_cook` validates 240 Hz intervals, typed ports, and acyclicity (including disconnected cycles). Material edits update bindings while keeping collision bounds cached; failed slices publish no partial state.
- **Zero-copy BLAS refit and 10M-instance LOD (`blas_refit.blood`, `instancing.blood`):** `BlasRefitPlanner` coalesces `DirtyVertexSpan`s into 48 B `GpuBlasRefitJob` schedules, forces immediate `Rebuild` on topology mutation (cloth tear, rigid fracture) and periodic rebuilds on AABB bloat, and guarantees zero host readback. `HierarchicalInstanceWorld` streams 10M+ instances via `VirtualInstanceTile` descriptors and Pure Blood HLSL/Metal `floki_instanced_cull_lod`.

## Placement, SoA ECS, and World Partition

- **Physical solid placement ([`placement/solid.blood`](placement/solid.blood)):** `world.place_boxes(parts, datum, tolerance_m)` propagates transforms relative to a nearby integer millimetre datum and rejects duplicate IDs, shear, or f32 corner spacing exceeding `tolerance_m`. Specify each board of a hollow case separately and re-check `item.bearing_on(shelf)` after any motion.
- **Generic SoA ECS (`world_ecs/`):** `WorldEcs` stores `TransformMm` (`i64` mm LWC + unit `Quat` + `Vec3`), exact 3x3 `WorldAffineMm`, `BoundsMm`, `MeshRef`, `MaterialRef`, `RigidTag`, `TriggerVolume`, `WorldLight`, `AudioEmitter`, and `CustomTag` in contiguous SoA columns indexed by generational `EntityId` and `floki_core.StableId`. `RelIndex` (`non_fragmenting_childof`) tracks parent-child order without migrating children across archetypes. Stage edits with `WorldCommandBuffer.extend_checked` (validates full hierarchy acyclicity and `i64` mm range before mutating live state; re-validates on flush).
- **World Partition ([`world_partition.blood`](world_partition.blood)):** `CellCoord` spatial hashes cover `+-9.2B km` with half-open `[min, max)` bounds (`cell_bounds_half_open_mm` handles `i64.MIN`/`i64.MAX` edge cells), floating-origin `to_camera_relative_m` / `world_affine_to_camera_relative`, and bounded-budget `CellState` (`Unloaded`, `Queued`, `Resident`, `Evicting`) hysteresis streaming via `sync_from_ecs`.

## Verification

Run from the workspace root:

```sh
blood --frozen test pkg/graph/mesh_tests.blood pkg/graph/edge_edit_tests.blood pkg/graph/refinement_tests.blood
blood --frozen test pkg/graph/stage_tests.blood pkg/graph/plan_tests.blood pkg/graph/cook_tests.blood
blood --frozen test pkg/graph/instancing_tests.blood
blood --frozen --read-only-store test pkg/graph/world_ecs pkg/graph/world_partition_tests.blood --engine native
```
