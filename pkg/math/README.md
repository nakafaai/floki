# Geometry, linear algebra, cameras, and numerical math

`floki_math` is a Layer 0 zero-capability (`caps: []`) Pure Blood library built on deterministic double precision (`f64`) with explicit GPU `f32` conversion helpers.

## Core vectors, quaternions, and easing

The [vector types](vectors.blood) use double precision with `Vec3.length` taking the unscaled `sqrt(dot(a, a))` fast path in `[1e-150, 1e150]` and overflow-safe / underflow-safe scaled norms outside that range. `axis_angle` takes radians and uses `std.f64.sin_cos` on the half angle to construct its quaternion. Use `Vec3.is_finite()` to check all three coordinates at an input boundary. A finite vector can still have zero length. Call `normalized()` when a direction is required and handle its error.

Use `Quat.IDENTITY` for a neutral rotation. The Hamilton product `a.mul(b)` applies unit rotation `b` first and `a` second. Multiplication preserves the input magnitudes without normalizing the product. `q.conjugate()` rotates in the opposite direction when `q` is a unit quaternion.

## Cameras, reversed-Z projections, and frustum culling

[Camera matrices](camera.blood) store rows and multiply column vectors. The view looks down negative Z. Supply a vertical field of view in radians to `perspective`. Standard depth runs from zero to one. `project_point` returns normalized coordinates with a top-left origin and keeps offscreen coordinates for measurement.

`reproject_vertical_vframe` takes the horizontal anchor in the master image and a field-of-view increase in degrees. The resulting 9:16 lens keeps the anchor ray centered. Both lenses use the same world pose.

[Frustum and reversed-Z projections](frustum.blood) add `perspective_reversed_z_infinite` (mapping `z = -near` to depth `1.0` and `z = -inf` to depth `0.0`), `perspective_reversed_z`, `Plane`, and Gribb-Hartmann 6-plane `Frustum` extraction supporting standard `[0, 1]`, finite Reversed-Z `[1, 0]` (including large far distances such as `far = 1e12`), and infinite Reversed-Z projections with projective rescaling invariance, strict rejection of degenerate side planes, sphere and AABB (`FrustumRelation`) tests, and convex spotlight/meshlet cone culling using scaled `|normal x dir|` with conservative tangent error margins.

## Matrices, 3x3 SVD, polar decomposition, and dual quaternions

Matrix algebra is organized under `matrix/`: [`matrix/mat3.blood`](matrix/mat3.blood) provides row-major `Mat3` (`IDENTITY`, `add`, `mul`, `transpose`, `det`, `skew` with `Mat3.skew(v).transform(u) == v.cross(u)`, exact 3x3 cofactor `solve_or_zero`, combined exponent-space row/column equilibrated `inverse` with range-safe `A * A^-1` and `A^-1 * A` residual verification, `transform`, `from_quat`, `to_quat`, `normal_matrix_from_mat4`, and `f32` row/col-major GPU arrays), [`matrix/mat4.blood`](matrix/mat4.blood) provides `Mat4` extensions (`IDENTITY`, `from_trs`, `det`, affine-block and combined exponent-space equilibrated `inverse`, `transform_point`, `transform_point_affine`, `transform_point_checked`, `transform_dir`, and `f32` upload arrays), and [`matrix/svd3.blood`](matrix/svd3.blood) provides per-column exponent-preserving one-sided Jacobi `svd3` and `svd3_checked` (`Svd3`, `Svd3Report` with rotation-preserving `det(U) = det(V) = +1`, explicit signed singular-value ordering `s0 >= s1 >= |s2|` preserving mixed-scale reflections, and per-direction reconstruction verification), and right `polar_decomposition3` / `polar_decomposition3_checked` (`Polar3`).

[Dual quaternions](dual_quat.blood) extend `Quat` with `is_finite`, scaled `norm`, `normalized`, `dot`, shortest-arc `nlerp`, and small-angle-safe `slerp` with deterministic half-turn hemisphere tie-breaking, and provide `DualQuat` with rescaled Study-quadric `normalized` (rejecting non-finite inputs, overflows, and unrepresentable rigid translations), composition, checked and fallback rigid transforms (`transform_point_checked`, `transform_vector_checked`, `transform_point`, `transform_vector`), and sign-invariant `DualQuat.blend` for volume-preserving Dual Quaternion Skinning.

## Signed distances, collision geometry, and exact predicates

For sightlines, construct `math.Ray.new(eye, target.sub(eye))` from the world camera. [ContactShape.ray_depth](contact/depth.blood) returns the first hit in metres for a box, capsule or finite triangle. A hit blocks the target when its depth is strictly less than `eye.distance(target)`. An eye inside a solid gives zero. A miss returns `.None`. Handle invalid geometry as an error before drawing the frame.

[Oriented walls](contact/solids.blood) share the same jambs and lintel for rays, direct light and limb contact. Use `Obb3D.wall_with_doorway` with a finite, nonzero rotation. For carved furniture, supply hollow centres in world metres and half extents along the furniture axes. A flush face must reproduce the registered centre when transformed back to world coordinates. [Aperture tests](contact/aperture_tests.blood) distinguish a through cut from a thin backing.

[Box separation](contact/separation.blood) measures the gap between oriented solids in metres. A positive value means separation, zero means tangency and a negative value gives the signed penetration. At a corner the distance includes every separated coordinate. For a doorway the result is the minimum over the solid pieces. Test support against the intended bearing face as well, since touching a side cannot carry a vertical load.

Use a [hinge sweep](contact/hinge.blood) to check a moving part against each stationary obstacle. Supply a closed reference box with its full thickness and a world pivot. Angles are absolute offsets from that reference. Positive rotation about +Y carries +X toward -Z. Keep both angles within one turn of zero and the total travel within one turn. Reversing the angles checks the closing stroke.

```blood
let arc = floki_math.HingeArc { pivot, start_rad: 0.0, end_rad: std.f64.PI * 0.5 }
let gap = floki_math.sweep_hinged_box(leaf, arc, obstacle, 1e-6)?
```

Compare `gap.lower_m` with the required clearance. The closest observed pose has distance `gap.witness_m` at `gap.angle_rad`. Replay that pose with `arc.frame(gap.fraction)?.carry_box(leaf)?` in the scene. The two distances differ by at most the requested tolerance. Use a tighter tolerance to resolve a threshold between them. An unresolved interval fails with `.Unresolved`. The [tests](contact/hinge_tests.blood) include a thin obstruction between two clear poses and a tilted assembly with an offset pivot.

### Sweep a box against a finite panel

Use [sweep_box_panel](contact/panel.blood) for a moving `Obb3D` and one fixed, two-sided `SurfaceTriangle`. Give the box its half extents and reference orientation. Put both shapes and the hinge pivot in the same world frame, in metres. A translation is the total displacement over the stroke. A hinge uses the signed +Y convention above.

```blood
let slide = floki_math.sweep_box_panel(box, .Translate(floki_math.vec3(0.4, 0.0, 0.0)), panel, 1e-6)?
let swing = floki_math.sweep_box_panel(box, .Hinge(arc), panel, 1e-6)?
let clear = slide.lower_m > margin_m && swing.lower_m > margin_m
```

Each call checks one motion from the reference pose. A [ChainMinimum](contact/sweep.blood) brackets the least signed distance over the entire stroke. A positive gap means separation. The magnitude of a negative value gives the shortest translation that brings the two overlapping convex pieces to tangency at that pose. Only `lower_m > margin_m` proves clearance for a finite, nonnegative margin. If the margin falls inside the interval, tighten the tolerance or leave the decision unresolved.

The sampled upper bound `witness_m` includes a rounding allowance. Its `fraction` locates the sampled pose along the stroke and need not be the first contact. The `first` identity includes the box's piece offset and the occupied jamb or lintel index. The `second` identity belongs to the panel. Distinct pieces may have the same nonzero owner. Duplicate identities, invalid geometry and invalid travel fail the query. A positive finite tolerance sets the maximum interval width in metres. Insufficient precision or exhaustion of the 32,768 pose evaluations returns `.Unresolved`.

The [reference cases](contact/panel_tests.blood) include a box with 50 mm half extents that travels from x = −0.2 m to +0.2 m. The two endpoints clear the panel by 150 mm. The box penetrates it by 50 mm halfway through the stroke.

[Signed distance primitives](sdf.blood) define `Aabb`, `Ray`, `Capsule`, `Sdf`, and CSG operators (`smooth_min`, `intersection`, `difference`).

Collision geometry and exact predicates live under `geometry/`: [`geometry/primitives.blood`](geometry/primitives.blood) provides `Obb` (containment, closest point, support, uninflated 15-axis SAT `intersects_obb` (with optional contact slop) with rounding bounds proportional only to accumulated terms) and `Triangle` (scale-invariant normal, area, `barycentric`, `barycentric_checked`, collapsed-edge-safe Voronoi `closest_point`, and relative-parallelism Moller-Trumbore `ray_intersect`), [`geometry/gjk.blood`](geometry/gjk.blood) and [`geometry/epa.blood`](geometry/epa.blood) provide scale-invariant `ConvexHull` GJK/EPA (`gjk_intersect` ranking supports in translated, power-of-two scaled frames with exact rounding-band tie resolution and returning `Separated`, `Intersecting`, or `Indeterminate`, and `epa_penetration` (with optional iteration limit) validating seed witnesses against the supplied hulls, simplex rank, outward winding, and non-negative support gaps), and [`geometry/exact_int.blood`](geometry/exact_int.blood) with [`geometry/predicates.blood`](geometry/predicates.blood) provide three-tier adaptive exact `orient2d` / `orient2d_checked` and `orient3d` / `orient3d_checked` predicates combining underflow/subnormal-guarded fast floating-point filters, exponent-scaled Shewchuk expansions on exact `TwoDiff` pairs, and an exact arbitrary-precision signed integer fallback across all finite binary64 scales.

## Measure diffuse transfer from a triangle

Use [Triangle.projected_solid_angle](geometry/projected_solid_angle.blood) for one unoccluded, uniformly radiating face. Supply its vertices and the receiving point in the same frame in metres. Wind the vertices so `(b - a) × (c - a)` points out of the emitting side. The receiver normal points into the receiving hemisphere and can have any finite, nonzero length.

```blood
let projected_sr = patch.projected_solid_angle(receiver_m, receiver_normal)?
let irradiance_w_m2 = radiance_w_m2_sr * projected_sr
let view_factor = projected_sr / std.f64.PI
```

The result is the integral of the receiver cosine over the visible hemisphere occupied by the face, in projected steradians from zero to π. It already accounts for source area, both cosines and inverse-square falloff. Multiply by radiance once, or use the differential-to-patch view factor above with diffuse radiosity in W/m². For a mesh, sum disjoint visible triangles once and resolve occlusion separately. A closed inward-facing surface around the point fills π projected steradians.

The query returns zero for a back face, a coplanar receiver (including exact contact), or a patch wholly below the horizon. Nonfinite coordinates, a zero or nonfinite normal, and collinear vertices fail validation. There is no minimum distance. As the gap tends to zero above an interior point with opposing normals, the integral tends to π.

Every horizon crossing uses the original coordinates. The query forms the edge plane and its intersection with the horizon using the [orientation predicates' integer arithmetic](geometry/exact_int.blood), then normalizes the resulting directions in `f64`. It also reconstructs the plane this way for nearly parallel or opposite rays, where a very small offset can determine the arc.

If rounding collapses the clipped polygon to fewer than three resolved edges, the query fails with `.OutOfRange`. A resolved polygon can still yield a subnormal value or round to zero when its area underflows. An integral outside the physical range by more than roundoff also fails with `.OutOfRange`.

[Goral et al. (1984), equations 9 to 12](https://people.computing.clemson.edu/~ekp/courses/dpa8090/assets/papers/1984Goral.pdf) give the diffuse form-factor convention. The implementation clips the polygon to the receiving hemisphere as in [Peters (2021), section 3.1](https://momentsingraphics.de/Media/Siggraph2021/peters2021-brdf_importance_sampling_for_polygonal_lights-paper.pdf) and applies [Lambert's polygon integral](https://www.cs.cornell.edu/courses/cs5625/2019sp/slides/09area-lights.pdf#page=3). Each oriented great-circle edge contributes half its angle times the dot of its unit pole with the receiver normal. The angle uses `atan2(|u × v|, u · v)`. The [tests](geometry/projected_solid_angle_tests.blood) compare the result with a direct area integral and the square of half-width 1 m at height `h`, whose axial projection is `4 atan(1 / sqrt(1 + h²)) / sqrt(1 + h²)`.

## Check a person's route and working space

An open leaf can clear a table and still leave a person trapped. Use [WorkingSpace](contact/routes.blood) for a supported route. Supply the person's occupied dimensions, the assembly and the surrounding solids in world metres. Use the same signed +Y yaw as the [box sweep](contact/hinge.blood). Construct each `BodyMotion` with its centre at both ends, half extents down to the soles and absolute start and end yaw. The centre moves on a line while yaw varies linearly. Allow for clothes, carried objects and stride.

```blood
let space = floki_math.WorkingSpace { floor, surface, contact_m, margin_m, tolerance_m }
let use_door = space.operate(approach, stroke, departure, leaf, arc, hand, obstacles, leaf_margin_m)?
let pull_chair = space.withdraw(chair, travel_m, pull, exit, fixed, chair_margin_m)?
let usable = use_door.clear() && pull_chair.clear()
```

Use the named floor's actual `SurfaceId` (owner, piece and one face). The full footprint must stay on that level, upward face. A positive `contact_m` allows vertical error at the soles in either direction. A missing or mismatched face fails the query. `.SupportGap` identifies floating or sinking and `.SupportEdge` measures lost footing including during a turn. Use `space.support(body)?` for the bearing alone and `space.passage(body, obstacles)?` for a supported walk. Supply every blocking part including the lintel and low shelves. Leave the supporting floor out of the walking obstacles.

- `operate` checks the approach with the leaf held at the starting angle, the synchronized stroke with reach, then departure with the leaf held at the final angle. Keep the leaf out of `obstacles`. Inspect `approach`, `stroke` and `departure` separately. Repeat for each moving panel about the same pivot. Reverse the body path and both angles to check closing.
- `withdraw` takes an upright floor-standing box, for example a chair, and a horizontal displacement. Keep the chair out of `fixed`. Its yaw stays fixed. The person moves simultaneously during `pull`, then follows `exit` with the chair parked. Inspect `furniture`, `operator` and `exit`. Supply the actual pose of other movable furniture in each obstacle list. For a seated pose use separate rig and [bearing checks](#check-a-bearing-or-attachment). The withdrawal test requires the body to stay outside the chair.
- At each join, copy the previous end centre and yaw to the next start and keep the same half extents. A discontinuity fails with `.InvalidInterval`. Each witness fraction is local to its phase. Errors and a false `clear()` both prevent acceptance. These tests verify the supplied paths and one supporting face, without finding routes or inferring omitted obstacles. See the [complete examples](contact/routes_tests.blood).

### Check individual motion segments

The [lower-level queries](contact/access.blood) isolate obstruction and reach from support. Pair each with `space.support(body)?` when assembling a longer route.

1. Call `walk_clearance(body, obstacles, margin_m, tolerance_m)?` on each approach segment. Include the closed leaf.
2. Call `operating_clearance(body, leaf, arc, reach, obstacles, margin_m, tolerance_m, leaf_margin_m)?` while the grip moves with the leaf. The two paths share one time fraction. Repeat for each moving piece with the same pivot. Keep all moving pieces out of the stationary set. Use `moving_clearance` for the grasped fitting itself to allow intended hand contact. This last query omits the arm and reach, so use the full query on the surrounding panels.
3. Check departure with the leaf at its final pose. For a closing stroke, reverse both the body motion and the hinge angles. Reuse the same reference grip.

`HandReach.shoulder_local_m` is relative to the body centre before yaw. `grip_m` is the world hand centre at zero hinge angle. The shoulder stays in the body box. The grip follows the signed arc. Supply a positive arm radius and maximum reach. A positive minimum reach can reserve room for the elbow. This straight capsule checks clearance along the reach. It cannot certify a bent arm, balance, gaze, grip strength or joint limits. Use the actual rig to test those.

The comfort margin applies to the body. The arm uses its radius. The optional mechanical margin defaults to zero. `lower_m` and `witness_m` already subtract the relevant allowance. A negative witness identifies a failing kind, obstacle or leaf ID, piece and stroke fraction. `clear()` requires a tested pair and a positive lower bound. Refine the tolerance if the bounds straddle zero. An empty walking set returns `.Open` with zero evaluations and cannot certify a route.

The [continuous test](contact/working.blood) bounds each moving point's departure from its endpoint chord by the maximum second derivative times the squared interval width divided by eight. It projects onto a fixed separating plane in world or leaf coordinates and subdivides when the bound is too loose. The query returns `.Unresolved` if a pair needs more than 32,768 evaluations or 48 subdivisions along a path. Use the same local origin for all inputs. The [examples](contact/access_tests.blood) include a trapped operator, a rotated cabinet and an unreachable grip.

For background, see [Schwarzer, Saha and Latombe on continuous paths](https://ai.stanford.edu/~latombe/papers/wafr02/collision.pdf), [Tang and colleagues on directed motion bounds](https://gamma-web.iacs.umd.edu/papers/documents/articles/2009/tang09.pdf) and [Box2D's discussion of missed rotational collisions](https://box2d.org/documentation/md_collision.html). The US Access Board distinguishes [maneuvering space](https://www.access-board.gov/ada/guides/chapter-4-entrances-doors-and-gates/) and [operable reach](https://www.access-board.gov/ada/guides/chapter-3-operable-parts/). All dimensions come from the caller. A pass establishes geometric clearance for those inputs, without a building-code certification.

## Measure turned stock

Define a [TurnedSolid](turned/solid.blood) by the centre of its bottom
cap in metres, a positive height and radius, and an ordered sequence of
`ProfileKnot { t, r }` measurements. The axis points along world +Y.
Empty knots describe a cylinder. Otherwise the first and last heights
are 0 and 1. Between adjacent measurements the same uniform Catmull-Rom
polynomial as the drawing supplies the radius, including any overshoot.
Negative radii between positive knots invalidate the whole solid.

`volume_m3()` integrates the filled cross sections, including shoulders
between knots. A vessel with an empty interior needs its inner surface
modeled separately. The [controls](turned/solid_tests.blood) check a
cylinder, a polynomial taper with a closed-form integral and invalid spans.

Use `part.against_post(other, travel_m, tolerance_m)?` for another
upright part, or `part.against_box(board, travel_m, tolerance_m)?` for
an upright solid board. The part translates horizontally. Zero travel
tests a still. For a swinging panel use
`part.against_leaf(board, arc, tolerance_m)?`. Only the leaf moves.
Reject tilted panels and pass individual boards for openings.

For parts at disjoint heights, the [clearance search](turned/clearance.blood)
first measures the facing end disks. This gives it an upper bound even
when the first span lies far from the other part. The search still checks
the curved profile for a closer shoulder. The [rail and hinge tests](turned/stock_tests.blood)
cover a translating post, a cap joint and a panel swinging in both directions.

For two curved spans, the widest disks can sit far from the closest
heights. Projecting each cubic onto a common direction bounds the
distance while accounting for both radius and height at each station.
The [shoulder tests](turned/clearance_tests.blood) check an analytic
gap at two interior stations and repeat a moving pair in reverse order.

The return value retains the two piece IDs, motion fraction and station
heights in world metres. Read `lower_m` for clearance. A positive lower
bound proves separation. A negative `witness_m` proves intrusion. A bracket
containing zero leaves the sign unresolved. In penetration, the shared
section records the smaller of radial interference and vertical escape,
which is a contact test only. See the [section](turned/clearance.blood)
and [motion](turned/stock.blood) queries.

For a static round fitting use
`part.against_segment(id, segment, tolerance_m)?` with a distinct
`PieceId` and an uncut `TaperedSegment`. This [query](turned/segment.blood)
returns the material fraction along the segment. It minimizes distance
from each ball centre to the filled stock minus the ball radius. The
[spout control](turned/segment_tests.blood) distinguishes contact at a
shoulder from a miss at the neck. A cut sole is rejected. All queries
return an error if their refinement or resolution limit is reached.

## Measure material and apply gravity

Give each homogeneous piece a unique `PieceId` and one [mass source](mass/properties.blood).
Use `.MeasuredKg(kg)` for the mass in kilograms recorded by a scale after
cutting the piece, or `.DensityKgM3(density)` for a known material density
in kg/m³. Both require positive finite values. Keep the measurement record
with the asset. A total weighing alone cannot locate the centre of mass of
an assembly made from different materials.

Use the same local datum and world axes for every part and contact.

- `MassPart.cuboid(id, center_m, size_m, rotation, source)?` takes the full
  local lengths in metres and a finite nonzero quaternion. For a solid
  board already in the contact representation, `board.solid_mass(source)?`
  uses the stored `Obb3D` half extents and piece offset. Doorways are
  rejected. Enter the actual boards around openings and empty bays.
  Leave out culling bounds, clearance volumes and duplicate drawing layers.
- `post.solid_mass(source)?` fills a `TurnedSolid` to its axis. For a
  vessel use [outer.shell_mass(cavity, source)](mass/turned.blood) with
  a second coaxial `TurnedSolid` describing the empty space. The cavity
  must stay within the height of the stock. Match the upper caps for
  an open top and raise the cavity base to leave a floor. The wall must
  have positive thickness across every cubic span. The cavity contributes
  no material and the remaining stock takes the outer piece ID.

```blood
let body = floki_math.mass_properties([
    board.solid_mass(.DensityKgM3(density))?,
    outer.shell_mass(cavity, .MeasuredKg(empty_vessel_kg))?,
])?
let load = pad.load([body.static_mass(max_step_m)?], gravity_m_s2, tolerance_m)?
let stable = load.can_rest(friction, inset_m)
```

`mass_properties` accepts one or more pieces and checks every pair.
Duplicate IDs fail even when far apart. An exact flush joint along a
world axis is allowed. Overlap or uncertain separation returns
`.Unresolved`. The enclosing box of a turned part only tests exclusion,
so nested or closely interlocking shapes may need a separate proof.
The [vessel tests](mass/turned_tests.blood) check annular volume, a
raised floor, a taper and a wall that breaks through between knots.

Read `volume_m3`, `kg`, `center_m` and `inertia_kg_m2` in double precision.
The symmetric `Mat3` is about the combined centre in world axes. Its
off-diagonal entries include the inertia tensor sign. The [assembly
tests](mass/properties_tests.blood) cover rotation, translation and tipping.
The calculation uses [Mirtich's mass integrals and parallel-axis relations](https://people.eecs.berkeley.edu/~jfc/mirtich/massProps.html)
and [Gauss-Legendre quadrature](https://dlmf.nist.gov/3.5#v) on the
annular sections. The highest polynomial degree is twelve.

`static_mass` checks the requested float32 spacing (default 0.0001 m)
before converting the centre for a [bearing](#check-a-bearing-or-attachment).
Reserve that precision in the support margin. Supply acceleration in
m/s² to obtain reaction in N and moment in N·m. Check the contacts between
pieces separately. Combining their masses establishes no attachment or
support capacity.

## Check moving limbs and a grip

For one moving segment and a fixed shape, [sweep_segment](contact/sweep.blood)
reports an observed contact and a lower bound for the full interval.
The lower bound cannot exceed an observed gap. If a rounded support
projection contradicts the midpoint, the sweep uses the motion bound
and subdivides as needed. [Regression cases](contact/sweep_bounds_tests.blood)
cover a heel and both arm segments moving alongside narrow boards.

Use the [chain queries](contact/articulation/chains.blood) when individual shoulder, elbow, wrist, palm or seated body pieces follow different paths. Build each `MovingSegment` from a unique `PieceId { owner, piece }` and a [SegmentMotion](contact/sweep.blood) with two actual tapered poses. An owner is nonzero. Piece zero is valid. Both lists share one time fraction. Use one-element slices to inspect a particular pair.

```blood
let people = floki_math.sweep_chains(operator, seated, tolerance_m)?
let handle = floki_math.sweep_chain_box(operator, fitting, .Hinge(arc), tolerance_m, .Some(patch))?
let chair = floki_math.sweep_chain_box(seated, seat, .Translate(travel_m), tolerance_m)?
let clear = people.clear() && handle.clear() && chair.clear()
```

Use metres and the same reference frame for the rig and the set. Each endpoint and radius interpolates linearly. To carry an endpoint with a hinge, set `a_arc` or `b_arc` to `.Some(arc)` and supply that node's two positions at zero hinge angle. The rotation applies after interpolation. A fixed grip uses the same reference point twice. For an articulated joint use the same trajectory on both incident links. Split the timeline where the path changes. A certificate covers only the specified motion, so an arbitrary curved animation needs a matching motion model. Cut soles (`cut_y`) require a separate contact model and are rejected.

Use `.Translate(travel_m)` with a double-precision displacement from the starting box, zero for a stationary obstacle. For `.Hinge(arc)`, supply the original zero-angle box. Include every fitting, panel and adjacent part as a separate query, checking both actors against moving obstacles. Openings retain separate jamb and lintel identities.

The [grip patch](contact/articulation/grip.blood) names one `palm` piece and a single `face` by `SurfaceId`. Set `u_m` and `v_m` relative to the face centre in `face_rim` coordinates. U is the next local axis in cyclic X, Y, Z order. V is the following axis multiplied by the face sign. Choose positive `half_u_m` and `half_v_m` strictly inside that face. A positive `depth_m` specifies physical compression. The patch travels with the solid. All four sides and the material behind the patch still obstruct the palm. Other links see the full box. The patch permits contact. Verify continued engagement with the rig separately.

`minimum` reports the raw signed gap. `required` reports the gap against the remaining material after any permission. Both include the observed `first` and `second` IDs and `fraction`. The metric minimizes ball-to-ball distance minus both local radii, or signed centre-to-box distance minus the local radius. This measures the deepest individual ball contact. The lower and witness bounds include a rounding allowance and differ by at most `tolerance_m`. Only `clear(margin_m)` with strictly positive reserve against the required geometry passes. The default margin is zero. Reject query errors, including `.Unresolved` on insufficient precision or exhausted subdivision.

The [distance calculation](contact/distance.blood) pairs an attained contact with a supporting plane. The [time bound](contact/articulation/motion.blood) encloses every material coordinate using endpoint projections, a bound on angular acceleration terms and adaptive subdivision. See [the controls](contact/articulation/chains_tests.blood), [Tang et al. on directed motion bounds](https://gamma-web.iacs.umd.edu/papers/documents/articles/2009/tang09.pdf) and [Wang et al. on inclusion and continuous collision tests](https://arxiv.org/abs/2009.13349).

## Check a bearing or attachment

Use local metres in the contact ABI. [Obb3D.from_pose](contact/separation.blood) checks float32 spacing before converting the centre and half sizes. Subtract the same site origin from every participant first. [Vec3.resolves_f32](contact/separation.blood) compares the larger adjacent interval at the rounded magnitude with your requested step. The default for the pose bridge is 0.0001 m. The [site-offset test](../render/plan/survey_tests.blood) retains a 2 mm gap at 100 km using integer millimetres.

For a measured drawing, call [Obb3D.corners](contact/separation.blood) with the absolute piece number. Start at `piece_offset` and visit three slots for a doorway or one for a solid. Skip missing pieces. Bits 1, 2 and 4 of the vertex index select the positive local X, Y and Z sides. Pass all eight rotated world positions to [Aabb.from_points](sdf.blood) for the tight axis-aligned extents in metres. The [doorway test](contact/separation_tests.blood) leaves the opening empty and measures an offset lintel.

Use one [rigid frame](frame.blood) for the assembly. Call [RigidFrame.carry_box](contact/faces.blood) to place a part with the same transform as the camera and its targets. `Obb3D.half` holds half the local dimensions in metres. Obtain the actual face with `face_rim`. Its [SurfaceId](contact/clearance.blood) names the owner, the piece including its offset, and one face bit. Bits 1, 2, 4, 8, 16 and 32 are local −X, +X, −Y, +Y, −Z and +Z. Rotation carries those axes into the world.

```blood
let pad = floki_math.box_joint(board, top, foot, underside)?
let seated = pad.fits(0.000002)
```

[box_joint](contact/bearing.blood) checks that the two faces oppose each other. For an explicit polygon, `box_bearing(board, top, rim)` measures the entire convex rim, ordered around the perimeter in either direction, with 3 to 256 distinct corners. A turned vessel may supply its actual bearing ring. Check the rest of the object separately for penetration and movement. Positive `max_gap_m` measures lift. Negative `min_gap_m` measures intrusion. Negative `edge_margin_m` measures overhang. See [placement tests](contact/bearing_tests.blood) for working examples on rotated boards and doorway pieces.

For a seated patch, call [pad.load](contact/loads.blood) with the masses and their centres in world coordinates, the acceleration vector in m/s² and the same tolerance. Include the mass of the carrier. For an unfastened base, `can_rest` checks the friction coefficient and the required inset of the line of action from each edge. For a fixed attachment, inspect tension, compression, shear and the reaction moment about the pad centroid. The [load tests](contact/load_tests.blood) cover a shelf, a wall bracket and a ceiling. This static single-patch calculation reports demand. Fastener capacity and load sharing among independent brackets require separate data.

### Check one assembly on several feet

Measure each actual contact with `box_joint` or `box_bearing`. Supply the
complete slice of patches to [coplanar_load](contact/support.blood). Use
one patch for a continuous base. Include every mass once, in kilograms,
with centres in the same local metre frame as the receivers and rims.

```blood
let load = floki_math.coplanar_load(pads, masses, gravity_m_s2, tolerance_m)?
let stable = load.can_rest(static_friction, required_inset_m)
```

The patches must face the same way, share a plane and have disjoint
interiors. A shared edge is valid. Each corner must fit within the supplied
tolerance and the rounding range of its float32 coordinates. A resolved
gap, penetration or overhang fails the query, even with a loose tolerance.
Give the acceleration in m/s². It must press the assembly into the plane.

The result gives the total reaction in newtons and its moment in N·m about
the **first patch centroid**. The gravity line may pass between the feet.
`tip_margin_m` gives the smallest signed distance in metres to a supporting
line of the convex hull of all rim vertices. Zero is incipient tipping.
Require a positive inset for a stability reserve. Use one dimensionless
static friction coefficient valid at every patch. For different coefficients
their minimum gives a conservative test. No individual reaction, material
strength or contact pressure follows from the hull.

The [analytic controls](contact/support_tests.blood) cover a six-foot
assembly, diagonal edges and a tilted plane. See [Bretl and Lall, section
I.A](https://lall.stanford.edu/papers/bretl_eqmcut_ieee_tro_projection_2008_08_01_01/pubdata/entry.pdf#page=2)
on static equilibrium and [Caron, Pham and Nakamura, proposition
4](https://scaron.info/papers/journal/caron-tro-2016.pdf#page=6) on combining
support polygons.

## Splines, Morton 3D coding, and low-discrepancy sampling

For a turned profile, [UniformCubic](profile.blood) takes the previous, start, end and next radius shares. Repeat the boundary value for a missing neighbour. Compute `u` from the two station heights. Use `span.at(u)` for the drawing and `span.range(radius_m, 0.0)?` for the continuous radial limits in metres. Convert `max_u` back to a station with the same interval. The [profile tests](profile_tests.blood) show a vessel whose widest point falls between knots.

For an inclined axis and a unit measuring direction, pass the projected radial scale and the signed axial advance across the span. The range measures `scale * profile(u) + axial_delta * u` relative to the span origin. Evaluate both signs of the radial scale to cover the opposite sides of the surface. The extrema describe the continuous cubic in double precision. Include the drawing's rounding tolerance in a contact check.

[Curves and sampling](curves_sampling.blood) provide `CubicBezier3` (evaluation, tangent, de Casteljau subdivision, arc length), centripetal `CatmullRom3` evaluated around local knot origins with exact clamped interior endpoints, clamped uniform de Boor `BSpline3`, `BicubicBezierPatch` (`eval`, `partial_u`, `partial_v`, `normal`), 21-bit-per-axis 63-bit 3D Z-order coding (`MORTON3_MAX_COORD`, `MORTON3_MAX_CODE`, checked `morton3_encode_checked` / `morton3_decode_checked` / `morton3_from_unit_checked`, and truncating `morton3_encode` / `morton3_decode` / `morton3_from_unit`), strictly-below-one `halton` / `halton2d` / `halton3d`, and Joe-Kuo Gray-code Sobol (`SOBOL_MAX_DIMS`, checked `sobol_checked` / `sobol_scrambled_checked`, and wrapping `sobol` / `sobol_scrambled`).

## Generate a spatiotemporal rank mask

Use [BlueNoise.generate](blue_noise.blood) offline with `BlueNoiseShape {}` for a 128 by 128 by 64 torus. Each extent must be a power of two from 1 through 256 and the product cannot exceed 1,048,576. The seed fixes the ordering. Each round fills one void per frame, minimizing the incremental pair energy among 48 candidates or all remaining pixels when fewer remain. An XY Gaussian (sigma 1.9, radius 6 on each axis) and a same-pixel temporal Gaussian (sigma 1.2, radius 4) contribute independently. The kernel rounds once to Q24 and updates at most 177 cells per voxel. The three flat arrays use eight payload bytes per voxel.

Read `rank(x, y, frame)` for a wrapping 16-bit code or `sample` for its value in [0, 1). Use `pack(.Byte)` for R8 or `pack(.Word)` for little-endian R16. The tightly packed order is X, Y, frame from fastest to slowest. Generate a second mask with a different seed and call `pack_pair(other, .Byte)?` for RG8 or use `.Word` for RG16. Divide byte codes by 256 and words by 65536. For unit vectors, `rank_direction` decodes one angular rank and `rank_sphere` decodes an azimuth and height pair. Shift byte ranks left eight bits before either decode.

`sobol_2d(index, seed)` gives two coordinates. `sobol_nd(index, seed, mut coordinates)?` writes one through ten coordinates into caller storage. Both use the same Gray-code directions and [Burley scramble](https://jcgt.org/published/0009/04/01/) as `sobol_scrambled`. Keep the seed fixed across a sample prefix.

Run `blood --frozen test pkg/math/blue_noise_tests.blood --engine native --release --slowest 10` for the [spectral and sampling checks](blue_noise_tests.blood). The full-size test checks the heap budget, histograms, all 64 spatial spectra and all pixel time series. Its elapsed test time includes verification. The convergence check compares finite-sample RMS errors on the unit-square integral of x times y.

## Lie algebra, 3D PGA, and sparse CSR PCG

[Lie algebra](matrix/lie.blood) provides `So3` (`hat`, `vee`, `exp`, `exp_mat3`, `log`, `log_mat3` with small-angle Taylor expansions and deterministic half-turn hemisphere tie-breaking) and `Se3` (`exp`, `log`, 6x6 `adjoint` / `AdjointSe3`, and sign-invariant left-invariant geodesic `interpolate`).

[3D Projective Geometric Algebra](pga.blood) implements `R(3,0,1)` with `PgaPlane`, `PgaPoint`, Plucker `PgaLine`, and 8-component `PgaMotor` (`is_finite`, `mul`, `reverse`, rescaled finite Study `normalized`, `from_translation_rotation`, checked and fallback sandwich transforms `apply_point_checked` / `apply_plane_checked` / `apply_line_checked` / `apply_point` / `apply_plane` / `apply_line`, meet/join incidence operations, and deterministic half-turn screw `exp` / `log` / `log_checked` / `slerp`).

[Sparse CSR PCG](sparse_pcg.blood) provides `CsrMatrix` (overflow-safe two-pass `validate`, `spmv`, `is_symmetric`, `diagonal`, `is_diagonally_dominant`, `validate_spd`, `jacobi_preconditioner`) and deterministic Jacobi-preconditioned Conjugate Gradient (`pcg_solve` returning `PcgResult` with `PcgStatus`: `Converged`, `MaxIterations`, `Stagnated`, or `CurvatureBreakdown`, scaled norms/dot products, verified true residuals, and exact completed iteration counts).

## Verification

Run `blood --frozen test pkg/math` to execute the unit test suite across all modules.
