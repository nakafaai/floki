# 2D physics, chunked tilemaps, sprite rigging, and 2D Radiance Cascades GI

`floki_engine2d` is a Layer 3/4 zero-capability (`caps: []`) Pure Blood library providing deterministic Box2D v3-class 2D rigid-body physics, sparse 16x16 chunked tilemaps with auto-tiling and merged colliders, 2D sprite batching and skeletal rigging with pixel-perfect cameras, and Alexander Sannikov 2D Radiance Cascades global illumination.

It depends solely on `floki_core` and `floki_math` with zero FFI and zero `std.Unsafe`.

## Box2D v3-class deterministic 2D physics

Modules under `physics2d/` ([`shapes.blood`](physics2d/shapes.blood), [`narrowphase_sat.blood`](physics2d/narrowphase_sat.blood), [`narrowphase_sweep.blood`](physics2d/narrowphase_sweep.blood), [`world_types.blood`](physics2d/world_types.blood), [`broadphase_islands.blood`](physics2d/broadphase_islands.blood), [`contact_solver.blood`](physics2d/contact_solver.blood), [`joint_solver.blood`](physics2d/joint_solver.blood), [`step.blood`](physics2d/step.blood), [`replay_hash.blood`](physics2d/replay_hash.blood), and [`platformer.blood`](physics2d/platformer.blood)) implement `PhysicsWorld2D` and `Platformer2D`:

- **Exact Erin Catto Box2D v3 Soft Step solver (`Softness2D.new`):** computes `omega = 2*PI*hertz`, `a1 = 2*zeta + omega*dt`, `a2 = dt*omega*a1`, `a3 = 1 / (1 + a2)`, `bias_rate = omega / a1`, `mass_scale = a2 * a3`, and `impulse_scale = a3`, paired with non-negative normal clamping, Coulomb friction, post-position velocity relaxation, compressive-impulse-gated restitution, and persistent feature-ID warm-starting (zeroing all contact and joint accumulators when warm-starting is disabled).
- **Centroidal rigid-body dynamics and rotation locks:** stores `local_center` and integrates `world_center` using exact centroidal inertia (including the capsule semicircle centroid cross-term `m_circle * L * 4r / (3*PI)`) and COM-relative lever arms across contacts, impulses, and joints, reconstructing shape-origin `pos` from pose. Static bodies zero velocity and fixed-rotation bodies lock orientation and angular velocity.
- **Shapes and exact narrowphase:** `Circle2D`, `Capsule2D`, `Aabb2D`, `Segment2D`, and `ConvexPolygon2D` (3 to 8 distinct vertices verified simple CCW convex by testing every non-incident vertex against every directed edge via `floki_math.orient2d`), solved via 2D SAT, Sutherland-Hodgman incident-edge clipping, and exact Minkowski-difference MTV separation for intersecting capsule axes.
- **Per-substep swept broadphase and rotational TOI:** regenerates swept + rotational broadphase pairs per substep after velocity updates, runs Conservative Advancement rotational and translational TOI with bounded angular micro-stepping for fast pairs, and updates contact separations using exact finite rotation differences.
- **Sleeping islands and graph-colored constraint batches:** deterministic Union-Find islands wake connected dynamic islands before solving closing kinematic contacts or active motorized joints, and greedy graph coloring assigns `color_id` across contacts and joints verified for uniqueness and complete coverage by `verify_color_batches`.
- **Joints:** `RevoluteJoint2D` (2x2 linear lock with optional angular limits and motor), `DistanceJoint2D` (Soft Step spring-damper), `PrismaticJoint2D` (rail axis lock with optional limits and motor), and `WeldJoint2D`.
- **Swept platformer controller (`Platformer2D`):** Minkowski-expanded swept AABB (rejecting zero-duration grazing corners while retaining simultaneous diagonal inward entries) and exact 6-half-space Cyrus-Beck box-vs-finite-segment slope sweep (reversal-symmetric with full endpoint footprint coverage and zero phantom ledges), plus coyote time, zero-or-positive jump buffer, variable jump release, one-way semi-solid platforms with drop-through exclusion, and slope angle clamping.
- **Bit-exact replay (`v2`):** `PhysicsWorld2D.state_blake3_hex` hashes canonical IEEE-754 solver configuration, full body state (including `gravity_scale`, pending forces/torques, sleep timers, COM, and collision shapes), contacts, full joint parameters/impulses, and sorted warm-start cache.

### Contact island compute recipe

[Island inputs](island_kernels/pack.blood) pack the centered, rotation-locked disks, one optional symmetric capsule and center-to-center distance joints used by the eight island trials. This frictionless, zero-gravity recipe supports a stationary wall or a rotating pivot. The CPU oracle is `PhysicsWorld2D.step` at 240 Hz.

[The HLSL and Metal generators](island_kernels/source.blood) share the entry `floki_islands_step`. Dispatch one 64-lane group per tick. The opening sweep and buffer transfers use multiple lanes. One lane advances dependent microsteps in stable constraint order.

| Binding | Little-endian layout |
| --- | --- |
| `t0` / Metal 0 | Rebind one 32-byte drive row per tick. It holds the clock, orbital velocity, hub or chain impulse in velocity units, link cut and pivot brake. |
| `t1` / Metal 1 | Immutable 3,200-byte world with 16 header words, 33 body slots and 32 joint slots. Word 28 selects the body whose approach to disk zero is measured. Zero disables the probe. |
| `u0` / Metal 2 | 1,200 consecutive 5,216-byte rows. Order writes before the next dispatch reads the previous row. Retain all 6,259,200 bytes until completion. |
| `u1` / Metal 3 | One 16-byte vector for each of the 33 body slots. Carry rounding residuals for both coordinates and the rotation, with a zero fourth word. |

The [integrator](island_kernels/source.blood) keeps the low part of each pose when adding a small step to a large coordinate. The normal component of the residual enters the contact gap after the radii have been subtracted. This preserves the sign of a narrow gap along a row of touching disks. Each dispatch reads the previous residual on the device. Only the normal history rows go to the observer.

| Operation | Device work | [Row checks](island_kernels/verify.blood) |
| --- | --- | --- |
| Drive and collision | Apply inputs, bound continuous approach, project onto finite capsule axes, bisect the first loaded crossing | Tick, fault, exact microstep count, split, time of impact, position, angle, velocity and contact geometry |
| Components and constraints | Label dynamic components, wake them, assign colors and match cached features | Island and constraint counts, labels, endpoint order, color and 64-bit feature ID |
| Dynamics | Warm start, solve normal and spring impulses, integrate, relax, update sleep and cache | Separation, impulses, approach velocity, sleep timers and flags |

Each output row contains eight header words, 33 twelve-word bodies, 64 twelve-word contacts, 32 four-word joints and four timing words. Unused slots are zero. Header word 7 counts the microsteps. Body words 10 and 11 hold the last microstep's displacement in metres for recovering contact anchors.

| Zero-based word | Measured value |
| --- | --- |
| 1300 | Absolute time of impact in binary32 seconds, zero without a new impact |
| 1301 | First conservative split in binary32 seconds from the start of the tick, zero without a split |
| 1302 | Duration of the last microstep in binary32 seconds |
| 1303 | Unsigned partner ID on impact, zero otherwise |

Pass the independent pre-step crossing and partner in `IslandImpact2D` to `check_island_frame` alongside the CPU tick and the row. The two fast capsule impacts require one extra microstep. The slower opposed rows meet within their ordinary substep. The checker enforces a 0.5 mm position bound and a 5 microsecond timing bound.

[Readback](island_kernels/readback.blood) decodes ordered rows in a separate observation world. [The trial](../cli/torture/islands/device.blood) advances an independent CPU world for verification, checks each packed row against it, and compares the exact graph and color order. The CPU verification time is separate from dispatch, synchronization and readback time. Each FIS1 record contains the decoded state followed by the complete raw row. A rejected row closes that trial. CPU references require their own CPU solve. The dispatch owner establishes adapter identity, synchronization and device execution.

For the opposing rows and wall projectile, the [motion checks](../cli/torture/islands/metrics.blood) project the incoming relative velocity onto each contact normal. They apply the measured impulses to both endpoints and integrate the free and arrested portions of travel. These checks continue after impact, including the final tick.

[Host precision controls](../cli/torture/islands/precision_tests.blood) separate the distance to the nearest binary32 timestamp from the error measured by advancing binary32 positions or angles. The controls use analytic geometry and no shader or device output. The 5 microsecond acceptance bound stays fixed.

| Crossing | Timestamp encoding floor | Host binary32 control error |
| --- | ---: | ---: |
| I02 opposed rows | 4.77 ns | 3.93 microseconds |
| I06 rotating face | 0.462 ns | 21.9 ns |
| I07 static wall | 0.373 ns | 0.559 ns |

The larger I02 error comes from repeated position rounding. The upper row starts at 0.87 m and stays between 0.5 and 1 m until impact. Each 1/480 m step rounds to 34,953 units of 2^-24 m.

## Sparse chunked tilemap and auto-tiling

[tilemap.blood](tilemap.blood) implements `TileMap2D`:

- Sparse 16x16 chunks indexed on signed `i64` chunk coordinates with overflow-safe quotient/remainder Euclidean floor division (`tile_to_chunk_coord`, valid across the full `i64` range including `std.i64.MIN`), checked neighbor offsets, automatic empty-chunk pruning, and tick-driven `AnimatedTileDef` frame lookup.
- Exact 4-bit cardinal (`cardinal16_mask`, 16 tiles) and 8-bit Wang blob (`blob47_mask`, `blob47_gate_mask`, `blob47_index`, 47 tiles with diagonal bits gated on both adjacent cardinal neighbors) auto-tiling resolvers.
- Fallible greedy 2D maximal rectangle collider baking (`bake_merged_colliders` and `bake_merged_aabbs`, with optional local tile origin) coalescing adjacent solid and one-way tiles while rejecting coordinates whose floating-point edges collapse (`>= 2^53`).
- Canonical fallible `.ftmap` binary serialization (`encode_ftmap` and `decode_ftmap`) sharing identical limits (`TILE_MAX_ANIMATED_DEFS = 65536`, `TILE_MAX_ANIMATED_FRAMES = 4096`, checked `TILE_MIN_CHUNK_COORD..=TILE_MAX_CHUNK_COORD`), sorted by `(layer, cy, cx)` with a trailing 32-byte BLAKE3 integrity digest that rejects single-bit tampering, truncation, and trailing bytes.

## Sprite batching, rational flipbooks, skeletal rigging, and pixel-perfect camera

Modules under `sprite_rig/` ([`batcher_flipbook.blood`](sprite_rig/batcher_flipbook.blood), [`skeleton.blood`](sprite_rig/skeleton.blood), and [`camera2d.blood`](sprite_rig/camera2d.blood)) implement:

- `AtlasRegion2D`, `expand_nine_slice` (3x3 corner-preserving UV expansion with small-rect clamping), and `SpriteBatcher2D` producing Z-layer and Y-sorted `SpriteDrawBatch` runs minimizing GPU texture binds with `blake3_hex` hashing.
- `FlipbookClip` and `FlipbookPlayer` driven by `floki_core.RationalRate` for zero-drift `Loop`, `PingPong`, and `OneShot` playback with ordered `FlipbookEvent` firing.
- Spine-style `Skeleton2D` with hierarchical `Bone2D` parent-to-child 2x3 `Affine2D` propagation, analytical Law of Cosines 2-bone 2D IK (`solve_two_bone_ik` incorporating inherited positive uniform scale on both links and lower attachment offset angle, rejecting non-uniform or reflected scales), and overflow-safe max-scaled 4-weight normalized Linear Blend Skinning (`SkinnedMesh2D.deform`).
- Pixel-perfect `Camera2D` with `Letterbox`, `IntegerPixelPerfect`, and `Expand` viewport fit modes, integer zoom, texel-grid snapping, exponential smooth follow, deadzone, velocity lookahead, deterministic squared-trauma shake, strict pixel-mode physical-pixel translation quantization with zero continuous shake rotation (plus explicit `allow_subpixel_shake` opt-in), and exact `world_to_screen` / `screen_to_world` round-trips.

## 2D Radiance Cascades global illumination

[radiance2d.blood](radiance2d.blood) implements `RadianceScene2D` and `solve_radiance_cascades_2d`:

- Emissive lights and opaque or translucent occluders (`RadianceCircle2D`, `RadianceBox2D`, and `add_tilemap_occluders` via baked `TileMap2D` colliders).
- Exact `B = 4` geometric interval progression (`cascade_interval_start`, `cascade_interval_end`, `cascade_probe_spacing`, `cascade_ray_count`, `cascade_ray_count_u64`) validated in checked `u64` arithmetic against both `u32` ray limits and pixel/sample storage budgets (`RADIANCE_MAX_PIXELS`, `RADIANCE_MAX_LEVEL_SAMPLES`, `RADIANCE_MAX_TOTAL_SAMPLES`) prior to allocation.
- Exact analytic interval raymarching (`trace_interval`) integrating Beer-Lambert volumetric optical depth over clipped translucent spans and exact nearest hits for opaque primitives so arbitrary interval splits compose identically to unsplit traces (`L_out = L_near + T_near * L_far`, `T_out = T_near * T_far`).
- Top-down 4-probe bilinear merging across 4 angular sub-rays resolving into `RadianceBuffer2D` with finiteness/non-negativity checks and deterministic `blake3_hex` hashing.

## Verification

Run `blood --frozen --read-only-store test pkg/engine2d --release --engine native` after syncing the workspace with `blood --frozen check`.
