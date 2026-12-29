# 2D physics, chunked tilemaps, sprite rigging, and 2D Radiance Cascades GI

`floki_engine2d` is a Layer 3/4 zero-capability (`caps: []`) Pure Blood library providing deterministic Box2D v3-class 2D rigid-body physics, sparse 16x16 chunked tilemaps with auto-tiling and merged colliders, 2D sprite batching and skeletal rigging with pixel-perfect cameras, and Alexander Sannikov 2D Radiance Cascades global illumination.

It depends solely on `floki_core` and `floki_math` with zero FFI and zero `std.Unsafe`.

## Box2D v3-class deterministic 2D physics

[physics2d.blood](physics2d.blood) implements `PhysicsWorld2D` and `Platformer2D`:

- **Exact Erin Catto Box2D v3 Soft Step solver (`Softness2D.new`):** computes `omega = 2*PI*hertz`, `a1 = 2*zeta + omega*dt`, `a2 = dt*omega*a1`, `a3 = 1 / (1 + a2)`, `bias_rate = omega / a1`, `mass_scale = a2 * a3`, and `impulse_scale = a3`, paired with non-negative normal clamping, Coulomb friction, post-position velocity relaxation, restitution, and persistent feature-ID warm-starting.
- **Shapes and exact narrowphase:** `Circle2D`, `Capsule2D`, `Aabb2D`, `Segment2D`, and `ConvexPolygon2D` (3 to 8 vertices, CCW convexity verified with `floki_math.orient2d`), solved via 2D SAT and Sutherland-Hodgman incident-edge clipping producing 1- or 2-point `ContactManifold2D` manifolds.
- **Swept broadphase and speculative contacts:** spatial hash broadphase expands body AABBs by `vel * dt + speculative_margin`, generating speculative contacts (`separation > 0`) so high-speed projectiles stop on thin walls without tunneling.
- **Sleeping islands and graph-colored constraint batches:** deterministic Union-Find islands with sleep hysteresis plus greedy graph coloring assigning `color_id` to every contact and joint so no two constraints in the same color group share a dynamic body (`verify_color_batches`).
- **Joints:** `RevoluteJoint2D` (2x2 linear lock with optional angular limits and motor), `DistanceJoint2D` (Soft Step spring-damper), `PrismaticJoint2D` (rail axis lock with optional limits and motor), and `WeldJoint2D`.
- **Swept platformer controller (`Platformer2D`):** Minkowski-expanded swept AABB and slope ramp move-and-slide with coyote time, jump buffer, variable jump release, one-way semi-solid platforms with drop-through, and slope angle clamping.
- **Bit-exact replay:** `PhysicsWorld2D.state_blake3_hex` hashes canonical IEEE-754 body, contact, and joint state for deterministic replay verification.

## Sparse chunked tilemap and auto-tiling

[tilemap.blood](tilemap.blood) implements `TileMap2D`:

- Sparse 16x16 chunks indexed on signed `i64` chunk coordinates across `Collision`, `Background`, `Foreground`, `Hazard`, and `Animated` layers with automatic empty-chunk pruning and tick-driven `AnimatedTileDef` frame lookup.
- Exact 4-bit cardinal (`cardinal16_mask`, 16 tiles) and 8-bit Wang blob (`blob47_mask`, `blob47_gate_mask`, `blob47_index`, 47 tiles with diagonal bits gated on both adjacent cardinal neighbors) auto-tiling resolvers.
- Greedy 2D maximal rectangle collider baking (`bake_merged_colliders` and `bake_merged_aabbs`) coalescing adjacent solid and one-way tiles per chunk while preserving exact covered area and zero overlap.
- Canonical `.ftmap` binary serialization (`encode_ftmap` and `decode_ftmap`) sorted by `(layer, cy, cx)` with a trailing 32-byte BLAKE3 integrity digest that rejects single-bit tampering, truncation, and trailing bytes.

## Sprite batching, rational flipbooks, skeletal rigging, and pixel-perfect camera

[sprite_rig.blood](sprite_rig.blood) implements:

- `AtlasRegion2D`, `expand_nine_slice` (3x3 corner-preserving UV expansion with small-rect clamping), and `SpriteBatcher2D` producing Z-layer and Y-sorted `SpriteDrawBatch` runs minimizing GPU texture binds with `blake3_hex` hashing.
- `FlipbookClip` and `FlipbookPlayer` driven by `floki_core.RationalRate` for zero-drift `Loop`, `PingPong`, and `OneShot` playback with ordered `FlipbookEvent` firing.
- Spine-style `Skeleton2D` with hierarchical `Bone2D` parent-to-child 2x3 `Affine2D` propagation, analytical Law of Cosines 2-bone 2D IK (`solve_two_bone_ik` with bend sign, target reach clamping, and mix), and 4-weight normalized Linear Blend Skinning (`SkinnedMesh2D.deform`).
- Pixel-perfect `Camera2D` with `Letterbox`, `IntegerPixelPerfect`, and `Expand` viewport fit modes, integer zoom, texel-grid snapping, exponential smooth follow, deadzone, velocity lookahead, deterministic squared-trauma shake, and exact `world_to_screen` / `screen_to_world` round-trips.

## 2D Radiance Cascades global illumination

[radiance2d.blood](radiance2d.blood) implements `RadianceScene2D` and `solve_radiance_cascades_2d`:

- Emissive lights and opaque or translucent occluders (`RadianceCircle2D`, `RadianceBox2D`, and `add_tilemap_occluders` via baked `TileMap2D` colliders).
- Exact `B = 4` geometric interval progression (`cascade_interval_start`, `cascade_interval_end`, `cascade_probe_spacing`, `cascade_ray_count`) where probe spacing doubles per axis and angular rays quadruple per cascade.
- Exact analytic interval raymarching (`trace_interval`) returning `(radiance_rgb, transmittance_alpha)` and top-down 4-probe bilinear merging across 4 angular sub-rays (`L_out = L_near + T_near * L_far`, `T_out = T_near * T_far`).
- Resolved `RadianceBuffer2D` with finiteness/non-negativity checks and deterministic `blake3_hex` hashing.

## Verification

Run `blood --frozen --read-only-store test pkg/engine2d --release --engine native` after syncing the workspace with `blood --frozen check`.
