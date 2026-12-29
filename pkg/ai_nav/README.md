# Recast/Detour navigation, RVO2/ORCA crowds, RTS Flow Fields, and Decision AI

`floki_ai_nav` is a Layer 4 zero-capability (`caps: []`) Pure Blood library providing end-to-end 3D navigation mesh generation, runtime hierarchical pathfinding, multi-agent collision avoidance, 100k-unit RTS flow fields, and a full Decision AI suite built on `floki_core`, `floki_math`, and `floki_graph`.

## Recast-class voxel-to-polygon NavMesh builder

[recast.blood](recast.blood) converts arbitrary 3D triangle soup (`[floki_math.Triangle]` or area-labeled `[NavTriangle]`) into a convex polygon `NavMesh`:

- **Voxel Heightfield (`Heightfield`):** Exact Sutherland-Hodgman 3D triangle rasterization into sorted vertical spans `(min_y, max_y, area)` with slope filtering (`normal.y >= cos(agent_max_slope_rad)`), overhead clearance filtering (`filter_walkable_low_height_spans`), and step-up ledge filtering (`filter_ledge_spans`).
- **Compact Heightfield (`CompactHeightfield`):** Open walkable spans, 4-neighbor directional connectivity, and two-pass Chamfer radius erosion (`erode_walkable_area`) shrinking walkable regions away from walls and sheer drop-offs by `walkable_radius_cells`.
- **Distance field and watershed partitioning:** Two-pass Chamfer distance transform with 3x3 smoothing (`build_distance_field`) and watershed basin flooding (`build_regions`) with small-region merging and pruning.
- **Contours and convex polygon mesh:** Region boundary tracing (`build_contours`), interior hole-bridge merging around obstacles and pillars, portal-preserving Douglas-Peucker simplification, exact `floki_math.orient2d` shortest-diagonal ear-clipping triangulation, convex polygon merging up to 6 vertices (`build_poly_mesh`), O(E) shared-edge neighbor adjacency, and directed or bidirectional `OffMeshLink` attachments.

## Detour-class pathfinding, HPA*, Simple Stupid Funnel, and NavMesh raycast

[detour.blood](detour.blood) provides runtime queries over `NavMesh`:

- `NavMeshQuery`: nearest-point-on-polygon queries (`find_nearest_poly`) and binary-heap A* corridor search (`find_corridor`) across polygons and Off-Mesh Links honoring `NavQueryFilter` per-area costs (`Walk`, `Door`, `Jump`, `Water`, `Hazard`) and blocked-area bitmasks.
- `find_straight_path`: Simple Stupid Funnel portal-apex string-pulling producing minimal corner-hugging 3D waypoints across ground corridors and Off-Mesh Link jumps.
- `nav_raycast`: exact polygon-to-polygon portal ray traversal returning hit parameter `t`, surface hit point, inward wall normal, and visited polygon sequence.
- `HpaGraph`: hierarchical cluster-border portal graph aligned with `floki_graph.CellCoord` (`WorldPartition` cells) with precomputed intra-cluster portal distances for fast multi-cluster open-world routing (`find_hierarchical_path`).

## DetourCrowd RVO2/ORCA and RTS Flow Fields

[crowd_flow.blood](crowd_flow.blood) implements continuous multi-agent local avoidance and massive grid steering:

- `OrcaCrowd`: O(N) spatial-hash neighbor queries, exact van den Berg et al. ORCA half-plane construction (`OrcaLine`) for moving neighbors (`time_horizon`, 0.5 reciprocal responsibility split) and static wall segments (`time_horizon_obst`), and the complete 2D linear programming solver (`linear_program1`, `linear_program2`, and infeasible fallback `linear_program3`).
- `FlowField`: `u8` terrain cost grid (`255` = blocked), binary-heap Dijkstra/Brushfire `u32` integration field supporting single and multi-tile goals with variable terrain weights, 8-neighbor unit gradient vector field with diagonal corner-cut prevention, wall-safe unit stepping (`step_flow_units`), and deterministic BLAKE3 state digests (`flow_units_blake3_hex`).

## Decision AI suite

[decision_ai.blood](decision_ai.blood) provides six composable AI building blocks:

- `Blackboard`: typed (`bool`, `i64`, `f64`, `str`, `floki_math.Vec3`, `floki_core.StableId`) entries with timestamps, TTL expiration (`prune_expired`), key-sorted JSON (`to_json`), and BLAKE3 snapshot hashing (`blake3_hex`).
- `BehaviorTree`: `Sequence`, `Selector`, `Parallel`, `Inverter`, `Repeater`, `Cooldown`, `Guard`, and `Action` nodes returning `BtStatus` (`Success`, `Failure`, `Running`) with persistent running-state tick resume (`BtState`) and guard-triggered subtree reset.
- `GoapPlanner`: symbolic key-value world states and weighted actions `(preconditions, effects, cost)` solved with optimal binary-heap A* state-space search.
- `HtnPlanner`: ordered compound-task decomposition methods and primitive task simulated effects with full state rollback and backtracking when a method fails mid-decomposition.
- `UtilityBrain`: `Linear`, `Quadratic`, `Logistic`, `Exponential`, and `Step` response curves combined through Dave Mark's Infinite Axis compensation factor (`iaus_compensate`).
- `SmartObjectRegistry` and `PerceptionSystem`: exclusive slot claim, release, and reservation TTL expiration paired with multi-sense sight (FOV cone, range, ray-AABB occlusion), acoustic hearing, and memory decay (`Unaware -> Suspicious -> Alert -> Searching -> Unaware`) synchronized directly into `Blackboard`.

## Verification

Run `blood --frozen --read-only-store test pkg/ai_nav --release --engine native` and `blood --frozen --read-only-store lint --json` after syncing the workspace with `blood --frozen check`.
