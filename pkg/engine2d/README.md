# 2D physics, chunked tilemaps, sprite rigging, fonts, and 2D Radiance Cascades GI

`floki_engine2d` is a Layer 3/4 Pure Blood 2D runtime library providing deterministic Box2D v3-class rigid-body physics, sparse 16x16 chunked tilemaps, sprite batching and skeletal rigging with pixel-perfect cameras, OpenType font shaping/glyph tables, depth quads, and 2D Radiance Cascades global illumination.

- **Capabilities (`package.blood`):** `caps: []` (zero host capabilities, zero FFI, zero `std.Unsafe`).
- **Dependencies:** `math` (`.Blood`), `floki_ink`, `floki_core`, `floki_math`.

## Module map

| Area | Modules | Purpose |
| --- | --- | --- |
| 2D rigid-body physics | [`physics2d/shapes.blood`](physics2d/shapes.blood), [`physics2d/narrowphase_sat.blood`](physics2d/narrowphase_sat.blood), [`physics2d/narrowphase_sweep.blood`](physics2d/narrowphase_sweep.blood), [`physics2d/world_types.blood`](physics2d/world_types.blood), [`physics2d/broadphase_islands.blood`](physics2d/broadphase_islands.blood), [`physics2d/contact_solver.blood`](physics2d/contact_solver.blood), [`physics2d/joint_solver.blood`](physics2d/joint_solver.blood), [`physics2d/step.blood`](physics2d/step.blood), [`physics2d/replay_hash.blood`](physics2d/replay_hash.blood), [`physics2d/platformer.blood`](physics2d/platformer.blood) | `PhysicsWorld2D` Soft Step solver, exact SAT/TOI narrowphase, sleeping islands, graph-colored batches, joints, `Platformer2D`, v2 BLAKE3 replay |
| Island compute recipe | [`island_kernels/pack.blood`](island_kernels/pack.blood), [`island_kernels/source.blood`](island_kernels/source.blood), [`island_kernels/verify.blood`](island_kernels/verify.blood), [`island_kernels/readback.blood`](island_kernels/readback.blood) | HLSL/Metal `floki_islands_step` 240 Hz compute kernels, compensated residual pose tracking, and `check_island_frame` verification |
| Tilemaps and depth quads | [`tilemap.blood`](tilemap.blood), [`depth_quads.blood`](depth_quads.blood) | Sparse 16x16 `i64` `TileMap2D`, 16/47 auto-tiling, merged collider baking, `.ftmap` codec, depth-sorted quads |
| Sprite rig and 2D camera | [`sprite_rig/batcher_flipbook.blood`](sprite_rig/batcher_flipbook.blood), [`sprite_rig/skeleton.blood`](sprite_rig/skeleton.blood), [`sprite_rig/camera2d.blood`](sprite_rig/camera2d.blood) | `SpriteBatcher2D`, 9-slice, `RationalRate` `FlipbookPlayer`, `Skeleton2D` + 2-bone IK + LBS, pixel-perfect `Camera2D` |
| Fonts and text layout | [`font/sfnt.blood`](font/sfnt.blood), [`font/glyf.blood`](font/glyf.blood), [`font/gpos.blood`](font/gpos.blood), [`font/gvar.blood`](font/gvar.blood), [`font/runs.blood`](font/runs.blood), [`font/balance.blood`](font/balance.blood) | SFNT/TrueType glyph outlines, GPOS/GVAR tables, text runs, and balanced line breaking |
| 2D global illumination | [`radiance2d.blood`](radiance2d.blood) | Alexander Sannikov `B = 4` 2D Radiance Cascades (`RadianceScene2D`, `solve_radiance_cascades_2d`) |

## 2D physics and island compute recipe

- **Box2D v3 Soft Step (`PhysicsWorld2D`):** Implements exact Catto Soft Step (`omega = 2*pi*hertz`, `bias_rate`, `mass_scale`, `impulse_scale`) with non-negative normal clamping, Coulomb friction, post-position velocity relaxation, compressive-gated restitution, and feature-ID warm-starting. Integrates centroidal rigid dynamics (exact capsule semicircle COM cross-term) with static and fixed-rotation locks.
- **Shapes, narrowphase, islands, and joints:** Supports `Circle2D`, `Capsule2D`, `Aabb2D`, `Segment2D`, and CCW `ConvexPolygon2D` (3..8 vertices verified via `floki_math.orient2d`), 2D SAT + Sutherland-Hodgman clipping, per-substep swept + rotational Conservative Advancement TOI, Union-Find sleeping islands, greedy graph-colored constraint batches (`verify_color_batches`), and `RevoluteJoint2D`, `DistanceJoint2D`, `PrismaticJoint2D`, and `WeldJoint2D`.
- **Platformer and replay:** `Platformer2D` pairs Minkowski swept AABB with reversal-symmetric 6-half-space Cyrus-Beck box-vs-segment sweeps (no phantom ledges), coyote time, jump buffer, variable jump release, one-way drop-through platforms, and slope clamping. `state_blake3_hex` hashes canonical v2 IEEE-754 world state.
- **Contact island compute (`island_kernels/`):** Packs centered rotation-locked disks, optional capsule, and distance joints for the 8 frictionless zero-gravity 240 Hz island trials against `PhysicsWorld2D.step`. `floki_islands_step` dispatches one 64-lane group/tick (`t0`/M0 32 B drive, `t1`/M1 3,200 B world, `u0`/M2 1,200 x 5,216 B rows, `u1`/M3 33 x 16 B pose residuals preserving narrow-gap signs). `check_island_frame` enforces 0.5 mm position and 5 us timing bounds (`IslandImpact2D`), while [`../cli/torture/islands/device.blood`](../cli/torture/islands/device.blood) and [`../cli/torture/islands/precision_tests.blood`](../cli/torture/islands/precision_tests.blood) drive CPU verification and host binary32 controls.

## Tilemaps, sprite rigging, fonts, and 2D Radiance Cascades

- **Chunked tilemaps ([`tilemap.blood`](tilemap.blood)):** Sparse 16x16 chunks over full `i64` Euclidean coordinates with empty-chunk pruning, tick-driven `AnimatedTileDef`, 4-bit cardinal (16) and 8-bit gated Wang blob (47) auto-tiling, fallible greedy maximal-rectangle collider baking (rejecting float-collapsed coordinates `>= 2^53`), and `.ftmap` binary serialization with a trailing 32-byte BLAKE3 digest.
- **Sprite batching, rigging, and camera ([`sprite_rig/`](sprite_rig/batcher_flipbook.blood)):** Z/Y-sorted `SpriteBatcher2D` and clamped 9-slice expansion; zero-drift `floki_core.RationalRate` `FlipbookPlayer` (`Loop`, `PingPong`, `OneShot`); `Skeleton2D` with hierarchical `Affine2D`, Law-of-Cosines 2-bone IK (positive uniform scale only), and 4-weight normalized LBS; `Camera2D` with `Letterbox`/`IntegerPixelPerfect`/`Expand`, texel-grid snapping, smooth follow/deadzone/lookahead, and physical-pixel shake quantization (opt-in `allow_subpixel_shake`).
- **2D Radiance Cascades ([`radiance2d.blood`](radiance2d.blood)):** `RadianceScene2D` supports circles, boxes, and baked `TileMap2D` occluders. Validates `B = 4` geometric interval counts and sample budgets in checked `u64` before allocating; analytic `trace_interval` integrates Beer-Lambert optical depth so split intervals compose identically to unsplit traces; merges top-down across 4 probes and 4 angular sub-rays into a BLAKE3-hashed `RadianceBuffer2D`.

## Verification

Run from the workspace root after `blood --frozen check`:

```sh
blood --frozen --read-only-store test pkg/engine2d --release --engine native
```
