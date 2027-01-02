# Spindrift

Spindrift is a five-second study of a wave crossing a rock sill. The camera looks into a shallow channel between two headlands. Sunlight moves across the sand before the crest arrives. The leading jet reaches its apex at **2.00 seconds**, on frame 60 at 30 frames per second. The camera follows the foam into the pool and settles on the bed as the current reverses.

## Sample the shot

The [scene builder](../pkg/render/studies/spindrift/study.blood) accepts seconds from 0 through 5, in a world with metres and positive Y up. For the 150 frame starts use `frame.to_f64() / 30.0` with `frame` in `0..150`. The endpoint is available for shutter and continuity checks. Nonfinite times and times outside the shot fail with `spindrift.seconds`.

Build the pool once per sequence to reuse the solved flow, particle releases and static geology. Each exposure owns its triangle stream, medium and light samples. A caller that propagates `floki_core.FlokiError` can inspect the crest with the following code.

```blood
let pool = floki_render.Spindrift.new()?
let crest = pool.exposure(2.0)?
assert crest.sun_gain.len() == 89088
assert crest.scene.triangles[crest.sun_gain.len()].surface == .Liquid
assert crest.foam_start == crest.sun_gain.len() && crest.foam.len() > 0
```

For one exposure use `floki_render.spindrift_exposure(seconds)?`. The convenience function `floki_render.spindrift_scene(seconds)?` returns the [film scene](../pkg/film/scene.blood) alone. It discards the separate sunlight multipliers and foam coverage.

## Bind the daylight

Use the supplied lens, sun direction, sunlight, sky and horizon. The local emitter has zero intensity. Each sample has an independent focus distance and aperture radius. Preserve the same world coordinates across shutter samples and accumulate the linear samples and raw moments with matching weights. The [Windows exposure interface](../pkg/gpu/film/host/windows.blood) takes a film scene and a strip of sensor rows. The [film guide](../pkg/gpu/README.md#expose-a-linear-film-strip-on-windows) describes the device inputs.

The [lens path](../pkg/render/studies/spindrift/study.blood) combines a lateral track with an approach to the leading jet and a retreat over the shallow bed. The vertical half-angle tangent stays at 0.247. Sampled at 240 Hz, the eye travels 1.19 m and reaches 0.483 m/s. At 2.00 s the eye is near (0.274, 0.644, 0.519) metres. The nominal diameter of the leading drop projects to 13.5 pixels on a 540-row sensor before blur. Focus moves back through the water during the return flow.

The first `sun_gain.len()` triangles form the bed. Entry `sun_gain[i][j]` belongs to vertex `j` of triangle `i`. Interpolate the three values with the hit barycentrics. Multiply **only incident direct sunlight** by this gain. All later triangles use a gain of one. Keep material reflectance and sky illumination unchanged. The values range from 0 through 64. Flat water over a level floor gives one in the interior.

The [light calculation](../pkg/render/studies/spindrift/sun.blood) uses the normals on the moving [water mesh](../pkg/render/studies/spindrift/surface.blood). Snell refraction directs ray bundles onto the triangulated bed. Four equal source areas per cell deposit flux with normalized tent weights. Contributions add where the projected surface folds. The receiver normal accounts for the footprint of a flat interface on a slope. The coarse outer perimeter tapers to unit gain.

The [scene builder](../pkg/render/studies/spindrift/study.blood) transfers each gain into the corresponding floor vertex. It enables solar transmission through the water. The [camera](film-studies.md) computes visibility, Fresnel loss and absorption along the straight shadow ray. The gain affects direct sunlight only. Use the separate gain array for inspection. Applying it again would count the focusing twice.

### Select mineral surfaces

The pool, breaking sheet and spray use a cell spacing of about 4.2 mm. Their [light response](../pkg/gpu/film/shaders/whitewater.blood) follows the transported foam displacement. Moving that pattern changes how the froth scatters light, while its coverage still controls how much light reaches the bed.

The half-open interval `rock_start..rock_start + rock_count` contains the outcrops and gravel. The breaking sheet changes length, so read both fields from each exposure. Use a world-space mineral response only within this interval. Stone grain ranges from 430 to 950 per metre. The bed uses 314 per metre and the shell colonies use at least 1,100 per metre. Neither belongs to the stone interval.

The scene already binds [mineral shading](../pkg/gpu/film/shaders/mineral.blood) over this range. Check the packed liquid fraction in `contact.liquid` just above the waterline. Wet patches should pick up a reflection of the opposite wall. Compare the dry ridges against the same stone after the wash. Their fine grain stays anchored in metres.

### Bind surface foam

Entry `foam[i][j]` belongs to vertex `j` of triangle `foam_start + i`. The stream covers the pool, both sides and rims of the breaking sheet, then the airborne drops. Its length changes with the shot. For a populated stream, `foam_start + foam.len() == rock_start`. An empty buffer means clear water. Clear droplets keep zero coverage within the stream.

At a liquid hit, interpolate the three coverage values in [0, 1]. Give that fraction of the surface a rough scattering response to sun and sky. The remaining fraction transmits and reflects as water. Apply the same uncovered fraction to light passing through the interface. For fine pore detail, sample at `position.xz - foam_drift.xz` in metres. This displacement follows one tracer during the rush and return. Each resolved parcel has its own motion.

## Follow the water

- The [shore-normal solver](../pkg/physics/studies/spindrift/breaker.blood) advances the incoming pulse at 240 Hz in 20 mm columns. Hydrostatic reconstruction balances water at rest. The open sea exchanges mass and the landward wall reflects the wave. An oblique arrival delay and a winding ledge place this transect across the pool.
- A [finite-depth spectrum](../pkg/physics/capillary.blood) rides the solved elevation and current. The [mesh](../pkg/render/studies/spindrift/grid.blood) uses 8 mm cells near the action. Its dense reach extends 1.336 m seaward of the origin. Wavelengths that the widening outer cells cannot resolve fade out before sampling. The mesh continues past the camera and both banks.
- A scoured channel lengthens the path through water beyond the sill. The pool, lip and water surrounding air cavities share linear RGB transmittance of (0.806, 0.946, 0.978) per 0.1 m. The cross-channel erosion affects the optical geometry. The bulk current still follows the one-dimensional depth profile.
- A [deposit of fine sediment](../pkg/render/studies/spindrift/silt.blood) follows each gravel footprint. At preparation time the builder intersects the gravel with the bed and integrates a narrow band of silt with a longer tail toward shore. The deposit changes only the pigment and roughness of the sand. The moving sun pattern and foam contact use separate fields.
- The [surface material](../pkg/render/studies/spindrift/mesh.blood) estimates short-wave roughness from changes in the surrounding normals. This widens the reflection cone in rapidly bending water while retaining the same interface normals for refraction and flux projection.
- The [outflow](../pkg/render/studies/spindrift/break.blood) splits at two rock contacts. The leading jet originates at the intersection of the incoming crest and a displaced rock face. [The lip](../pkg/render/studies/spindrift/lip.blood) follows successive launches at 120 Hz. Thin edges retract faster under surface tension. Where adjacent flights pull apart faster than the feed and capillary recoil can sustain, the sheet tears. Separate strips can survive on both sides of a tear. Paired skins and exposed rims close the water volume. The [lip controls](../pkg/render/studies/spindrift/lip_tests.blood) check directed edge pairs and projected triangle overlap during the break.
- [Spray](../pkg/render/studies/spindrift/spray.blood) separates over the capillary time of each narrowing filament. Individual satellites leave at different positions, angles and speeds. The secondary streams lose 12 percent of the available head in the frame moving with the leading jet. A linearized drag law gives smaller drops more horizontal wind drift. Gravity sets their vertical motion. The leading jet follows a ballistic arc. A Weber number based on slip and drop diameter controls gas capture. The microbubble fraction drains during flight. The leading jet and the smallest satellites remain clear. Larger impacts inject air where the descending drop meets the moving surface.
- The [plunging jet](../pkg/render/studies/spindrift/ripples.blood) excites four short gravity-capillary bands at the leading drop's first return. The envelope travels at the group speed while each wave travels at its phase speed. The local current shears the rings. Later drops land on this displaced interface. The [ripple controls](../pkg/render/studies/spindrift/ripple_tests.blood) compare the radial energy estimate with the incoming kinetic energy and check how the changing normals focus sunlight.
- The [shoreline](../pkg/render/studies/spindrift/shore.blood) follows intersections between the displaced water surface and the exposed rocks. Local flow against and along each face supplies a narrow froth deposit on the water side. The estimate integrates recent transport with exponential drainage. A spatially varying porosity controls how much air each patch retains.
- [Air pockets](../pkg/physics/studies/spindrift/air.blood) follow the current while their downward impulse relaxes toward a buoyant rise. The volume of the emerging spherical cap feeds [surface foam](../pkg/render/studies/spindrift/foam.blood). The largest pockets retain a small submerged cavity. Opposing vortices stretch [material lines](../pkg/render/studies/spindrift/lace.blood) through the wake. Each line distributes its projected area across the water vertices. Optical depths add where strands overlap.
- [Return currents](../pkg/render/studies/spindrift/boil.blood) begin when plunging pockets start to rise. The builder groups nearby impulses by their entry positions and follows their moving centres. Water spreading from below pushes emerged foam into rims. The [transport controls](../pkg/render/studies/spindrift/boil_tests.blood) compare the same parcels with and without this motion, checking clear openings and the total projected area before overlap.
- Unresolved submerged air follows short, tilted wakes on an 8 mm lattice. A normalized three-dimensional kernel distributes each wake's optical cross section. The active volume has 176 by 52 by 188 cells in X, Y, Z order with X varying fastest.
- The [rock meshes](../pkg/render/studies/spindrift/coast.blood) extend around the camera. Intersecting joint planes and eroded layers shape the shore. Small [cleavage chips](../pkg/render/studies/spindrift/spall.blood) cluster along changes in slope. Each has a buried base and less than 6 mm of relief. The three rocks at the sill use finer tessellation. Each vertex shares a normal fitted to the surrounding displaced faces.
- [Weathering](../pkg/render/studies/spindrift/mineral.blood) combines curvature, oxide, calcite, salt and moisture. The high-water mark decays on a 3.2-second time scale. Local run-up and pores break up the tide line. [Calcite shells](../pkg/render/studies/spindrift/calcite.blood) settle in clusters on the actual rock triangles. Available space limits each shell's growth. Reflection and refraction rays see the same geometry as the lens.

This is a reduced model. The long wave uses one transect. Spray, air pockets and the lip sample its motion without feeding momentum back into the bulk flow. The air volume uses a single-scattering approximation. The scene builder prepares the motion, geometry and flux on the host. The film backend owns ray traversal, shading, refraction and volume integration.

## Inspect a sequence

| Time | What to inspect |
| --- | --- |
| 0.30 s | Follow sunlight through the clear surface to the sand. Check that the pigment stays fixed while the highlights move. |
| 2.00 s | Look for a distinct leading drop above the folded lip. Check its motion on both sides of frame 60. |
| 2.63 s | Watch the foam separate into small openings and denser rims. Check the submerged wakes for bright flashes. |
| 3.43 s | Follow the surviving foam toward the sill. Look for ripples moving through the gaps and changing the light on the bed. |
| 4.93 s | Check the exposed wet edges and the focus on the bed. |

## Reproduce the controls

Use Blood 0.0.30 from the repository root. Fetch the locked dependencies before the first frozen run.

```sh
blood pkg fetch
blood --frozen test pkg/physics/studies/spindrift/breaker_tests.blood --engine native
blood --frozen test pkg/render/studies/spindrift/sun_tests.blood pkg/render/studies/spindrift/ripple_tests.blood --engine native
blood --frozen test pkg/render/studies/spindrift/air_tests.blood --engine native
blood --frozen test pkg/render/studies/spindrift/study_tests.blood pkg/render/studies/spindrift/sight_tests.blood --engine native
blood --frozen test pkg/render/studies/spindrift/coast_tests.blood pkg/render/studies/spindrift/break_tests.blood --engine native
blood --frozen test pkg/render/studies/spindrift/shore_tests.blood pkg/render/studies/spindrift/boil_tests.blood --engine native
blood --frozen test pkg/render/studies/spindrift/lip_tests.blood pkg/render/studies/spindrift/flow_tests.blood --engine native
blood --frozen test pkg/render/studies/spindrift/silt_tests.blood --engine native
```

The [sight probes](../pkg/render/studies/spindrift/sight_tests.blood) check triangle intersections at the rock contact, along the camera path to the clear leading drop on frames 59 through 61 and through water to the bed. The [rock controls](../pkg/render/studies/spindrift/coast_tests.blood) compare shading normals with displaced faces and estimate facing disagreements at triangle centres. The [breaker checks](../pkg/render/studies/spindrift/break_tests.blood) cover dolly motion, mesh spacing at the 16:9 frame perimeter on a reference plane 30 mm below sea level, launch heights, ballistic timing and the handoff from falling drops to air pockets. The [sediment controls](../pkg/render/studies/spindrift/silt_tests.blood) compare a grounded pebble with a raised one and verify that changing sunlight leaves the bed material fixed. Other CPU controls cover water balance, buoyant rise, foam transfer, projected flux, mesh closure, framing, replay and the triangle budget.

Run `blood --frozen bench pkg/cli/film/scene_bench.blood -k bench_spindrift_crest --samples 6` to [measure preparation of the crest](../pkg/cli/film/scene_bench.blood). Each measured step builds the triangle stream, light samples and air volume at 2.00 seconds. The pool is prepared outside the loop. This measures host work only. Device performance, picture quality and audio need separate checks.
