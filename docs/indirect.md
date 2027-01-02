# CPU camera transport

Use [`shade_camera`](../pkg/render/indirect/pipeline.blood) to inspect a lens sample in a triangle or sphere world. It returns unclamped, scene-linear RGB with separate terms for visible sources, direct lighting, indirect lighting and the camera medium. Use it for individual pixels, small windows and reference comparisons. It scans the geometry on the CPU.

## Start with one ray

This example uses a diffuse receiver, a point light two metres above it and a black sky. The intensity is 4π, so the incident irradiance is π and the reflected radiance equals the albedo. Run these statements in a Blood function that can fail with `floki_core.FlokiError` or in a test.

```blood
let black = floki_math.vec3(0.0, 0.0, 0.0)
let white = floki_math.vec3(1.0, 1.0, 1.0)
let floor = floki_render.transport.Primitive {
    surface: floki_render.transport.Surface { id: 8, material: 0 },
    shape: .Triangle {
        a: floki_math.vec3(-2.0, -2.0, 0.0),
        b: floki_math.vec3(2.0, -2.0, 0.0),
        c: floki_math.vec3(0.0, 2.0, 0.0),
    },
}
let point = floki_render.transport.Lamp {
    id: 1, center: floki_math.vec3(0.0, 0.0, 2.0),
    emission: white.scale(4.0 * std.f64.PI),
}
let world = floki_render.transport.World.new([floor], [point], black)?
let albedo = floki_math.vec3(0.35, 0.48, 0.16)
let materials = [floki_render.transport.Material {
    paint: floki_render.PbrMaterial { base_color: albedo, specular_weight: 0.0 },
}]
let query = floki_render.transport.Request {
    ray: floki_math.Ray {
        origin: floki_math.vec3(0.0, 0.0, 1.0),
        direction: floki_math.vec3(0.0, 0.0, -1.0),
    },
    pixel: 42, sample: 0,
}
let options = floki_render.transport.Shading {
    frame: floki_render.transport.Frame { index: 225, view: 3, cut: 1 },
    seed: 103, bounces: 3, candidates: 4, history_limit: 16,
}
let air = floki_render.transport.Medium.clear()
let sample = floki_render.transport.shade_camera(world, materials, air, query, options, [])?
let rgb = sample.radiance()
assert rgb.sub(albedo).length() < 1e-10
```

All names below belong to `floki_render.transport` unless qualified. Both camera calls fail with `floki_core.FlokiError`.

```text
shade_camera(world: World, materials: [Material], medium: Medium,
    query: Request, options: Shading, donors: [Indirect]) -> CameraLight

shade_scene(scene: floki_render.PbrScene, materials: [Material], medium: Medium,
    query: Request, options: Shading, donors: [Indirect]) -> CameraLight
```

- **Standalone geometry.** Give every [primitive](../pkg/render/transport/wavefront/pipeline.blood) a unique stable `Surface.id` and a zero-based `Surface.material`. Use metres and a finite, nondegenerate direction. The camera normalizes it. Only the primary segment is clipped. For a `SceneRayV2`, use `ray.ray()` and copy both distances from `ray.interval()` into `near_m` and `far_m`. Standalone intersections use an open interval. The ray epsilon suppresses self-intersections. After a bounce inside a closed triangle shell, an outward crossing of the innermost medium and material may lie closer than this epsilon. The integrator keeps the positive travel distance for absorption and scattering.
- **Bound scene.** Use [`shade_scene`](../pkg/render/indirect/scene.blood) with `scene.request(x, y, sample)?` or `scene.request_at` to retain the lens, mask, half-open triangle edges and inclusive camera clip rules. Start with `scene.config().frame` and `scene.config().seed`. Supply the paints in ascending binding ID order, including masked slots. Visible slots must match the exposure's emission. The query must match the lens exactly.
- **Replay.** Set `query.pixel` to the absolute pixel number and increment `query.sample` for independent estimates. Keep the seed, view, cut, frame and sample addresses fixed when comparing a control. Increase `Frame.cut` on a shot change and `Frame.epoch` on a discontinuity such as a material relink. Use a different `Frame.view` for every camera.

## Read the result

`CameraLight.radiance()` adds these terms once. Do not add a separate queue or direct-light result.

| Field | Contribution |
| --- | --- |
| `emitted` | Unscattered background, visible disk or surface emission through the primary beam |
| `direct` | Paths starting at the first surface with one external interaction, including a sampled emitter hit |
| `indirect` | Paths starting at the first surface with two or more external interactions |
| `volume` | Emission along the camera segment and paths whose first scattering event occurs in that medium |

A tissue walk counts as one external interaction. A point light supplies intensity. A one-sided disk supplies radiance. Local scattering and disk sampling use the power heuristic. Emissive geometry and the constant sky contribute on path hits. Straight shadow rays stop at intervening surfaces, including transparent ones. Refraction and thin transmission require a sampled continuation.

Set `Shading.emission = false` to disable paint emission on every bounce. A primitive mirroring the same paint emission contributes once and follows this switch. A distinct primitive source, explicit lights, gas emission and the sky stay active. For a paired comparison, pass empty histories to both calls and compare linear results before exposure or display conversion.

| Setting | Default | Bounds or meaning |
| --- | --- | --- |
| `frame`, `seed`, `emission` | `Frame {}`, `0`, `true` | Identity, sequence seed and paint emission |
| `bounces` | 6 | 0 to 128. Zero keeps only primary sources and beam emission |
| `roulette_start` | 3 | First compensated roulette depth. Zero disables path roulette |
| `candidates` | 4 | 1 to 64 fresh continuations and, when needed, primary scattering trials |
| `history_limit` | 16 | 0 to 256 represented samples per donor. Zero disables history |
| `max_distance_m` | 0.1 | Finite nonnegative receiver separation |
| `max_relative_depth` | 0.02 | 0 to 1, relative to current ray depth |
| `min_normal_cosine` | 0.95 | 0 to 1, minimum normal dot product |
| `inside` | `[]` | Up to eight containing medium IDs, outermost first |

## Reuse indirect paths

Keep the previous output separate from the current input. Select a neighbouring pixel in this frame or reproject a pixel from the immediately preceding frame. Address at most eight contiguous records with `query.donor_start` and `query.donor_count`. This continuation of the example uses the same ray one frame later.

```blood
let donors = Vec.new<floki_render.transport.Indirect>()
if sample.history is .Some(record) { donors.push(record) }
options.frame.index += 1
query.donor_count = donors.len()
let next = floki_render.transport.shade_camera(world, materials, air, query, options, donors)?
assert next.reused == 1
```

[Resampling](../pkg/render/indirect/reuse.blood) stores a selected seed, effective count, weight sum, proposal and target. Inspect them with `record.weights()`. The proposal has density one in the primary random-number domain. Replaying a seed traces the path again through current BSDFs, media and shadows. This shift has unit Jacobian. It does not reconnect a cached world-space point. The target is one plus the indirect RGB luminance, keeping support for previously dark paths. A record representing `M` trials contributes its old weight sum divided by `M` and the selected target, scaled by the admitted count. Selection uses the new target. The returned estimate averages the contributions already evaluated, reserving one representative for future reuse.

`reused` counts admitted records. `reset` gives the first rejection in input order. Checks include duplicate records, same-pixel self-reuse, time, cut, view, context, epoch, seed, integration settings, light catalog, full surface identity, media, normal, depth and position. Changing any blocker or disk geometry also invalidates history. This conservative rule can discard useful history in animated scenes. Point-light motion and changes in intensity are retraced. Eligibility is independent of the selected secondary path. No previous color is blended into a newly visible surface.

For a fresh estimate set `history_limit: 0` and pass `[]`. Accumulate independent calls with [`Moments.record`](../pkg/render/transport/wavefront/image.blood), including black results. Reused estimates can be correlated. Their effective count is not an independent sample count. A single donor can cost a complete additional path trace.

## Reproject a moving camera

For centre samples in a bound scene, [`shade_motion`](../pkg/render/indirect/motion.blood) can select a donor directly from the [raster history](../pkg/render/scene_v2/history.blood).

```text
shade_motion(scene: floki_render.PbrScene, materials: [Material], medium: Medium,
    query: Request, options: Shading, mapping: floki_render.SceneHistoryV2,
    old_window: floki_render.SceneWindowV2, previous: [CameraLight])
    -> MotionLight fails { floki_core.FlokiError }
```

1. Keep one raster history per view. Start it with `SceneHistoryV2.start` on a rasterized window. Save that window's camera results in row-major order, including misses.
2. Advance the raster history with the current tile. Pass this new mapping with the old window and previous camera results. Use `scene.request` at the pixel centre and leave both donor fields at zero. A reused raster mapping requires a valid old window of at most 65,536 pixels.
3. Read `result.light.radiance()`. The motion vector points from the previous position to the current pixel centre, in pixels. `result.reason` reports the raster decision and `result.source` identifies the proposed previous pixel. Check `result.light.reused` and `result.light.reset` for the final transport decision. A cropped-out donor, exposed background or shot boundary uses fresh lighting.

This temporal estimate reduces noise by replaying the previous path under current conditions. It never uses the raster's accumulated color. Every `CameraLight` also provides `fresh()` for the current estimate without reuse, `base_color` for the first paint, and `fresh_indirect` for the raw indirect trials after camera attenuation. Inspect `fresh_indirect.count`, `.mean` and `.variance()`. Variance needs two or more trials.

## Smoke, fire and liquid

Create a [gas snapshot](volumes.md#preserve-the-color-of-a-flame) after each step. For luminous soot, build `let volume = pyro.incandescent_volume(optics)?` and supply every other color in linear [ACEScg](https://docs.acescentral.com/encodings/acescg/). The [medium integrator](../pkg/render/indirect/medium.blood) converts attenuated XYZ directly to AP1 without white balancing the emitter. For neutral calibration, `pyro.volume(optics)?` applies scalar radiance equally to RGB. The scattering albedo is a linear RGB fraction in [0, 1]. Asymmetry `g` must lie strictly between -1 and 1. Positive values favour forward scattering. For a [liquid window](fluid.md), pass an existing `floki_physics.FlipWindow`. Use distinct nonzero IDs for the two media and keep them stable across frames.

```blood
let smoke = floki_render.transport.Medium.smoke(
    7, move volume, floki_math.vec3(0.7, 0.65, 0.6), 0.35,
)?
let air_mix = floki_render.transport.Medium.with_rayleigh(move smoke, 0.15)?
let liquid = floki_render.transport.VolumeOptics {
    absorption_m: floki_math.vec3(0.6, 0.12, 0.05), scattering_m: 0.15, g: 0.6,
}
let medium = floki_render.transport.Medium.with_water(move air_mix, 8, window, liquid)?
let beam = medium.beam(query.ray, 2.0)?
let transmitted = beam.transmittance
```

Use `Medium.water(id, window, liquid)?` for water alone. `VolumeOptics` has nonnegative RGB absorption and scalar scattering in inverse metres, both zero by default, and `g` defaults to zero. The [liquid traversal](../pkg/render/indirect/water.blood) reconstructs the upper plane of each wet cell from its volume and limited neighbour differences. It counts liquid once, excluding markers, film and drops. Wet spans displace gas. Read [the matching top patch](../pkg/render/indirect/surface.blood) with `medium.water_patch(x, y, z)?`. Get a world point with `patch.point(u, v)?` for coordinates in the unit square along X and Z. Its normal points into air. The average corner height equals the mean fill depth. The method is local to each cell. It may have discontinuities between cells and does not create closed refracting geometry or shade foam.

[`Medium.beam(ray, metres)?`](../pkg/render/indirect/medium.blood) returns `Beam { transmittance, emission, water_m }`. Multiply a background componentwise by transmittance and add emission. This diagnostic excludes in-scattering. The camera integrates that same uncollided solution and separately samples first collisions, further scattering and lamp connections. Sparse gas uses the snapshot's optical integrator, delta collision tracking and ratio-tracked shadows. Its interpolated source integral uses the gas integrator's subinterval approximation. Tracking errors propagate. Water uses exponential free paths and analytic RGB absorption. A Rayleigh share in [0, 1] mixes with the Henyey-Greenstein phase without changing extinction.

## Choose a surface model

Start with `Material { paint }` using a [`floki_render.PbrMaterial`](../pkg/render/pbr/surface.blood). Choose at most one of `fiber`, `slab` or `interior`. Paint emission remains available in each case.

- **Paint.** The local response uses the existing PBR evaluator and matched mixture sampler. Optional `micro: .Some(MicroNormal { normal, tangent })` supplies a world-space shading basis for paint. The geometric normal still classifies sides. A tangent parallel to the normal is invalid.
- **Hair.** Use `fiber: .Some(Fiber { tangent, roughness, absorption, wetness })`. Supply a nonzero world tangent, roughness in [0.02, 1], nonnegative RGB absorption per diameter and wetness in [0, 1]. [`Fiber.lobes(wo, wi)?`](../pkg/render/indirect/fiber.blood) returns projected R, TT and TRT terms plus their mixture PDF. `Fiber.scatter(wo, random)?` accepts three independent variates in [0, 1). Directions point away from the hit. The response already includes projection. This circular-fibre approximation integrates twelve projected chords with index 1.55, Fresnel splitting and Beer absorption. Wetness narrows the lobes and increases the effective pigment path. Higher internal orders are omitted. Angular widths and cuticle shifts are approximate.
- **Skin or a thin scattering sheet.** Use `slab: .Some(Slab { thickness_mm, extinction_mm, albedo, g })`. Supply positive thickness in millimetres, positive extinction in inverse millimetres, RGB single-scattering albedo in [0, 1] and asymmetry in (-1, 1). The [random walk](../pkg/render/indirect/slab.blood) follows physical distances to either boundary, including lateral displacement and lamp attenuation inside the tissue. It assumes an index-matched, locally infinite planar layer. Use a single sheet with features large relative to the walk. It does not follow mesh seams or curved boundaries. Set `surface_fraction` in [0, 1] to replace a fraction of the area with the local paint, for instance an oily highlight. The default is zero. `step_limit` defaults to 4,096 and accepts 1 to 65,536. An exhausted walk fails.
- **Solid glass, cornea or enclosed water.** Use `interior: .Some(VolumeOptics { ... })` and `paint.ior` on an outward-oriented closed boundary. Assign one nonzero `Surface.medium` and one material slot per shell in a standalone world. The [interface stack](../pkg/render/indirect/material.blood) tracks up to eight nested media, uses the innermost absorber and scatterer, and samples smooth dielectric reflection and Snell refraction. Transmission scales radiance by the squared incident-to-transmitted index ratio. Total internal reflection preserves the stack. Supply `inside` for a ray starting below an interface at the near clip. Open boundaries or out-of-order exits can fail. The interior replaces external gas and liquid. Avoid counting a fluid again as a second overlapping shell.

Only plain paint and fibre have a local `Bsdf` suitable for `Queue.trace`. Use the camera calls for displaced walks, refractive boundaries, medium transport and the paint-emission switch. Throughput follows the sampled probability, including compensated roulette. A finite bounce budget omits longer paths, and an individual noisy sample may exceed one. The camera checks visibility and shadow attenuation before multiplying bright local highlights. Nonfinite radiance or overflowing statistical moments return an error.

## Focused CPU checks

```text
blood --frozen test pkg/render/indirect/pipeline_tests.blood pkg/render/indirect/scene_tests.blood pkg/render/indirect/motion_tests.blood pkg/render/indirect/reuse_tests.blood pkg/render/indirect/roi_tests.blood --engine native
blood --frozen test pkg/render/indirect/medium_tests.blood pkg/render/indirect/surface_tests.blood pkg/render/indirect/volume_tests.blood pkg/render/indirect/interface_tests.blood --engine native
blood --frozen test pkg/render/indirect/fiber_tests.blood pkg/render/indirect/slab_tests.blood --engine native
```

The [two-bounce checks](../pkg/render/indirect/roi_tests.blood) compare an analytic mean and variance with fresh and reused paths, then compare a small window against the separate Lambert queue. Other checks cover disk energy, stale visibility, medium changes, homogeneous fire, white-furnace limits, nested boundary crossings, rotating illumination and invalid inputs.
