# Geometry, linear algebra, cameras, and numerical math

`floki_math` is a Layer 0 zero-capability (`caps: []`) Pure Blood library built on deterministic double precision (`f64`) with explicit GPU `f32` conversion helpers.

## Core vectors, quaternions, and easing

The [vector types](math.blood) use double precision. `axis_angle` takes radians and uses `std.f64.sin_cos` on the half angle to construct its quaternion. Use `Vec3.is_finite()` to check all three coordinates at an input boundary. A finite vector can still have zero length. Call `normalized()` when a direction is required and handle its error.

Use `Quat.IDENTITY` for a neutral rotation. The Hamilton product `a.mul(b)` applies unit rotation `b` first and `a` second. Multiplication preserves the input magnitudes without normalizing the product. `q.conjugate()` rotates in the opposite direction when `q` is a unit quaternion.

## Cameras, reversed-Z projections, and frustum culling

[Camera matrices](camera.blood) store rows and multiply column vectors. The view looks down negative Z. Supply a vertical field of view in radians to `perspective`. Standard depth runs from zero to one. `project_point` returns normalized coordinates with a top-left origin and keeps offscreen coordinates for measurement.

`reproject_vertical_vframe` takes the horizontal anchor in the master image and a field-of-view increase in degrees. The resulting 9:16 lens keeps the anchor ray centered. Both lenses use the same world pose.

[Frustum and reversed-Z projections](frustum.blood) add `perspective_reversed_z_infinite` (mapping `z = -near` to depth `1.0` and `z = -inf` to depth `0.0`), `perspective_reversed_z`, `Plane`, and Gribb-Hartmann 6-plane `Frustum` extraction supporting standard `[0, 1]`, finite Reversed-Z `[1, 0]`, and infinite Reversed-Z projections with sphere, AABB (`FrustumRelation`), and exact convex spotlight/meshlet cone culling.

## Matrices, 3x3 SVD, polar decomposition, and dual quaternions

[Matrix algebra](matrix.blood) provides row-major `Mat3` (`IDENTITY`, `mul`, `transpose`, `det`, `inverse`, `transform`, `from_quat`, `to_quat`, `normal_matrix_from_mat4`, and `f32` row/col-major GPU arrays), `Mat4` extensions (`IDENTITY`, `from_trs`, `det`, `inverse`, `transform_point`, `transform_dir`, and `f32` upload arrays), deterministic one-sided Jacobi `svd3` (`Svd3` with rotation-preserving `det(U) = det(V) = +1` signed singular values for FEM and fracture), and right `polar_decomposition3` (`Polar3`).

[Dual quaternions](dual_quat.blood) extend `Quat` with `norm`, `normalized`, `dot`, shortest-arc `nlerp`, and small-angle-safe `slerp`, and provide `DualQuat` with exact Study-quadric normalization, composition, rigid point/vector transforms, and antipodal-aligned `DualQuat.blend` for volume-preserving Dual Quaternion Skinning.

## Signed distances, collision geometry, and exact predicates

[Signed distance primitives](sdf.blood) define `Aabb`, `Ray`, `Capsule`, `Sdf`, and CSG operators (`smooth_min`, `intersection`, `difference`).

[Collision geometry and exact predicates](geometry.blood) provide `Obb` (containment, closest point, support, 15-axis SAT), `Triangle` (normal, area, barycentric coordinates, Voronoi closest point, Moller-Trumbore ray hit), `ConvexHull` GJK/EPA (`gjk_intersect`, `epa_penetration`), and Shewchuk-style adaptive exact `orient2d` and `orient3d` predicates built on Dekker/Veltkamp Two-Product and Knuth Two-Sum floating-point expansions.

## Splines, Morton 3D coding, and low-discrepancy sampling

[Curves and sampling](curves_sampling.blood) provide `CubicBezier3` (evaluation, tangent, de Casteljau subdivision, arc length), centripetal `CatmullRom3`, clamped uniform de Boor `BSpline3`, `BicubicBezierPatch` (`eval`, `partial_u`, `partial_v`, `normal`), bijective 21-bit-per-axis 63-bit 3D Z-order coding (`morton3_encode`, `morton3_decode`, `morton3_from_unit`), `halton` / `halton2d` / `halton3d`, and Joe-Kuo Gray-code `sobol` with Owen-style hash scrambling (`sobol_scrambled`).

## Lie algebra, 3D PGA, and sparse CSR PCG

[Lie algebra](lie.blood) provides `So3` (`hat`, `vee`, `exp`, `exp_mat3`, `log`, `log_mat3` with small-angle Taylor expansions and exact near-pi handling) and `Se3` (`exp`, `log`, 6x6 `adjoint` / `AdjointSe3`, and left-invariant geodesic `interpolate`).

[3D Projective Geometric Algebra](pga.blood) implements `R(3,0,1)` with `PgaPlane`, `PgaPoint`, Plucker `PgaLine`, and 8-component `PgaMotor` (`mul`, `reverse`, Study `normalized`, `from_translation_rotation`, sandwich transforms `apply_point`/`apply_plane`/`apply_line`, meet/join incidence operations, and screw `exp`/`log`/`slerp`).

[Sparse CSR PCG](sparse_pcg.blood) provides `CsrMatrix` (`validate`, `spmv`, `is_symmetric`, `diagonal`, `is_diagonally_dominant`, `validate_spd`, `jacobi_preconditioner`) and deterministic Jacobi-preconditioned Conjugate Gradient (`pcg_solve` returning `PcgResult`).

## Verification

Run `blood --frozen test pkg/math` to execute the unit test suite across all modules.
