# Procedural geometry and stages

Build a scene directly in Blood from geometry, layers and timed edits. The [light plate example](../cli/light_plate_tests.blood) constructs a solid and assigns its material without parsing a world file. The [CLI](../cli/README.md) also accepts serialized manifests for the room and shot evaluator.

## Run the Tide Tower simulation

Use the [game API](../../docs/tide-tower.md) to advance a world with fixed ticks, stream pages by stable ID, submit input transitions and replay a saved game. Saves use the current schema version 2: `TideGame.save` rejects every other version and `TideGame.load` accepts only schema 2 bytes, rejecting version 1 captures without migration. Its [scheduler](game_schedule.blood) orders conflicting components. A [viewport](../render/tide_view.blood) consumes owned snapshots. The desktop view can ask for [distant objects](game_distance.blood) from admitted pages outside the collision working set. These poses share the live mechanism projection. They never allocate new collision handles or enter a save.

An owned [frame object](game_frame.blood) applies pitch around X before roll around Z. The game produces zero roll. The desktop view uses roll for the [rotor assembly](../render/tide_equipment.blood) in its own snapshot.

Read [`TideGame.support()`](game_support.blood) or `GameFrame.support` for the stable ID and surface carrying the player's feet at the last physics step. The rendered player pose may be interpolated. The contact always comes from the authoritative simulation. A fall, retry or unavailable supporting page gives no contact. [Seam tests](game_support_tests.blood) cover both edges of the bridge and all three floor materials.

Use `game.walls(cell)` at setup to fit rails and gate stops to a page. The returned list contains the original wall templates even when the page is absent. Check admission separately before drawing.

## Build a room

The [room builder](world.blood) lives in `floki_graph.world` so the same declarations work in this workspace and in a consumer that pins `pkg/graph` by Git revision. Update old `floki_world` references to `floki_graph.world`. The serialized recipe and the generated geometry are unchanged.

Given a `floki_graph.SetRoom` called `room`, build the geometry once and audit the result against the recipe.

~~~blood
let geometry = floki_graph.world.build_room(room)?
let gate = floki_graph.world.audit(room, geometry)
~~~

The [room tests](graph_tests.blood) compare repeated builds and exercise the texture and clutter requirements.

## Built-in Pure Blood study worlds

[`graph.blood`](graph.blood) provides typed in-memory `WorldManifest` constructors and lookup without disk I/O or JSON parsing:

- `calibration_studio()` constructs the two-shot calibration studio world (`wide` and `detail`) with one mannequin actor, one wind directive, one gauge-block prop and one sync-tick cue at tick 90.
- `block_study()` constructs the neutral single-shot tracking study using `floki_core.gray_steps()`.
- `builtin_world(spec)` resolves `"builtin:calibration-studio"`, `"preset:calibration-studio"`, `"preset:room"`, `"builtin:block-study"` and `"preset:block-study"`, returning `.None` for unrecognized names.

## Project a room through both lenses

Use one [lens pair](../math/camera/lens.blood) for the world camera. Build each [art camera](camera/projection.blood) with `ArtCamera.from_lens_pair(pair, format)` and pass the world polygon through `art_depth_clip` before projecting its vertices. The [plane clipper](camera/opening.blood) emits a vertex on the plane once. This keeps the clipped boundary free of repeated intersections.

Use `ArtSpace.depth` for the axial depth used in projection and `ContactShape.ray_depth` for distance along a sightline from `ArtCamera.world_eye()`. They differ off the optical axis. The [two-format tests](camera/depth_clip_tests.blood) exercise both planes, displaced optics and a rolled view.

## Construct a solid

Use [`extrude`](extrude.blood) to turn a counterclockwise, convex profile into an indexed solid. [`box_mesh`](extrude.blood) accepts room slabs and boxes. Positions use metres. Each [mesh](mesh.blood) stores logical point and face identifiers, origin IDs, point weights, per-face styles and per-corner UVs and creases. Moving a profile knot keeps its logical identity.

[`clip_mesh`](cut.blood) intersects the solid with a plane, interpolates split edges and creates a sealed cap with its own face style. The supported profile is a convex cut with one rim. Open, orphaned or misoriented geometry fails validation.

`GraphId.from_stable` and `GraphId.stable` preserve both 64-bit words across the graph boundary. A [geometry binding](binding.blood) carries the provider ID, mesh ID, bounds and content digest. Use the digest when checking an exact revision. Vertex and GPU buffer indices can change when a mesh is rebuilt.

Run `blood test pkg/graph/mesh_tests.blood` for geometry validation, material transfer, placement and cut volume.

For a validated polygon, [SopMesh.fan_root](mesh.blood) returns the corner with the smallest full point ID. Topology records, rasterization and [GLB projection](../interop/README.md#export-an-edited-polygon-mesh-to-glb) follow the same winding from that corner. Pass each ordered triple of point IDs to `MeshFace.triangle_id`. Moving a point changes the binding digest while preserving the identities of triangles with the same face and points.

## Refine and replay edits

[`MeshEdit`](edge_edit.blood) applies an edge split, join, local planar bevel, [subdivision](subdivision.blood) or [sculpt stroke](sculpt.blood). Use the same operation ID when replaying the same edit. Preserve per-corner attributes at UV seams. A stroke addresses the expected topology and carries a mask. Applying it after a connectivity change fails.

Run `blood test pkg/graph/edge_edit_tests.blood pkg/graph/refinement_tests.blood` for round trips, crease rules, local identity and stale stroke rejection.

## Compose layers

Author [prim properties](stage.blood) in asset, shot and session layers. Within a strength class, later inputs win. [Composition](compose.blood) retains the source of each resolved field. Keep variants, inherited values, references, specialization and explicitly loaded payloads separate from the authored layers.

The stage is an in-memory Floki profile. It does not resolve external OpenUSD files. [Surface scatter](scatter.blood) produces stable weighted instances tied to their prototype bindings. Use `blood test pkg/graph/stage_tests.blood` to check conflicting opinions, cycles and payload budgets.

## Evaluate edits over time

Pass typed nodes, root IDs and a half-open interval of 240 Hz ticks to [`plan_cook`](plan.blood). Wire by input slot. Overlay expects weak then strong inputs. A plan rejects type mismatches, missing ports, overlapping edits and cycles, even if a cycle is disconnected from the requested roots.

Keep a bounded [`CookCache`](cook.blood) between calls. `cache.cook(plan)` returns one slice per interval of constant inputs. Include each mesh provider among the roots when resolving `slice.geometry(binding)`. A material edit changes the binding while allowing unchanged collision bounds to stay cached. A failed slice publishes no partial update. The entry cap limits retained history. Working memory also depends on live slices and mesh sizes.

Run `blood test pkg/graph/plan_tests.blood pkg/graph/cook_tests.blood` to exercise ordered ports, interval boundaries, partial recomputation and rollback.

## Zero-copy in-VRAM BLAS/TLAS refit and 10M-instance LOD

- **Zero-copy acceleration structure refit (`blas_refit.blood`):** `BlasRefitPlanner` maps device-local VRAM `SimBufferHandle` buffers directly to 48-byte `@repr(C)` `GpuBlasRefitJob` schedules with coalesced `DirtyVertexSpan` tracking, hysteresis-guarded `Refit` vs `Rebuild` selection (forcing immediate `Rebuild` on topology mutations such as cloth tearing or rigid fracture, and periodic rebuilds on excessive AABB bloat or refit streaks), and strict zero host readback enforcement (`host_readback_bytes == 0`).
- **10M-instance hierarchical LOD (`instancing.blood`):** `GpuInstanceDesc` (64-byte `@repr(C)` ABI), `ViewFrustum`, `LodThresholds`, `HierarchicalInstanceWorld`, and Pure Blood HLSL (`cs_5_1` / `cs_6_0`) + Metal 3 compute shaders (`floki_instanced_cull_lod`) scale procedural foliage, crowd, and debris worlds to 10,000,000+ instances via compact `VirtualInstanceTile` descriptors within strictly bounded resident memory.

Run `blood test pkg/graph/instancing_tests.blood` to verify ABI layouts, zero-copy refit hysteresis, and the 10,000,000-instance streaming cull and LOD suite.

## Measure solid parts in one frame

Give each physical box its own transformed entity and nonzero contact owner.
Specify full local edge lengths and a center offset in metres with
[`LocalBox`](placement/solid.blood). Call `world.place_boxes(parts, datum, tolerance_m)`
with one nearby integer millimetre datum. The call propagates the hierarchy
and preserves input order. It rejects duplicate identities, missing transforms,
invalid extents, unrepresentable shear and corner conversion errors above the
requested metre tolerance. Floating-point spacing at the center, half sizes
and corners must also meet that tolerance, even on an exactly representable
grid point. The conversion check starts from the propagated
affine transform. It cannot recover submillimetre detail lost to integer
translations. Keep fine offsets local.

Use the returned `shape` for the plan and contact queries. A placed box
reports its immediate parent, physical edge lengths and solid volume.
For a box on a shelf, call `item.bearing_on(shelf)` and inspect the minimum
and maximum gaps, edge margin and contact area before accepting the pose.
Check every candidate again after motion. Support is independent of parenting.
The [cabinet tests](placement/solid_tests.blood) cover a turned shelf and a
book that rises, sinks or hangs over an edge. For a hollow case, specify each
solid board separately. A box enclosing the case would fill the opening.
Curved props need their own shape queries and load checks.

## Generic SoA ECS, non-fragmenting hierarchy, and World Partition

Use `WorldCommandBuffer.extend_checked(world, additions)` to stage commands before committing other effects. It checks the entire queue against the current world and preserves earlier commands on failure. Validation follows the final parent edges through non-spatial groups and composes local transforms before accepting the batch. A move can fail if it puts an unchanged descendant outside the signed 64-bit millimetre range. Even an empty queue checks the hierarchy so a host can stage events without a later propagation failure. [Flushing](world_ecs.blood) checks the queue again, because the world may have changed since staging.

- **Generic SoA Archetype ECS (`world_ecs.blood`):** `WorldEcs` provides generational `EntityId` handles, a `floki_core.StableId` persistence index, and `ArchetypeKey` bitmasks over `TransformMm` (`i64` millimetre Large World Coordinates plus unit `Quat` and `Vec3`), exact `3x3` linear world maps (`WorldAffineMm` / `world_linears`), `BoundsMm`, `MeshRef`, `MaterialRef`, `RigidTag`, `TriggerVolume`, `WorldLight`, `AudioEmitter`, and `CustomTag` stored in separate contiguous Structure-of-Arrays columns. `WorldCommandBuffer` validates all spawns, despawns, transforms, and final planned hierarchy acyclicity before mutating any live state, detaching affected edges before attaching final edges atomically in deterministic `StableId` order. Hierarchical propagation composes full `3x3` linear maps parent-first (`M_world = M_parent * (R_local * diag(S_local))`), keeps exact `i64` integer translation fast-paths for identity and signed axis permutations, and normalizes accepted quaternions before rotating translations. Existing `TideGame` (`game_ecs.blood`) APIs stay intact.
- **Non-fragmenting relationships (`ecs_rel.blood`):** `RelIndex` (`non_fragmenting_childof`) tracks parent-child edges, ordered children, cycle rejection, and two-phase atomic reparent batches (`apply_reparent_batch`) outside `ArchetypeKey`, enabling hierarchical `WorldEcs.propagate_transforms` without moving child entities out of their contiguous SoA archetype chunk.
- **Large World Coordinates World Partition (`world_partition.blood`):** `CellCoord` spatial-hash grids operate safely across `+-9.2B km` (`i64` mm) with half-open `[min, max)` cell bounds (`cell_bounds_mm` for interior cells, `cell_bounds_half_open_mm` for full-domain clipped bounds including `i64.MIN` and `i64.MAX` partial edge cells) and floating-origin `to_camera_relative_m` / `world_affine_to_camera_relative` preserving sub-millimetre precision millions of kilometres from origin. `WorldPartition` drives deterministic `CellState` (`Unloaded`, `Queued`, `Resident`, `Evicting`) hysteresis rings with bounded per-tick load and unload budgets and deterministic actor-to-cell migration (`sync_from_ecs`).

Run `blood --frozen --read-only-store test pkg/graph/world_ecs_tests.blood pkg/graph/world_partition_tests.blood pkg/graph/game_ecs_tests.blood --engine native` to verify SoA archetype non-fragmentation, hierarchical LWC propagation, cell streaming budgets, and Tide Tower parity.

