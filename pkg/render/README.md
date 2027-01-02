# Scene rendering

The [manifest](package.blood) forwards `allow_ffi` to the GPU package that defines the render records. The renderer prepares the scene and checks its target without opening a native device. See [the dependency contract](../../docs/source-boundary.md) for Git consumers.

The film studies build [`floki_film.FilmScene`](../film/scene.blood) values directly. Use [the film material types](../film/material.blood) for finishes and relief. The [GPU camera](../gpu/film/host/camera.blood) consumes those same values when planning a transfer or exposing a strip.

The [scene builder](scene_builder.blood) accepts [`floki_graph.world.RoomGeometry`](../graph/README.md#build-a-room) and checks its surfaces and clutter against the set recipe before dressing the scene.

Choose the rendering path by the question you need to answer.

- Use the [scene v2 reference](#scene-v2-reference) for visibility, IDs and picking.
- Use [CPU light transport](#cpu-materials-and-light-transport) for a material or exposure study. The [HDR integration test](../cli/light_plate_tests.blood) follows one emitter from procedural geometry through EXR and the compositor.
- Use the [NPR pipeline](npr_pipeline.blood) for the stylized device renderer. It assembles the view, camera effects, light records and geometry for that backend. Performance and image quality must be measured for the chosen path.

The [scene builder](scene_builder.blood) evaluates sine and cosine once per branch angle and reuses the pair for the branch base, reach and side direction. The [reference rasterizer](raster_ref.blood) uses the same standard operation for contact and shadow samples.

## Measure a scene

Use [shot_plan(world, part, t)](plan/world.blood) for a serialized room. Choose a zero-based part and an absolute time in that part. The plan uses the [same dressing pass](scene_builder.blood) as the renderer. It captures slab, trim, plank and prop instances before projection, including the individual pieces of each chair. Camera matrices come from the [shot camera pair](../cinema/camera_pair.blood). The path samples 17 instants through the last nanosecond of the shot, omitting repeated positions.

The [calibration test](plan/world_tests.blood) and [renderer suite](pipeline_tests.blood) load the Pure Blood `floki_graph.calibration_studio()` preset directly in memory, check the first prop against its known coordinates, and replace it with a chair. The same logical ID now owns several solids. A second object with an identical name in the set fails admission. The inventory includes surface markings with a separate decal identity and excludes them from solid proximity checks. See [the plan guide](../../docs/scene-plan.md) for units, drawing controls and the scope of envelope checks.

Call [RenderScene.plan()](plan/survey.blood) on an admitted exposure. Read `plan.sheet().items` for the actual world triangles, stable IDs, provider paths and world-axis bounds in metres. The motion line joins previous and current bounds centres only when every corner has history. Masked geometry stays in the inventory.

For contact geometry, call `ScenePlan.new(title)?` and `plan.add_box(label, solid)?` with the same oriented solids used by the physics queries. Keep each returned slot for [plan.swing](plan/checks.blood). Call `plan.bearing(receiver, underside, tolerance_m)?` with the two original surface IDs. Inspect the signed gaps and edge margin even when a bearing fails. The continuous sweep reports a lower bound and a sampled witness in metres. The 49-point line is a drawing aid. See the [independent measurement tests](plan/survey_tests.blood).

## Build a scene for hardware exposure

Showcase and film study scenes are separated under `studies/` (`studies/spindrift/`, `studies/after_rain/`, `studies/cinder/`, `studies/patina/`, `studies/rainlight/`), keeping all public `floki_render` symbols intact.

Use the scene from a Spindrift exposure directly. It includes the resolved foam weights and the horizontal drift used by the optical layer. The separate arrays let a host inspect the transport without reading a device buffer. The interval beginning at `foam_start` covers the pool, [breaking sheet](studies/spindrift/lip.blood) and [spray](studies/spindrift/spray.blood). It ends at `rock_start`. These liquid triangles set `texture_scale` to 240 per metre to resolve the direct highlights and the air films. The submerged pockets keep a smooth interface. The [sediment pass](studies/spindrift/silt.blood) adjusts the bed material at gravel contacts before the shutter opens. It leaves the sunlight gain independent.

For a shoreline check, inspect the [swash](studies/spindrift/shore.blood) at the moving waterline and the [fragments](studies/spindrift/spall.blood) on the rock. Use `rock_start` and `rock_count` from the current exposure. The preceding lip grows during the break, so the first rock index can change across the shutter.

The [return currents](studies/spindrift/boil.blood) move emerging foam away from the rising water. Watch the openings develop after the crest and follow [the ripples](studies/spindrift/ripples.blood) through refraction and focused sunlight on the sand.

The [wetting model](studies/spindrift/mineral.blood) combines the height of the moving interface, recent run-up and capillary rise. At exposed stone vertices, `contact.liquid` gives the remaining film fraction. Submerged rock keeps its dark pigment while the free surface handles refraction. Shells and sand use separate materials.

Supply the apparent solar radius and path extinction with the scene. The [camera](../gpu/README.md#atmospheric-and-liquid-transport) uses these for the same light along reflected and transmitted paths. The lamp retains its original mist density of 0.31 per metre.

Use the [film studies](../../docs/film-studies.md) for a repeatable camera and audio edit. A Spindrift exposure carries incident flux on the sand and transmits direct sunlight through the water. Cinder advances the combustion volume on the same clock as its geometry. Patina accepts a complete finish catalog per shutter.

Call [`cinder_scene(seconds)`](studies/cinder/scene.blood) for one [Cinder](../../docs/cinder.md) shutter sample from 0 through 5 seconds. The [vent locations](studies/cinder/fuel.blood) follow the same growth lines as the fissures. The [volume builder](studies/cinder/volume.blood) converts mass, temperature and power into cell-centred film coefficients.

The [fire volume](studies/cinder/volume.blood) divides a reacting jet between two curved sheets. Each smouldering source feeds a main plume and a narrower filament. Check for a dimmer centre between the hot sheets.

The [ash flakes](studies/cinder/peel.blood) curl away from the crown along the grain. Their ridges and undersides are geometry. Check them against the glowing gaps at the crack and again after the smoke clears. The [wood checks](studies/cinder/wood_tests.blood) also verify at frame 66's first shutter exposure (`2.2125` s) that the camera sees exposed hot pockets between the split banks while the charred shoulders screen recessed embers.

Run `blood --frozen --read-only-store bench pkg/cli/film/scene_bench.blood -k bench_cinder_scene --samples 5` on a checked snapshot to [measure Cinder scene construction](../cli/film/scene_bench.blood). Each iteration builds the entire host scene at frame 66. Device upload, ray queries and image processing require separate measurements.

[Rainlight](studies/rainlight/scene.blood) assembles the lamp, a continuous water mesh, submerged stones, refractive droplets, foliage and a participating medium in world metres. Pass the scene to the [film interface](../gpu/film/host/camera.blood). Average the shutter samples and their raw moments with the same weights. Run [resolve_film](film_resolve.blood) in linear light before calling [rainlight_print](studies/rainlight/print.blood). The print pass expects even dimensions and produces display RGBA8.

[Measure foliage generation](../cli/film/scene_bench.blood) with `blood --frozen --read-only-store bench pkg/cli/film/scene_bench.blood -k bench_rainlight_foliage --samples 5`. The scene and benchmark both call [`append_rainlight_foliage`](studies/rainlight/bank.blood) with a preallocated triangle stream and physical time in seconds. Each iteration builds 82 trees and twelve emitters using a temporary arena. The [heap budget test](studies/rainlight/scene_tests.blood) checks that the reserved path performs no heap allocations or buffer copies. The complete scene and device upload require additional storage.

[Spindrift](../../docs/spindrift.md) samples a breaking wave and finite-depth capillary waves on one continuous grid. Build [the pool](studies/spindrift/study.blood) once, then use `pool.exposure(seconds)?` for each shutter time. Its [irradiance calculation](studies/spindrift/sun.blood) supplies direct sunlight gains for the pool floor. [Run the controls](../../docs/spindrift.md#reproduce-the-controls) to check refraction, sight lines and the air-to-foam transition or measure host preparation.

[Patina](../../docs/patina.md) uses the same [mesh builder](film_mesh.blood) to place a brass instrument on an oak bench. Pass a catalog and a shutter time to [patina_scene](studies/patina/scene.blood). Frame 75 captures a drop landing on the crystal. Its [contact surface](studies/patina/impact.blood) redistributes water into a spreading sheet and raised fingers. [The mesh](studies/patina/sheet.blood) preserves the volume of the main drop after subtracting the detached beads. The [bevelled pointer](studies/patina/pointer.blood) rotates under the crystal.

Use `patina_clock(seconds)` to sample another moving object in the same retimed shot. The contact is at 2.5 seconds on both clocks. [Patina's motion guide](studies/patina/motion.blood) projects the falling crown and spreading rim through the lens. Multiply `patina_travel(open_s, close_s)` by the image height to estimate travel in pixels.

## Reuse a physical finish

The [standard catalog](finish_catalog.blood) provides brass, enamel, oak, basalt and iron. Choose a surface response independently of the object receiving it. Grain, bevel and soil distances use metres. Each [layered face](../gpu/README.md#layered-finishes-on-the-film-camera) looks up one catalog entry. Its linear vertex colour tints the material. Use white to keep the catalog colour.

```blood
let library = floki_render.FinishCatalog.standard()
let saved = std.json.encode(library)
let revised = std.json.decode<floki_render.FinishCatalog>(saved)?
revised.brass.grain_m = 0.0007
revised.brass.retention = 0.35
```

[Round-trip tests](finish_catalog_tests.blood) check that an edit to brass leaves the other materials intact. The GPU host validates the physical ranges and mesh references before allocating device buffers. The supplied responses are adjustable starting points. Measure the actual surface for a calibrated match.

## Material calibration

Smoke and hard surfaces use the [neutral calibration ramp](../core/calibration.blood). Named chromatic samples retain explicit tests for blue glass, red lacquer, fire and warm light. The [NPR pipeline](npr_pipeline.blood) reads show-neutral `floki_rig` primitive kinds (`"drape"`, `"cloth"`, `"collar"`, `"tank"`) and generic headwear materials (`"cap"`, `"veil"`) rather than natural-language costume keywords, and uses `color.Rgb.from_srgb_u8` to convert packed sRGB samples to linear RGB. Floating-point rig tints keep the shader's 0.04045 breakpoint. Invalid samples propagate to scene validation.

Run `blood test pkg/render` for scene assembly and reference checks. The [NPR pipeline](npr_pipeline.blood) validates the frame layout and target before lending the scene to the host. If an edit needs repair, `submission_scene` writes a corrected copy into the supplied storage. The original remains available for reference evaluation.

The [CLI](../cli/production.blood) owns device sessions, submission, completion and RGBA8 readback. See [device checks](../cli/README.md#render-on-a-supported-device) for the opt-in Windows parity test and [Vulkan setup](../gpu/vulkan/README.md) for offline SPIR-V preparation.

## CPU compositing

Start with the [two-pixel example](../../docs/compositing.md#start-with-two-pixels). Supply scene-linear AP1 plates with an explicit alpha convention and keep UINT masks separate. Compile the [graph](comp/graph.blood) once with `CompProgram.compile(move graph)?`. A `Grade` applies gain, a color matrix and coverage-weighted lift. Use a scene LUT for a `Look` and reserve a display LUT for [`frame.display`](comp/lut.blood) on a separate preview.

Call [`inspect`](comp/plan.blood) at the requested time to see source windows and peak live RGBA samples. [Render](comp/render.blood) with `.Tile(window)` for a signed crop or `.Full` for the whole canvas. The planner requests neighboring samples for filters and transforms. The returned linear frame contains only the requested pixels.

Run `blood --frozen test pkg/render/comp/pixels_tests.blood pkg/render/comp/lut_tests.blood pkg/render/comp/tiles_tests.blood` for grade, LUT and tile controls. The [full list of focused checks](../../docs/compositing.md#run-the-focused-checks) also covers scheduling, masks and effects.

## Scene v2 reference

Build one [RenderScene](scene/types.blood) for a rational frame, stage revision and seed. Supply triangle corners in world metres with face-varying UVs and optional previous positions. [SceneInstance.from_sop](scene/sop.blood) also accepts a verified cooked mesh, placement and material name table. Keep the provider ID and prim path. Stable IDs are 128-bit values. Numeric slots belong to one exposure. The renderer and [GLB exporter](../interop/README.md#export-an-edited-polygon-mesh-to-glb) derive the same ordered triangle IDs from the [polygon mesh](../graph/mesh.blood). Preserve the export map to trace a pick back to source corners.

Use [SceneView.new](scene/camera.blood) with a nonzero view ID, extent, row-major perspective matrix and visibility mask. Pass the two independently framed lenses to [raster_pair](scene/raster.blood). For larger frames, iterate each view's `strips()` in order. Rasterize `strip.output` for raw samples or `strip.input` for ink, then crop with `tile.ink(style, strip.output)`. Each window permits 65,536 pixels and 1,048,576 fragments. Subdivide on overflow.

[Pick](scene/visibility.blood) uses absolute top-left pixel coordinates. It reports the first covered surface, source path, world position, UV, geometric normal, original barycentrics, axial depth and ray distance. Cutouts reject zero alpha or alpha below the threshold. A thin sheet contributes `alpha * (1 - transmission)` and passes the rest straight through. Fully transmitting glass remains pickable. The opaque slot identifies the first blocker. Zero means no blocker. Output RGBA is associated and scene-linear.

Keep one [history](scene/history.blood) per view and region. Supply the previous placement for motion, increment the cut or lighting epoch when appropriate, and inspect the per-pixel reset reason. [Ink and shader passes](scene/style.blood) only return colors. [SceneDuotone](scene/duotone.blood) runs the same graph through the CPU interpreter and Slang emitter.

[Pack a scene or view](scene/pack.blood) to inspect its binary layout offline. The CPU evaluator is independent of the native ABI 1 renderer. It does not submit hardware queries.

Run `blood --frozen test pkg/render/scene/raster_tests.blood pkg/render/scene/visibility_tests.blood pkg/render/scene/native_tests.blood` to check triangle coverage, nearest hits and all pixels at the two production extents on the CPU.

## CPU materials and light transport

Use the [After Rain lighting comparison](../../docs/after-rain.md#inspect-lighting-without-a-display-transform) to separate direct and indirect AP1 contributions on the same receiver. The two cameras share the solved motion and optical volumes.

For [camera transport](../../docs/indirect.md), call `floki_render.transport.shade_camera` on a standalone world or `shade_scene` on a bound lens. Inspect direct, indirect, emitted and volume light separately. The camera supports replayed indirect paths, colored fire and smoke, sloping liquid surfaces, hair, thin scattering layers and nested dielectric boundaries. Use [motion reprojection](indirect/motion.blood) with scene history. [Water tests](indirect/surface_tests.blood) check volume and optical thickness against the reconstructed surface.

[Bind a scene](transport/wavefront/pbr_scene.blood) once per exposure and view. Supply one `PbrBinding` for every [scene material](scene/types.blood), including hidden ones. The full 128-bit ID selects the physical material. The scene's RGB is radiance and can exceed one. The binding supplies reflectance, emission and thin-sheet transmission. Scene alpha and cutoff determine binary coverage. This path does not blend fractional coverage.

In a Blood function that can fail with `floki_core.FlokiError`, use an admitted `scene`, a `lens`, a vector of `bindings` and world-space `lamps`. For the first pixel and sample, use the following calls.

```blood
let sky = floki_math.vec3(0.0, 0.0, 0.0)
let grid = floki_render.PbrGrid { columns: 8, rows: 8, slices: 8, capacity: 16 }
let bound = floki_render.PbrScene.build(scene, lens, move bindings, move lamps, sky, grid)?
let request = bound.request(0, 0, 0)?
let queue = floki_render.transport.Queue.new(1)?
let history: Vec<floki_render.transport.Reservoir> = []
let samples = queue.trace_scene(bound, bound.config(), [request], history)?
let rgb = samples[0].radiance()
```

[Camera queries](transport/wavefront/scene.blood) use scene v2 masks, clip distances and half-open edges. `floki_render.transport.scene_receiver(bound, request)?` returns the scattering vertex, including its original AOV slot and full scene identity. A closer emitting disk can intercept the ray. Rebuild after geometry, lens, material or light changes.

- Use [linear RGB materials](pbr/surface.blood) and distances in metres. The OpenPBR subset includes diffuse reflection, anisotropic single-scatter [GGX](pbr/microfacet.blood), metallic reflection, coat, [three-band film](pbr/film.blood), fuzz and thin sheets. It does not model solid refraction, multiple microfacet scattering or subsurface transport. Both BSDF directions point away from the surface. [Sampling](pbr/sampling.blood) returns the full mixture density and throughput. Count rejected draws as zero. The scene path builds a frame from the geometric normal. For explicit tangents and bump maps, use `PbrFrame.new` and [PbrTexture.resolve](pbr/texture.blood) separately.
- A [point lamp](transport/wavefront/pipeline.blood) supplies intensity and an optional range in metres. Zero range uses unbounded inverse-square attenuation. A one-sided disk supplies radiance and a unit normal. [Direct lighting](pbr/cluster.blood) via `bound.direct(request, uv)?` samples each candidate once with a fresh shadow test. Use two independent draws in [0, 1) for disk samples. Grid overflow and out-of-grid queries scan all lights. This estimate excludes emission. The path result already includes direct light and two-sided surface emission.
- [Queue.trace_scene](transport/wavefront/scene.blood) accepts up to 16,384 requests per batch. Results borrow the queue in request order. Start from `bound.config()` to preserve the view, frame, cut and lighting epoch. The default uses [multiple importance sampling](transport/wavefront/sampling.blood) with the power heuristic. Set `config.direct = .Reservoir(floki_render.transport.Reuse {})` for first-vertex [direct resampling](transport/wavefront/direct_resampling.blood). Clone history before reusing the queue. Assign each request up to eight donors using `donor_start` and `donor_count`. The caller selects neighbours or reprojects the previous frame. Reuse checks the full surface identity, stage revision, seed, rate, extent, mask and frame epochs. It recomputes the target and tests visibility again.
- [Queue.trace](transport/wavefront/queue.blood) also accepts standalone triangle and sphere worlds with a custom BSDF. [Queue.render](transport/wavefront/image.blood) returns per-pixel sums, means and sample variances for a pinhole tile. Both paths use finite bounce limits, straight shadow segments and linear geometry scans. An intervening sheet blocks the direct connection. Transmission is sampled at scattering vertices.
- For [LOD selection](pbr/lod.blood), construct `PbrCamera` from the projection alone. Supply view-space bounds, resident mesh levels and the previous mesh ID per object and view. Reset on cuts. Inspect `within_budget` if the wanted mesh is missing.

Run `blood --frozen test pkg/render/transport/wavefront/pbr_scene_tests.blood pkg/render/pbr/furnace_tests.blood pkg/render/pbr/cluster_tests.blood pkg/render/transport/wavefront/pipeline_tests.blood` for the shared CPU path, white furnace, overflow and transport controls.

### Render a scene tile through the original lens

Use the bound view to keep the optical shift, roll, clipping and per-face identity. This example samples a 16 by 16 region of a larger exposure. Set `jitter: false` for exactly the same primary ray as a pixel pick. With jitter enabled, the sample address includes the absolute pixel and sample numbers. Splitting a window or changing the queue capacity preserves the statistics.

```blood
let patch = floki_render.transport.Tile {
    x: 8, y: 8, extent: floki_core.Extent { width: 16, height: 16 },
    first_sample: 0, samples: 32, jitter: true,
}
let queue = floki_render.transport.Queue.new(256)?
let rows = queue.render_scene(bound, bound.config(), patch)?
let mean = rows[0].mean
let variance = rows[0].variance()
```

[Queue.render_scene](transport/wavefront/image.blood) returns row-major scene-linear moments and uses no external history. A tile holds at most 65,536 pixels and 16,777,216 sample requests in total. For a custom sample pattern, call `bound.request_at(x, y, sample, offset)?` with both components in the half-open interval from 0 to 1, measured from the pixel's top left. The primary ray and clip interval must match that address.

### Cinema Core 2.0 material reference

The [Cinema Core subfolder](cinema_core/) adds CPU reference material and light transport primitives without changing `PbrMaterial`, existing `pbr/` defaults or `indirect/` behavior. It is a pure Blood reference only: no GPU shader, frame graph pass or backend parity is wired yet, and existing art and tests remain unchanged.

- [Multiple-scattering GGX](cinema_core/ggx_multiscatter.blood): `GgxMultiScatter` adds the Kulla-Conty (2017) / Turquin (2019) energy compensation `f_ms = F_avg (1 - E(wo))(1 - E(wi)) / (pi (1 - E_avg))` to isotropic Trowbridge-Reitz GGX with height-correlated Smith masking and vector Schlick Fresnel. `ggx_f0`, `ggx_dielectric_f0` and `ggx_f0_from_pbr` derive dielectric and conductor F0 with the same `((ior - 1) / (ior + 1))^2` and metallic blend conventions used by PBR. The white-furnace directional albedo `E(mu, alpha)` and its hemisphere average are evaluated deterministically by split half-vector Gauss-Legendre quadrature; `F_avg = f0 + (1 - f0) / 21` is the closed-form hemisphere average of Schlick Fresnel. The roughness alpha floor is 0.001, matching `pbr/microfacet.blood`. A 0.2 percent conservative normalization guard keeps finite-quadrature white-furnace energy at or below one. Total directional albedo is bounded by one and white metal returns one.
- [Rough dispersive dielectric](cinema_core/rough_dielectric.blood): `CauchyIor` evaluates `n(lambda) = a + b / lambda^2` (wavelength in nm, `b` in nm^2) at the film bands 610 nm red, 550 nm green and 460 nm blue, matching `pbr/film.blood`. `dielectric_refract` and `dielectric_split` implement Snell refraction, per-channel TIR and Fresnel reflectance for smooth interfaces; `RoughDielectric` evaluates GGX reflection and per-channel refracted transmission lobes (Walter et al. 2007 microfacet refraction) with radiance scaling `(eta_i / eta_t)^2`, exact unpolarized Fresnel and dispersion direction splitting. `directional_energy` reports reflected and flux-normalized transmitted fractions, bounded by one. A matched index is a delta interface and is reported as unit transmission by the energy helper while the spread lobes omit it.
- [Charlie sheen](cinema_core/sheen.blood): `SheenLobe` is an additive OpenPBR-style sheen lobe using the Estevez and Kulla (2017) Charlie distribution `D = (2 + 1 / alpha) sin(theta_h)^(1 / alpha) / (2 pi)` with `alpha = max(0.001, roughness^2)` and the Khronos `KHR_materials_sheen` visibility fit, weighted by `weight` and linear RGB `tint`. Zero weight, zero tint or a blocked hemisphere returns zero exactly. It is not layered into `PbrMaterial`.
- [Subsurface optics](cinema_core/subsurface.blood): `SubsurfaceMedium` stores homogeneous linear RGB absorption `sigma_a`, scattering `sigma_s`, extinction `sigma_t = sigma_a + sigma_s`, single-scattering albedo `sigma_s / sigma_t` and Henyey-Greenstein `g` in (-1, 1). `SubsurfaceInterface` supplies `ior` in [1, 3], roughness alpha `max(0.001, roughness^2)`, `entry_fresnel`, `exit_fresnel` and `critical_cosine`. `sample_ggx_vndf` implements Heitz (2018) visible-normal sampling and `henyey_greenstein_phase` / `sample_hg_direction` provide the phase function including `g = 0` isotropic. `SubsurfaceSphere` and `SubsurfaceSlab` are the closed analytic shapes; analytic references are `beer_lambert`, `sphere_ray_crossing`, `sphere_ballistic_chord`, `sphere_ballistic_transmittance`, `slab_path_length`, `slab_ballistic_transmittance` and first-order `single_scatter_normal_transmission = sigma_s p_HG(g, 1) T exp(-sigma_t T)`.
- [Subsurface transport](cinema_core/subsurface_transport.blood): deterministic seeded CPU walks `trace_sphere_ray`, `trace_sphere`, `trace_slab_ray` and `trace_slab` return `SubsurfaceOutcome` (`reflected`, `transmitted`, `absorbed`, `unresolved`). Entry samples a GGX visible normal and splits Fresnel energy through `pbr_fresnel` and `dielectric_refract`; each RGB channel samples free flight from its own `sigma_t`, multiplies collisions by albedo and redirects through the Henyey-Greenstein phase function; smooth exits apply Fresnel and Snell with total internal reflection. Per sample and channel `reflected + transmitted <= 1` and `reflected + transmitted + absorbed + unresolved = 1`; sphere escapes classify by outgoing direction relative to the incident direction, slab escapes through the top as reflected and bottom as transmitted. Validation reports `FlokiError.Invalid` fields `cinema_core.sss_medium`, `cinema_core.sss_interface`, `cinema_core.sss_sphere`, `cinema_core.sss_slab`, `cinema_core.sss_ray`, `cinema_core.sss_origin`, `cinema_core.sss_samples`, `cinema_core.sss_events`, `cinema_core.sss_phase`, `cinema_core.sss_vndf` and `cinema_core.sss_distance`. Tolerances: analytic identities 1e-12 to 1e-15, energy identity 1e-9, deterministic 1024-sample Beer-Lambert convergence 0.05 absolute, and Henyey-Greenstein mean cosine 0.06 at 2048 samples. Limits: analytic sphere and slab only, homogeneous media, scalar dielectric index, CPU reference only; no GPU shader, Slang, BVH, triangle mesh or layered media yet. The next slice adds dispersive interior media and mesh boundary sampling.
- [Hair curves](cinema_core/hair_curve.blood): `HairSegment` is a validated finite capsule with nonzero endpoints (`HAIR_MIN_SEGMENT_LENGTH` = 1e-12 m floor), positive finite radius, `HairSegment.bounds` returning a `HairBounds` box expanded by the radius, and `HairSegment.hit`; `HairStrand` is a validated polyline of two or more points sharing one radius with `segment_count`, `segment`, `bounds` and `hit`. `HairBounds.ray_hit` is an inclusive half-line slab test (`t >= 0`, zero direction components stay inside the slab without division) used as the strand prefilter. Hits return the nearest `HairHit` (`distance` along the normalized ray, zero-based `segment` index, `position`, outward unit `normal`, and segment parameter `t` in [0, 1]) or `None` on a miss. Intersection is analytic ray versus rounded cylinder: infinite-cylinder quadratic roots with a stable quadratic formula clipped to the finite axial span plus two spherical end caps restricted to their outward hemispheres. Near-parallel rays (squared transverse direction at most 1e-12) are resolved by the caps alone, and the finite span rejects far hits. Rays that start inside return the exit boundary; rays that start on the surface can return distance zero; exact distance ties keep the lower segment index. Inputs are read only. Validation fields are `cinema_core.hair_bounds`, `cinema_core.hair_segment`, `cinema_core.hair_strand` and `cinema_core.hair_ray`.
- [Hair fiber BCSDF](cinema_core/hair_bsdf.blood): `HairBsdf` is a reciprocal fiber-local scattering function with the fiber axis along +Z, `wo` and `wi` pointing away from the fiber, parameters `longitudinal_roughness`, `azimuthal_roughness`, `cuticle_angle`, `ior` in [1, 3] and RGB `absorption` optical depth per fiber diameter. `HairBsdf.lobes` returns the additive `HairLobes` fields `r`, `tt`, `trt` and `tail`; `HairBsdf.evaluate` returns their sum. Longitudinal Gaussian lobes `M_p(h)` use the half-angle `h = (theta_i + theta_o) / 2` with widths `max(0.01, roughness * scale)` (`R` 1.0, `TT` 0.5, `TRT` 1.5) and cuticle scale shifts `-cuticle_angle` for `R`, zero for `TT` and `+cuticle_angle` for `TRT`. Azimuthal lobes are normalized wrapped Cauchy (Poisson) kernels with width `max(0.01, azimuthal_roughness * scale)` (`R` 1.0, `TT` 2.0, `TRT` 1.5), centered on `delta_phi = 0` for `R` and `TRT` and on `pi` for `TT`. `hair_cross_section_fresnel` averages unpolarized dielectric Fresnel over a uniform cylinder impact parameter with 16-point Gauss-Legendre quadrature. Order weights are `R = F`, `TT = (1 - F)^2 exp(-absorption)`, `TRT = (1 - F)^2 F exp(-2 absorption)` and the additive multiple-scattering tail `1 - R - TT - TRT`, so `HairBsdf.weights` sums to one per channel; the residual is nonnegative because `F + (1 - F)^2 (1 + F) <= 1`. The tail uses a broad Gaussian longitudinal lobe with width `max(0.5, 2 * longitudinal_roughness)` and uniform azimuth. The scattering function is `(A_p / 2) M_p N_p` (constant half-angle Jacobian instead of the singular grazing `1 / cos^2(theta_d)` factor), so each order contributes at most its weight, total directional energy over the incident sphere is bounded by one, and white fibers approach their unit weight budget near normal incidence; `HairBsdf.directional_energy` returns a deterministic midpoint quadrature estimate. Validation field is `cinema_core.hair_bsdf`. Limits: factorized lobe approximation in fiber-local coordinates with cross-section averaged Fresnel and absorption per order; no per-azimuth cylinder Fresnel integration, no resolved internal total internal reflection, no elevation-to-normal ribbon mapping, CPU reference only; no GPU shader, Slang, BVH, acceleration structure or groom-to-render bridge yet.

Focused CPU checks: `blood --frozen test pkg/render/cinema_core/ggx_multiscatter_tests.blood pkg/render/cinema_core/rough_dielectric_tests.blood pkg/render/cinema_core/sheen_tests.blood pkg/render/cinema_core/subsurface_tests.blood pkg/render/cinema_core/hair_curve_tests.blood pkg/render/cinema_core/hair_bsdf_tests.blood --engine native --release`. The reference is not a production-speed path, does not cover anisotropic GGX, spectral reconstruction, full BSDF sampling/pdf, groom building or GPU parity, and keeps all existing PBR and transport behavior bit-identical.

## Bake an asset cell

Use one [BakeCell](bake/pipeline.blood) per independently rebuilt part. Supply one low-resolution draw and a high-resolution scene in metres. Assign stable IDs before cooking. For this texture path supply straight, linear sRGB primaries for base color. Convert other color spaces at the boundary. The cell uses at most 262,144 texels per base image and at most 4,096 pixels on either axis.

1. Inspect [UV interiors and density](bake/uv.blood). Authorize an intentional stack by face ID pair. [Atlas layout](bake/atlas.blood) leaves room for per-level padding. Reject forbidden intersections even when no texel center sees them.
2. Use [cell.project()](bake/projection.blood) to diagnose signed front and back cage hits, missed rays, undersampled triangles, ambient occlusion and absent thickness exits. Surface and occluder masks are independent. Set the cage's bias and distances in metres.
3. Build a [BakeLibrary](bake/material.blood) with one finish per required material and the tiles it references. [cell.maps(library)](bake/mips.blood) projects and shades the complete cell. It rejects incomplete coverage of the receiver and padding that would join disconnected charts. A missing thickness exit is recorded separately from a cage miss.
4. Save `maps.pack()?` or consume individual levels. [Texture tests](bake/material_tests.blood) cover straight sRGB RGBA8, linear tangent normals, mirrored charts and periodic tiles. Set `normal_y_down` for the opposite green convention. `maps.levels[0].orm()?` packs occlusion, roughness, metallic and 255 in that order. Resolve a nonzero source slot with `maps.identify(slot)?`.

### Prepare a compute dispatch

Use `let job = cell.dispatch(library)?` with the same inputs as the [CPU cell bake](#bake-an-asset-cell). The host resolves the signed cage hit, material tile and thickness. It skips CPU occlusion. Bind `job.buffer(i)?` for indices zero through three as described in the [kernel layout](../gpu/README.md#bake-normals-and-occlusion-offline). Allocate `job.output_bytes()` for binding four and dispatch `job.groups()` workgroups in X, one in Y and Z.

After the host confirms completion, call `job.finish(readback)?` once. The [decoder](bake/dispatch.blood) checks the source slot, empty space, normal orientation, channel quantization and blocked-ray count. It uses that count for linear occlusion. The host retains the continuous tangent normals for mip filtering before padding. A consistent count can still be geometrically wrong. Compare against `cell.maps(library)?` for device qualification.

The [CPU tests](bake/dispatch_tests.blood) use synthetic readback, including a partial occluder, empty regions and altered rows. The [occlusion tests](bake/projection_tests.blood) place a plane at half the radius. A cosine-weighted ray hits that plane when its squared disk radius is at most 0.75. This checks every supported sample count, including endpoint ties. Compilation and row checks do not prove execution on a graphics device. A caller supplies the device submission and synchronization.

### Stream mesh levels

For a prepared cell, [build bounded meshlets](bake/mesh.blood) and request the baseline plus two reductions. Use `page(level, index)?` to store each page. The following example assumes a fully resident local bake.

```blood
let geometry = cell.geometry(floki_render.BakeMeshPlan { levels: 3 })?
let receipts = geometry.receipts()?
let levels = geometry.lods(receipts.view_of())?
let shape = cell.collider(floki_render.BakeCollisionPlan { kind: .StaticMesh })?
```

For partial residency, pass only [receipts](bake/pages.blood) whose bytes passed `verify`. A level becomes selectable once all its pages are present. Duplicate and stale receipts fail. Feed the result to `PbrCamera.select_lod` using view-space bounds. The [page tests](bake/pages_tests.blood) exercise both travel directions and a missing page. The error budget limits edge collapse. A seam or locked boundary may prevent further simplification.

A [static mesh collider](bake/collider.blood) may be open. The convex mode checks an authored closed, outward-oriented convex surface. It does not construct a hull around arbitrary concave input. Compare [intersection and support queries](bake/collider_tests.blood) with the source. Baking, packing, level selection and collision here run on the CPU. Device baking and runtime residency require separate verification.

## Compare inline ray measurements

Create a [scene query plan](scene/query.blood) with `scene.queries(view, pixels)?` or `scene.query_tile(tile)?`. Preserve the returned frame order and custom instance IDs. The [shared-edge tests](scene/query_tests.blood) compare CPU results to the raster tile. After a hardware batch, [verify every measured row](../../docs/vulkan-query.md#compare-a-scene) against the plan. The query compares nearest covered triangles. Shading and transparency accumulation need separate checks.

## Unified FrameGraph, Visibility Buffer, Radiance Cascades, VSM, and TSR

Phase G2B adds a capability-free (`caps: []`) real-time unified rendering pipeline serving photoreal, retro horror, stylized cel, and offline BVH path-traced look-dev from one shared 32-bit Visibility Buffer:

- **FrameGraph DAG planner and transient VRAM aliaser ([`framegraph/types.blood`](framegraph/types.blood), [`framegraph/schedule.blood`](framegraph/schedule.blood), [`framegraph/aliasing.blood`](framegraph/aliasing.blood), [`framegraph/lookdev_graph.blood`](framegraph/lookdev_graph.blood), [`framegraph/compile_tests.blood`](framegraph/compile_tests.blood)):** Declarative `ResourceDesc` and `PassNode` (`Graphics`, `AsyncCompute`, `Copy`) compilation with checked overflow-safe byte arithmetic, Kahn topological sort with forward-read WAR ordering and cycle rejection, RAW-producer dead-pass culling, undefined transient read/RMW rejection, cross-queue `QueueSync` fence planning, transition/UAV/post-pass `RenderTarget -> Present` barrier synthesis (`ResourceBarrier`), and happens-before interval-liveness transient VRAM heap aliasing emitting explicit `AliasingBarrier` records while reporting transient, persistent imported, and terminal output bytes separately on `build_visbuf_lookdev_framegraph` (including counter clear, counter UAV barriers, and `visbuf_surface_gbuffer`).
- **32-bit Visibility Buffer, Material Binning, Hi-Z, Barycentric Pull, and Look-Dev ([`visbuf/scene.blood`](visbuf/scene.blood), [`visbuf/raster.blood`](visbuf/raster.blood), [`visbuf/hiz_binning.blood`](visbuf/hiz_binning.blood), [`visbuf/barycentric.blood`](visbuf/barycentric.blood), [`visbuf/surface_ao.blood`](visbuf/surface_ao.blood), [`visbuf/path_trace.blood`](visbuf/path_trace.blood), [`visbuf/resolve.blood`](visbuf/resolve.blood), [`visbuf/horror_scene.blood`](visbuf/horror_scene.blood), [`visbuf/resolve_tests.blood`](visbuf/resolve_tests.blood), [`visbuf/barycentric_tests.blood`](visbuf/barycentric_tests.blood)):** Tile-based (`8x8`) infinite Reversed-Z rasterizer writing canonical 25+7 `floki_gpu.VisPixel` words (`25-bit visible_meshlet_id + 1 | 7-bit local_tri_id`, up to `33,554,431` visible meshlets/frame and `<= 128` triangles/meshlet, `0` = sky, matching `VisId` bit-for-bit) with fixed-point top-left shared-edge fill rules, atomic meshlet cluster additions (`add_raw_mesh` / `add_raw_mesh_with_capacity`), cluster-table material resolution (`scene.clusters[meshlet_id].material_slot`), `scene_generation` and full index validation in resolve, `0.0` exact empty depth sentinel in `f64`, conservative shift-and-clamp odd-size `HiZPyramid` occlusion culling, analytic homogeneous clip-space barycentric partial derivatives (`calc_full_bary`, `interpolate_with_grad`, `compute_anisotropic_mip_level`), MikkTSpace tangent-frame reconstruction (`reconstruct_tbn`, `unpack_tangent_normal_rg`), textured normal-mapped CPU surface pulling (`pull_vis_cluster_surface`) and flashlight evaluation (`eval_flashlight_radiance`), WickedEngine-style `LookBin` (`OpenPbr`, `RetroVhs`, `SootCel`, `Hair`, `Water`) tile classification emitting D3D12-safe 2D `floki_gpu.IndirectDispatchArgs` (`<= 65535` per axis) with capacity clamping, overflow counters, and genuine `empty_groups`/`masked_lanes` metrics, zero-copy `BlasRefitPlanner` to `VisBufBlasHandoff` bridge, three raster Look-Dev shaders (`PhotorealOpenPbr`, `RetroVhsHorror`, `SootStorybookCel` with `XeGTAO` horizon contact AO and OKLCH cel quantization), and a dedicated multi-bounce BVH ray-traced `OfflinePathTrace` integrator (`render_visbuf_path_trace`).
- **Unified Reverse-Z Shadow Atlas, CSM, and Rotated Poisson PCF / PCSS ([`shadows/atlas.blood`](shadows/atlas.blood), [`shadows/csm.blood`](shadows/csm.blood), [`shadows/filter.blood`](shadows/filter.blood), [`shadows/shadows_tests.blood`](shadows/shadows_tests.blood)):** Capability-free (`caps: []`) quadtree power-of-two shadow atlas allocator (`4096x4096` desktop or `2048x2048` mobile) planning up to 8 simultaneous shadow casters (directional CSM cascades, perspective spot/flashlight Reverse-Z projections with `fov = 2 * acos(outer_cos)`, and 6-face virtual cube point lights) into `<= 64 B` `ShadowAtlasEntry` descriptors and `floki_math.Mat4` view-projection matrices, Practical Split Scheme CSM (`lambda = 0.75`) with rotation-invariant bounding spheres and world-space texel snapping for zero shadow edge shimmering, Normal Offset Bias (`P + N * (normal_texels * texel_world_size * (1 - saturate(dot(N, L))))`), Jimenez 2014 Interleaved Gradient Noise (`ign`), and 16-tap rotated Vogel/Poisson PCF and PCSS CPU reference evaluators.
- **3D Radiance Cascades GI ([`radiance_cascades.blood`](radiance_cascades.blood), [`radiance_cascades_tests.blood`](radiance_cascades_tests.blood)):** Multi-cascade 3D octahedral interval-probe hierarchy (`base_angular_side` power-of-two `>= 4`, `4^c` angular ray scaling, contiguous non-overlapping `[t_near, t_far]` intervals) with BVH ray-interval tracing, far-to-near cascade merging (`Radiance_near + Radiance_far * Alpha_near`) using solid-angle Jacobian child weights (`rc_octahedral_child_weights`), trilinear spatial and angular bilinear interpolation, exact white-furnace energy conservation across all six cardinal normals, hard near occlusion, and deterministic penumbra softening.
- **Virtual Shadow Maps ([`vsm.blood`](vsm.blood), [`vsm_tests.blood`](vsm_tests.blood)):** `16384x16384` virtual clipmap page tables partitioned into `128x128` pages, normal-biased PCF-footprint demand marking (`mark_visible_receiver`), two-pass LRU physical pool allocation pinning resident hits before evicting unpinned slots and reporting `budget_overflow_pages`, dynamic `invalidate_aabb` dirty-page invalidation that gates dirty pages from sampling until redraw, selective dirty-page rasterization, and 9-tap PCF soft shadow evaluation (`sample_pcf_detailed`) with explicit coarser/missing fallback.
- **TSR Temporal Super Resolution ([`tsr.blood`](tsr.blood), [`tsr_tests.blood`](tsr_tests.blood)):** Halton 2D sub-pixel camera jitter (`floki_math.halton2d`) aligned between projection and reconstruction, jitter-compensated `TsrMotionSample` reprojection carrying `predicted_prev_depth_rev_z` and `prev_clip_w > 0` validity over exact `0.0`-sentinel Reversed-Z depth, unified closest-depth dilation, previous-jittered depth comparison, `3x3` YCoCg neighborhood variance AABB clamping, exact zero-history bypass at `history_weight == 0.0`, and bounded contrast-adaptive sharpening.

Run `blood --frozen test pkg/render/framegraph/compile_tests.blood pkg/render/visbuf/resolve_tests.blood pkg/render/visbuf/barycentric_tests.blood pkg/render/shadows/shadows_tests.blood pkg/render/radiance_cascades_tests.blood pkg/render/vsm_tests.blood pkg/render/tsr_tests.blood --release --engine native` for the full Phase G2B and G5 CPU verification suite.

## Phase G6 Dual Proofs

[`g6_dual_proof_tests.blood`](g6_dual_proof_tests.blood) verifies both end-to-end Phase G6 release proofs in 100% Pure Blood:

- **10M-Instance LWC + 4K Visibility Buffer + 16-Pass FrameGraph Proof:** Exercises `floki_graph` Large World Coordinates at `1,000,000 km` (`1e12` mm) with sub-mm floating-origin camera-relative projection and `WorldPartition` streaming/migration, `HierarchicalInstanceWorld` 10,000,000-instance LOD culling within bounded resident descriptor memory (`<= 128 KiB`), 5-bin `LookBin` Material Binning including 4K `3840x2160` (`129,600` tiles) D3D12-safe `<= 65535` 2D `IndirectDispatchArgs`, conservative `HiZPyramid` occlusion culling, and a 16-pass multi-queue (`Graphics`, `AsyncCompute`, `Copy`) 4K `FrameGraph` proving `>= 40%` transient VRAM heap aliasing savings with `QueueSync` fences and `AliasingBarrier` records (plus compilation of the stock 19-pass 4K VisBuf graph).
- **Psychological Horror Vertical Slice Proof:** Bakes `floki_assets.horror_bedroom_corridor_recipe` into `< 2 KB` `.fpcg` plus Surface Nets meshlets and KTX2 PBR textures inside a deterministic `< 50 MB` `.fpak` archive, renders one shared `VisBufferSurface` across all four Look-Dev styles (`RetroVhsHorror`, `PhotorealOpenPbr`, `SootStorybookCel`, and real BVH `OfflinePathTrace`), confirms distinct pixel digests and zero fake-ambient or shadow leakage in `OfflinePathTrace`, and proves bit-exact BLAKE3 replay determinism.

Run `blood --frozen --read-only-store test --release --engine native pkg/render/g6_dual_proof_tests.blood` after syncing the workspace with `blood --frozen check`.

## Check a static emissive chart on the CPU

[FilmChart.new](transport/chart.blood) validates a FilmPath request and its indexed scene offline. It builds an independent CPU world for an axis-aligned coplanar chart with perpendicular normals, a black environment and no directional lights. Use at most 4096 nonoverlapping triangles. Adjacent triangles may share edges. Under these conditions there is no reflected illumination between faces. For arbitrary surfaces, the GPU's ambient term and unshadowed directional lights differ from CPU path transport. The adapter rejects unsupported inputs before sampling.

Call `chart.mean(pixel, samples)?` with a zero-based raster index and a positive sample count divisible by the shutter stratum count. The static lens and mesh use one continuous sequence across equal strata. The [CPU controls](transport/chart_tests.blood) check thin-lens projection, subpixel coverage, emission and admission errors. This is a calibration path. It establishes no approval or measurement for the four ADR 0006 rendering scenes.

## Compare skin and wax

Use [SkinWax](transport/skin_wax.blood) to trace a pair of tapered solids under the same white lights. Inspect the thin edges for transmission and the bases for warm scattering. The [walkthrough](../../docs/skin-wax.md) covers individual CPU samples, material controls and a full comparison.

## Inspect macro hair on the CPU

[MacroHair](transport/macro_hair.blood) frames nine crossing fibers at 24 mm focus. Their projected widths range from 66 to 82 micrometres. Each centerline becomes 20 paired ribbon spans with smooth tangents. The backlight illuminates forward transmission (TT). Two front lights resolve surface reflection (R) and a warmer internal reflection (TRT). Neighboring ribbons can block each light.

```blood
let hair = floki_render.transport.MacroHair.new(.Dxr)?
let inputs = hair.inputs().digest()
let pixel: u64 = 540 * 1920 + 960
let prefix = hair.mean(pixel, 64)?
let reference = hair.mean(pixel, 4096)?
```

The constructor plans the DXR candidate offline. Inspect `hair.request()`, `hair.scene()`, `hair.plan()` and `hair.inputs()` before approving the pin. The camera replays FilmPath's four random dimensions at absolute pixel and sample indices. The reference widens the packed geometry and coefficients, intersects the same triangles in binary64, and accumulates linear AP1 before rounding once to RGB binary32. The 64-sample prefix measures CPU convergence only.

The [fiber model](transport/fiber.blood) evaluates dielectric Fresnel at the signed impact parameter. Eumelanin and pheomelanin give three optical depths per radius. The path length follows refraction through the circular cross section. A trimmed logistic describes azimuth, and a folded Gaussian in the sine of elevation includes the solid angle measure. The residual lobe sums surviving internal reflections. The model uses direct lighting with opaque visibility between fibers. It omits secondary scattering between distinct fibers.

Run the [CPU controls](transport/macro_hair_tests.blood) with `blood --frozen test pkg/render/transport/macro_hair_tests.blood --engine native`. Use the [film host](../film_host/README.md#publish-a-macro-hair-cpu-reference) for a complete reference.

## Trace coated glass and dispersion on the CPU

[CoatedGlass](transport/glass.blood) builds the [ADR 0006](../../docs/adr/0006-cinema-core-pure-blood.md) prism from the [benchmark schedule](../film/benchmark.blood). The camera looks along negative Z at eight outward-wound triangles. A white disk behind the prism lights its transmission edge. A second disk behind the camera appears in reflection. Every facet is nonemissive. The chart adapter rejects optical scenes, including those with a black environment.

```blood
let glass = floki_render.transport.CoatedGlass.new(.Dxr)?
let inputs = glass.inputs()
let pin = inputs.digest()
let edge = glass.mean(540 * 1920 + 960, 16)?
```

The backend selects an offline [FilmPath plan](../gpu/film_path/plan.blood). DXR admits the solid in schema 2. Metal and Vulkan return `FilmPathError.UnsupportedBackend`. Construction leaves hardware disabled. Use `glass.request()`, `glass.scene()` and `glass.plan()` to inspect the exact candidate inputs. The CPU walks use the same positions, indices, band IORs, film parameters, absorption, disk sources and sky widened from f32 to f64. The adapter normalizes the admitted disk directions after widening to satisfy the CPU world's stricter unit-length tolerance. See [glass input bounds](../gpu/README.md#plan-coated-glass-on-dxr).

Inspect `std.json.encode(inputs)` before using the SHA-256 pin. It binds the benchmark schedule, scene and path plan digests, Cauchy coefficients and CPU conventions. The static half-frame shutter uses four equal strata. Pixel indices start at the top left and advance by row. Request a positive multiple of four up to `inputs.slot.reference_samples`. A short prefix such as 16 samples is a diagnostic only.

Each sample shares [lens jitter](transport/camera.blood) and primary visibility across three camera walks. At 610, 550 and 460 nm the [Cauchy index](cinema_core/rough_dielectric.blood) controls Snell refraction. The [lossless film](pbr/film.blood) controls reflection probability on both crossings. The [interface stack](indirect/material.blood) retains the interior during total internal reflection. Absorption applies over the actual distance in glass. Paths stop after 12 bounces with no roulette or history. The result is a scene-linear f32 RGB mean from three narrow bands. This model assumes smooth facets in air and omits continuous spectral reconstruction.

At a prism edge, a reflected ray can reach the next facet within the self-intersection cutoff. The [camera walk](indirect/path.blood) keeps positive outward crossings of the innermost triangle shell so that even a short segment attenuates the ray. Pixel 274069, sample 2374 exercises this case on the upper edge.

Run the [geometry, optical and sample indexing controls](transport/glass_tests.blood) and [boundary tests](indirect/interface_tests.blood) with `blood --frozen test pkg/render/transport/glass_tests.blood pkg/render/indirect/interface_tests.blood --engine native`. To publish the complete CPU workload, pass the independently reviewed input pin to the [film host](../film_host/README.md#publish-a-coated-glass-cpu-reference). Candidate capture and comparison are separate steps.

## Trace the simulation and volume benchmark

[SimulationVolume](transport/sim_volume.blood) advances four smoke and fuel jets through 96 steps at 240 Hz. At frame 12 the camera sees the hot source, rising smoke and its shadow on a diffuse floor. All four shutter strata use this frozen state. The [thermal snapshot](../physics/pyro/thermal.blood) assigns the burn energy a Planck spectrum before conversion to scene-linear AP1. Each of the 16 × 16 × 16 cells spans 6.25 cm.

```blood
let volume = floki_render.transport.SimulationVolume.new(.Dxr)?
let pin = volume.inputs().digest()
let smoke = volume.mean(540 * 1920 + 960, 4096)?
```

Inspect `volume.request()`, `volume.scene()` and `volume.plan()` offline. The CPU and [DXR program](../gpu/film_path/volume_shader.blood) sample the same binary32 grid and absolute pixel and sample indices. CPU distances and running means use binary64. [Tracking](transport/volume_tracking.blood) uses Woodcock free flights and residual ratio shadows. The directional light is evaluated at every scattering event and floor hit. Continuation samples the Henyey-Greenstein phase function with g = 0.35 and scattering albedo 0.68, or the cosine hemisphere on the receiver. An exhausted walk fails the sample.

Run `blood --frozen test pkg/render/transport/sim_volume_tests.blood --engine native` to check Beer attenuation, replay, scattering orders and three CPU sample prefixes. The [host](../film_host/README.md#publish-a-simulation-volume-cpu-reference) publishes complete references only.
