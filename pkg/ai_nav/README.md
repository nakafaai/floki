# Recast/Detour navigation, RVO2/ORCA crowds, RTS Flow Fields, and Decision AI

`floki_ai_nav` is a Layer 4 zero-capability (`caps: []`) Pure Blood library providing end-to-end 3D navigation mesh generation, runtime hierarchical pathfinding, multi-agent collision avoidance, RTS flow fields (verified at 10,000 units), and a full Decision AI suite built on `floki_core`, `floki_math`, and `floki_graph`.

## Recast-class voxel-to-polygon NavMesh builder

Modules under `recast/` ([`nav_mesh.blood`](recast/nav_mesh.blood), [`heightfield.blood`](recast/heightfield.blood), [`compact.blood`](recast/compact.blood), [`regions.blood`](recast/regions.blood), [`contours.blood`](recast/contours.blood), [`contour_holes.blood`](recast/contour_holes.blood), and [`poly_mesh.blood`](recast/poly_mesh.blood)) convert arbitrary 3D triangle soup (`[floki_math.Triangle]` or area-labeled `[NavTriangle]`) into a convex polygon `NavMesh`:

- **Voxel Heightfield (`Heightfield`):** Exact Sutherland-Hodgman 3D triangle rasterization into sorted vertical spans `(min_y, max_y, area)` with slope filtering (`normal.y >= cos(agent_max_slope_rad)`), order-independent hard precedence for authored `Blocked` exclusions at shared elevations, overhead clearance filtering (`filter_walkable_low_height_spans`), and step-up ledge filtering (`filter_ledge_spans`).
- **Compact Heightfield (`CompactHeightfield`):** Open walkable spans, 4-neighbor directional connectivity, and symmetric four-diagonal two-pass Chamfer radius erosion (`erode_walkable_area`) shrinking walkable regions away from walls and sheer drop-offs by `walkable_radius_cells`.
- **Distance field and watershed partitioning:** Symmetric four-diagonal two-pass Chamfer distance transform with 3x3 smoothing (`build_distance_field`) and watershed basin flooding (`build_regions`) with small-region merging and pruning.
- **Contours and convex polygon mesh:** Region boundary tracing (`build_contours`), topology-preserving vertical-crest-aware Douglas-Peucker simplification with raw-ring fallback for holes, checked interior hole-bridge merging (`merge_contour_holes`), exact `floki_math.orient2d` shortest-diagonal ear-clipping triangulation with orientation and shell-minus-holes area validation, coplanar convex polygon merging up to 6 vertices (`build_poly_mesh`), O(E) shared-edge neighbor adjacency, mesh revision/topology fingerprinting, and bounds-and-radius validated `OffMeshLink` attachments.

## Detour-class pathfinding, HPA*, Simple Stupid Funnel, and NavMesh raycast

Modules under `detour/` ([`query.blood`](detour/query.blood), [`corridor.blood`](detour/corridor.blood), [`funnel.blood`](detour/funnel.blood), [`hpa_graph.blood`](detour/hpa_graph.blood), and [`hpa_search.blood`](detour/hpa_search.blood)) provide runtime queries over `NavMesh`:

- `NavMeshQuery`: nearest-point-on-polygon queries (`find_nearest_poly`) and portal/link-endpoint state-space binary-heap A* corridor search (`find_corridor`) across polygons and Off-Mesh Links honoring validated `NavQueryFilter` per-area costs (including zero-cost admissible terrain), blocked-area bitmasks, and exact final-segment partial corridor costs.
- `find_straight_path`: Simple Stupid Funnel portal-apex string-pulling with crossed-portal 3D height restoration for vertical crests and independent 3D semantic arrival/departure preservation across consecutive Off-Mesh Link jumps.
- `nav_raycast`: exact polygon-to-polygon portal ray traversal returning hit parameter `t`, surface hit point, inward wall normal, and visited polygon sequence.
- `HpaGraph`: hierarchical cluster-border portal graph aligned with `floki_graph.CellCoord` (`WorldPartition` cells), partitioning crossings by local connected components and traversal policy, precomputing directed intra-cluster distances independently, binding to mesh revision and complete filter fingerprints with automatic staleness rebuild, strict corridor verification, and flat-query fallback (`find_hierarchical_path`).

## DetourCrowd RVO2/ORCA and RTS Flow Fields

Modules under `crowd_flow/` ([`orca_lp.blood`](crowd_flow/orca_lp.blood), [`orca_crowd.blood`](crowd_flow/orca_crowd.blood), and [`flow_field.blood`](crowd_flow/flow_field.blood)) implement continuous multi-agent local avoidance and grid-based multi-unit steering:

- `OrcaCrowd`: spatial-hash neighbor queries (linear O(N) scaling conditional on bounded bucket occupancy, scanning obstacles per agent), exact van den Berg et al. ORCA half-plane construction (`OrcaLine`) with index-broken coincident-agent separation and static wall segments (`time_horizon_obst`), validated and normalized 2D linear programming (`linear_program1`, `linear_program2`, `linear_program3`), separate infeasible-obstacle recovery, original-side depenetration, swept wall contact, and explicit `unresolved_collision_agents` reporting.
- `FlowField`: `u8` terrain cost grid (`255` = blocked), staged atomic binary-heap Dijkstra/Brushfire `u64` integration field supporting single and multi-tile goals with variable terrain weights up to 4,000,000 cells without 32-bit overflow, Bellman-optimal 8-neighbor unit gradient vector field with diagonal corner-cut prevention, full-budget substepped wall-safe unit stepping (`step_flow_units`, verified in [`crowd_flow/flow_field_tests.blood`](crowd_flow/flow_field_tests.blood) on 10,000 units), and deterministic BLAKE3 state digests (`flow_units_blake3_hex`).

## Decision AI suite

Modules under `decision_ai/` ([`blackboard.blood`](decision_ai/blackboard.blood), [`behavior_tree.blood`](decision_ai/behavior_tree.blood), [`planners.blood`](decision_ai/planners.blood), [`utility.blood`](decision_ai/utility.blood), and [`perception.blood`](decision_ai/perception.blood)) provide six composable AI building blocks:

- `Blackboard`: typed (`bool`, `i64`, `f64`, `str`, `floki_math.Vec3`, `floki_core.StableId`) entries with timestamps, TTL expiration (`prune_expired`), key-sorted JSON (`to_json`), and BLAKE3 snapshot hashing (`blake3_hex`).
- `BehaviorTree`: `Sequence`, `Selector`, `Parallel` (with per-activation child status latching and threshold validation), `Inverter`, `Repeater`, `Cooldown`, `Guard`, and `Action` nodes returning `BtStatus` (`Success`, `Failure`, `Running`) with pre-execution reachability/acyclicity/depth validation (`validate`), bounded iterative reset, fail-closed built-in custom action dispatch, and persistent running-state tick resume (`BtState`).
- `GoapPlanner`: symbolic key-value world states with collision-free length-prefixed UTF-8 state keys and weighted actions `(preconditions, effects, cost)` solved with optimal binary-heap A* state-space search.
- `HtnPlanner`: ordered compound-task decomposition methods and primitive task simulated effects with full state rollback, active-path nonprogressing cycle pruning, bounded recursion depth, global step budget, and explicit `HtnOutcome` (`Found`, `Unsatisfiable`, `Exhausted`) via `plan_detailed`.
- `UtilityBrain`: `Linear`, `Quadratic`, `Logistic`, `Exponential`, and `Step` response curves combined through Dave Mark's Infinite Axis compensation factor (`iaus_compensate`).
- `SmartObjectRegistry` and `PerceptionSystem`: exclusive slot claim, release, and reservation TTL expiration paired with multi-sense sight (FOV cone, range, ray-AABB occlusion), acoustic hearing, and memory decay (`Unaware -> Suspicious -> Alert -> Searching -> Unaware`) synchronized directly into `Blackboard`.

## Verification

Run `blood --frozen check` from the repository root, then verify `pkg/ai_nav` with `blood --frozen --read-only-store test --release --engine native pkg/ai_nav` and `blood --frozen --read-only-store lint --json`.
