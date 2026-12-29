# Spindrift

Spindrift is a five-second study of a wave crossing a rock sill. The camera looks into a shallow channel between two headlands. Sunlight moves across the sand before the crest arrives. The leading jet reaches its apex at **2.00 seconds**, on frame 60 at 30 frames per second. The camera follows the foam into the pool and settles on the bed as the current reverses.

## Sample the shot

The [scene builder](../pkg/render/spindrift.blood) accepts seconds from 0 through 5, in a world with metres and positive Y up. For the 150 frame starts use `frame.to_f64() / 30.0` with `frame` in `0..150`. The endpoint is available for shutter and continuity checks. Nonfinite times and times outside the shot fail with `spindrift.seconds`.

Build the pool once per sequence to reuse the solved flow, particle releases and static geology. Each exposure owns its triangle stream, medium and light samples. A caller that propagates `floki_core.FlokiError` can inspect the crest with the following code.

```blood
let pool = floki_render.Spindrift.new()?
let crest = pool.exposure(2.0)?
assert crest.sun_gain.len() == 89088
assert crest.scene.triangles[crest.sun_gain.len()].surface == .Liquid
```

For one exposure use `floki_render.spindrift_exposure(seconds)?`. The convenience function `floki_render.spindrift_scene(seconds)?` returns the [film scene](../pkg/gpu/film.blood) alone. It discards the separate sunlight multipliers.

## Bind the daylight

Use the supplied lens, sun direction, sunlight, sky and horizon. The local emitter has zero intensity. Each sample has an independent focus distance and aperture radius. Preserve the same world coordinates across shutter samples and accumulate the linear samples and raw moments with matching weights. The [Windows exposure interface](../pkg/gpu/film_windows.blood) takes a film scene and a strip of sensor rows. The [film guide](../pkg/gpu/README.md#expose-a-linear-film-strip-on-windows) describes the device inputs.

The first `sun_gain.len()` triangles form the bed. Entry `sun_gain[i][j]` belongs to vertex `j` of triangle `i`. Interpolate the three values with the hit barycentrics. Multiply **only incident direct sunlight** by this gain. All later triangles use a gain of one. Keep material reflectance and sky illumination unchanged. The values range from 0 through 64. Flat water over a level floor gives one in the interior.

The [light calculation](../pkg/render/spindrift_sun.blood) uses the normals on the moving [water mesh](../pkg/render/spindrift_surface.blood). Snell refraction directs ray bundles onto the triangulated bed. Four equal source areas per cell deposit flux with normalized tent weights. Contributions add where the projected surface folds. The receiver normal accounts for the footprint of a flat interface on a slope. The coarse outer perimeter tapers to unit gain.

The [scene builder](../pkg/render/spindrift.blood) transfers each gain into the corresponding floor vertex. It enables solar transmission through the water. The [camera](film-studies.md) computes visibility, Fresnel loss and absorption along the straight shadow ray. The gain affects direct sunlight only. Use the separate gain array for inspection. Applying it again would count the focusing twice.

## Follow the water

- The [shore-normal solver](../pkg/physics/spindrift.blood) advances the incoming pulse at 240 Hz in 20 mm columns. Hydrostatic reconstruction balances water at rest. The open sea exchanges mass and the landward wall reflects the wave. An oblique arrival delay and a winding ledge place this transect across the pool.
- A [finite-depth spectrum](../pkg/physics/capillary.blood) rides the solved elevation and current. The [mesh](../pkg/render/spindrift_grid.blood) uses 8 mm cells near the action and continues past the camera and both banks.
- [The breaking lip](../pkg/render/spindrift_lip.blood) samples successive launches across the sill. Local stretching thins the sheet until it opens. The two sides and exposed rims give transmission rays an exit. Detached [spray](../pkg/render/spindrift_spray.blood) follows ballistic trajectories under gravity.
- [Air pockets](../pkg/physics/spindrift_air.blood) follow the current while their downward impulse relaxes toward a buoyant rise. [Entrained bubbles](../pkg/render/spindrift_foam.blood) have inward liquid normals. Surfaced clusters follow the water triangles. The unresolved population feeds the film volume with a normalized three-dimensional kernel.
- The [rock meshes](../pkg/render/spindrift_coast.blood) extend around the camera. [Weathering](../pkg/render/spindrift_mineral.blood) combines curvature, mineral seams, grain, surface height and recent run-up. The high-water mark decays on a 3.2-second time scale. Reflection and refraction rays see the same geometry as the lens.

This is a reduced model. The long wave uses one transect. Spray, air pockets and the lip sample its motion without feeding momentum back into the bulk flow. The air volume uses a single-scattering approximation. The scene builder prepares the motion, geometry and flux on the host. The film backend owns ray traversal, shading, refraction and volume integration.

## Check the controls

```sh
blood --frozen test pkg/physics/spindrift_tests.blood --engine native
blood --frozen test pkg/render/spindrift_sun_tests.blood pkg/render/spindrift_air_tests.blood pkg/render/spindrift_tests.blood --engine native
```

The CPU controls check water balance, the return current, bubble force balance, ballistic timing, projected flux, mesh boundaries, camera framing and the floor prefix. They do not establish device performance, picture quality, audio quality or release readiness.
