# Geometry, linear algebra, cameras, and numerical math

`floki_math` is a Layer 0 Pure Blood math library built on deterministic double precision (`f64`) with explicit GPU `f32` conversion helpers.

- **Capabilities (`package.blood`):** `caps: []` (zero host capabilities, zero FFI, zero `std.Unsafe`).
- **Dependencies:** `math` (`.Blood`), `floki_core` (`test_deps`: `verify`).
- **Conventions:** right-handed world in metres, cameras look along local `-Z`, top-left normalized image coordinates, and `f64` host math with checked `f32` narrowing at GPU boundaries.

## Module map

| Area | Modules | Purpose |
| --- | --- | --- |
| Vectors, frames, splines | [`vectors.blood`](vectors.blood), [`dual_quat.blood`](dual_quat.blood), [`frame.blood`](frame.blood), [`sdf.blood`](sdf.blood), [`profile.blood`](profile.blood), [`curves_sampling.blood`](curves_sampling.blood) | `Vec3`, `Quat`, `DualQuat`, `RigidFrame`, `Aabb`/`Ray`/`Capsule`/`Sdf` CSG, `UniformCubic`, Bezier/Catmull-Rom/B-spline, Morton3, Halton, Sobol |
| Matrices, Lie, PGA, PCG | [`matrix/mat3.blood`](matrix/mat3.blood), [`matrix/mat4.blood`](matrix/mat4.blood), [`matrix/svd3.blood`](matrix/svd3.blood), [`matrix/lie.blood`](matrix/lie.blood), [`pga.blood`](pga.blood), [`sparse_pcg.blood`](sparse_pcg.blood) | Row-major `Mat3`/`Mat4`, rotation-preserving 3x3 SVD/polar, `So3`/`Se3`, 3D PGA `R(3,0,1)`, CSR `pcg_solve` |
| Cameras and frustums | [`camera.blood`](camera.blood), [`frustum.blood`](frustum.blood), [`camera/lens.blood`](camera/lens.blood), [`camera/world.blood`](camera/world.blood), [`camera/camera_body.blood`](camera/camera_body.blood), [`camera/camera_sight.blood`](camera/camera_sight.blood) | Standard `[0, 1]` and Reversed-Z `[1, 0]` (finite/infinite) projections, 9:16 `reproject_vertical_vframe`, 6-plane frustum/cone culling |
| Geometry and predicates | [`geometry/primitives.blood`](geometry/primitives.blood), [`geometry/gjk.blood`](geometry/gjk.blood), [`geometry/epa.blood`](geometry/epa.blood), [`geometry/predicates.blood`](geometry/predicates.blood), [`geometry/exact_int.blood`](geometry/exact_int.blood), [`geometry/projected_solid_angle.blood`](geometry/projected_solid_angle.blood) | 15-axis OBB SAT, Triangle ray/barycentric, scale-invariant GJK/EPA, three-tier exact `orient2d`/`orient3d`, horizon-clipped diffuse solid angle |
| Contact and sweeps | [`contact/solids.blood`](contact/solids.blood), [`contact/separation.blood`](contact/separation.blood), [`contact/depth.blood`](contact/depth.blood), [`contact/hinge.blood`](contact/hinge.blood), [`contact/panel.blood`](contact/panel.blood), [`contact/sweep.blood`](contact/sweep.blood), [`contact/routes.blood`](contact/routes.blood), [`contact/access.blood`](contact/access.blood), [`contact/bearing.blood`](contact/bearing.blood), [`contact/loads.blood`](contact/loads.blood), [`contact/support.blood`](contact/support.blood), [`contact/bvh.blood`](contact/bvh.blood), [`contact/articulation/chains.blood`](contact/articulation/chains.blood) | Oriented walls/doorways, continuous box/panel/limb sweeps, `WorkingSpace` routes, bearings, static equilibrium, BVH |
| Turned stock and mass | [`turned/solid.blood`](turned/solid.blood), [`turned/clearance.blood`](turned/clearance.blood), [`turned/stock.blood`](turned/stock.blood), [`turned/segment.blood`](turned/segment.blood), [`mass/properties.blood`](mass/properties.blood), [`mass/turned.blood`](mass/turned.blood), [`support/footing.blood`](support/footing.blood), [`support/occupancy.blood`](support/occupancy.blood) | Catmull-Rom `TurnedSolid` clearance/volume, `mass_properties` / hollow `shell_mass` inertia tensors, footing/occupancy helpers |
| Blue noise | [`blue_noise.blood`](blue_noise.blood) | Offline spatiotemporal rank mask generation, R8/R16/RG8/RG16 packing, Burley-scrambled `sobol_2d`/`sobol_nd` |

## Core algebra and camera invariants

- **Vectors and rotations:** `Vec3.length` uses an unscaled fast path in `[1e-150, 1e150]` and scaled norms outside it. Check input boundaries with `Vec3.is_finite()` and handle `normalized()` errors on zero vectors. Hamilton product `a.mul(b)` applies `b` then `a` without renormalizing; `Quat.conjugate()` inverts unit rotations.
- **Matrices, SVD, and dual quaternions:** `Mat3`/`Mat4` are row-major and multiply column vectors. `svd3` preserves `det(U) = det(V) = +1` with signed singular-value ordering `s0 >= s1 >= |s2|`. `DualQuat.normalized` enforces the rescaled Study quadric and rejects overflowing rigid translations; `DualQuat.blend` is sign-invariant.
- **Cameras and frustums:** `perspective` takes vertical FOV in radians (`[0, 1]` depth); `perspective_reversed_z_infinite` maps `z = -near` to `1.0` and `z = -inf` to `0.0`. `project_point` retains offscreen coordinates. `reproject_vertical_vframe` builds a 9:16 lens sharing the world pose and anchor ray.
- **Exact predicates and diffuse transfer:** `orient2d`/`orient3d` escalate from subnormal-guarded float filters through Shewchuk expansions to exact integer arithmetic ([`geometry/exact_int.blood`](geometry/exact_int.blood)). `Triangle.projected_solid_angle` clips emitting faces to the receiver hemisphere with exact integer horizon intersections (`[0, pi]` projected steradians; `view_factor = projected_sr / pi`).
- **Sweeps, routes, turned stock, and mass:** Continuous sweeps ([`contact/hinge.blood`](contact/hinge.blood), [`contact/panel.blood`](contact/panel.blood), [`contact/articulation/chains.blood`](contact/articulation/chains.blood)) use signed `+Y` rotation (`+X` toward `-Z`); only `lower_m > margin_m` certifies clearance, and exhausting 32,768 evaluations fails with `.Unresolved`. [`WorkingSpace`](contact/routes.blood) verifies floor `SurfaceId` footing and blocking solids (omit the floor from walking obstacles; match adjacent segment endpoints exactly). [`mass_properties`](mass/properties.blood) rejects duplicate `PieceId`s and overlaps, returning world-axis `inertia_kg_m2`.

## Check a bearing or attachment

Use local metres in the contact ABI: subtract one site origin before calling [`Obb3D.from_pose`](contact/separation.blood), which checks float32 spacing via `Vec3.resolves_f32` (default `0.0001 m`, verified in [`../render/plan/survey_tests.blood`](../render/plan/survey_tests.blood)). Use [`RigidFrame.carry_box`](contact/faces.blood) and `face_rim` to obtain a [`SurfaceId`](contact/clearance.blood) (owner, piece with `piece_offset`, and face bit `1..32` for `-X, +X, -Y, +Y, -Z, +Z`).

```blood
let pad = floki_math.box_joint(board, top, foot, underside)?
let load = floki_math.coplanar_load([pad], masses, gravity_m_s2, tolerance_m)?
let stable = pad.fits(0.000002) && load.can_rest(static_friction, required_inset_m)
```

[`box_joint`](contact/bearing.blood) verifies opposing faces; `box_bearing` measures an explicit 3..256-corner convex rim. [`pad.load`](contact/loads.blood) and [`coplanar_load`](contact/support.blood) require coplanar, same-facing patches with disjoint interiors and gravity pressing into the plane, returning reaction (N), moment (N*m about first patch centroid), and `tip_margin_m`.

## Generate a spatiotemporal rank mask

Use [`BlueNoise.generate`](blue_noise.blood) offline with `BlueNoiseShape {}` for a 128 x 128 x 64 torus (power-of-two extents in `1..=256`, product `<= 1,048,576`). The seed fixes the fill order, minimizing pair energy over up to 48 candidates per round using an XY Gaussian (sigma `1.9`, radius `6`) and same-pixel temporal Gaussian (sigma `1.2`, radius `4`), rounded to Q24 at 8 payload bytes/voxel.

- Read `rank(x, y, frame)` (16-bit wrapping code) or `sample` (`[0, 1)`).
- Pack tightly in X, Y, frame (fastest to slowest) via `pack(.Byte)` (R8), `pack(.Word)` (LE R16), or `pack_pair(other, .Byte | .Word)?` (RG8/RG16). Divide bytes by `256` and words by `65536`; shift byte ranks left 8 bits before `rank_direction` / `rank_sphere`.
- `sobol_2d(index, seed)` and `sobol_nd(index, seed, mut coordinates)?` (1..10 dims) use Gray-code directions with Burley scrambling; keep `seed` fixed across a prefix.

## Verification

Run from the workspace root:

```sh
blood --frozen test pkg/math
blood --frozen test pkg/math/blue_noise_tests.blood --engine native --release --slowest 10
```
