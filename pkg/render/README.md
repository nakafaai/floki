# Scene rendering (`floki_render`)

`floki_render` is Floki's Layer 3 Pure Blood rendering library (`caps: []`, forwarding `allow_ffi` to `floki_gpu` in [package.blood](package.blood)). It plans scenes, runs CPU raster, compositing, baking, and path-transport references, and hosts the capability-free FrameGraph, canonical `25+7` Visibility Buffer, shadow atlas, GI, VSM, and TSR core without opening a native device. See [docs/source-boundary.md](../../docs/source-boundary.md).

- **Dependencies:** `color` (`.Blood`), `floki_core`, `floki_math`, `floki_assets`, `floki_graph`, `floki_physics`, `floki_rig`, `floki_cinema`, `floki_film`, `floki_denoise`, `floki_gpu`.
- **Canonical guides:** [scene plans](../../docs/scene-plan.md), [film studies](../../docs/film-studies.md) ([After Rain](../../docs/after-rain.md), [Cinder](../../docs/cinder.md), [Patina](../../docs/patina.md), [Rainlight](../../docs/rainlight.md), [Spindrift](../../docs/spindrift.md)), [compositing](../../docs/compositing.md), [indirect transport](../../docs/indirect.md), [skin and wax](../../docs/skin-wax.md), [Vulkan ray queries](../../docs/vulkan-query.md), [ADR 0006](../../docs/adr/0006-cinema-core-pure-blood.md).

## Subfolder map

| Area | Entry modules | Responsibility |
| --- | --- | --- |
| Root and NPR | [`pipeline.blood`](pipeline.blood), [`scene_builder.blood`](scene_builder.blood), [`npr_pipeline.blood`](npr_pipeline.blood), [`finish_catalog.blood`](finish_catalog.blood) | Pose hold clocks, room dressing ([`RoomGeometry`](../graph/README.md#build-a-room)), NPR validation, `raster_ref.blood`, `film_mesh.blood`, `film_resolve.blood`, finish catalog |
| `plan/` | [`plan/world.blood`](plan/world.blood), [`plan/survey.blood`](plan/survey.blood), [`plan/checks.blood`](plan/checks.blood) | Shot plans, bounds surveys, oriented-box bearing and sweep checks |
| `scene/` | [`scene/types.blood`](scene/types.blood), [`scene/raster.blood`](scene/raster.blood), [`scene/visibility.blood`](scene/visibility.blood), [`scene/query.blood`](scene/query.blood) | `RenderScene`, dual-lens strips, picking, history, style/duotone, packing, ray queries |
| `framegraph/` | [`framegraph/schedule.blood`](framegraph/schedule.blood), [`framegraph/aliasing.blood`](framegraph/aliasing.blood), [`framegraph/lookdev_graph.blood`](framegraph/lookdev_graph.blood) | DAG compiler, dead-pass culling, barriers/fences, transient VRAM aliasing |
| `visbuf/` | [`visbuf/scene.blood`](visbuf/scene.blood), [`visbuf/raster.blood`](visbuf/raster.blood), [`visbuf/resolve.blood`](visbuf/resolve.blood) | Canonical `25+7` `VisPixel` rasterizer, Hi-Z, 5-bin `LookBin`, barycentric pull, `XeGTAO`, BVH path trace |
| Shadows, GI, VSM, TSR | [`shadows/atlas.blood`](shadows/atlas.blood), [`radiance_cascades.blood`](radiance_cascades.blood), [`vsm.blood`](vsm.blood), [`tsr.blood`](tsr.blood), [`denoise/graph.blood`](denoise/graph.blood) | Reverse-Z shadow atlas/CSM/PCF/PCSS, 3D Radiance Cascades, 16K VSM, YCoCg TSR, canonical `floki_denoise` FrameGraph |
| `verify/` | [`verify/anatomy.blood`](verify/anatomy.blood), [`verify/capture.blood`](verify/capture.blood), [`verify/after_rain.blood`](verify/after_rain.blood) | Render-coupled room anatomy (`RoomContacts`/`verify_anatomy`/`sample_exposure`), `validate_capture_request`, After Rain `RainHistory`/`rain_light_pair` (keeps `pkg/verify` 100% free of `floki_render` and FFI grants) |
| `comp/` | [`comp/graph.blood`](comp/graph.blood), [`comp/plan.blood`](comp/plan.blood), [`comp/render.blood`](comp/render.blood) | Scene-linear AP1 compositing graphs, tile planning, LUTs, masks, filters |
| `bake/` | [`bake/pipeline.blood`](bake/pipeline.blood), [`bake/dispatch.blood`](bake/dispatch.blood), [`bake/mesh.blood`](bake/mesh.blood) | Cage projection, normal/ORM mips, GPU AO dispatch, meshlet LOD pages, colliders |
| `pbr/`, `indirect/`, `transport/` | [`pbr/surface.blood`](pbr/surface.blood), [`indirect/pipeline.blood`](indirect/pipeline.blood), [`transport/wavefront/pbr_scene.blood`](transport/wavefront/pbr_scene.blood) | OpenPBR subset, clustered lights, wavefront/indirect path tracing, ADR 0006 references |
| `cinema_core/` | [`cinema_core/ggx_multiscatter.blood`](cinema_core/ggx_multiscatter.blood), [`cinema_core/subsurface_transport.blood`](cinema_core/subsurface_transport.blood), [`cinema_core/hair_bsdf.blood`](cinema_core/hair_bsdf.blood) | CPU-only GGX multiscatter, dispersive dielectric, Charlie sheen, analytic SSS, hair curve/BCSDF |
| `studies/` | `after_rain/`, `cinder/`, `patina/`, `rainlight/`, `spindrift/` | Procedural [`floki_film.FilmScene`](../film/scene.blood) builders for the five film studies |

## Real-time FrameGraph, Visibility Buffer, shadows, GI, and TSR

- **FrameGraph (`framegraph/`):** Compiles `ResourceDesc` and `PassNode` (`Graphics`, `AsyncCompute`, `Copy`) DAGs with Kahn ordering, WAR sequencing, cycle/undefined-read rejection, dead-pass culling, `QueueSync` fences, transition/UAV/`RenderTarget -> Present` barriers, and transient VRAM aliasing (`>= 40%` savings with `AliasingBarrier` records on `build_visbuf_lookdev_framegraph`).
- **Canonical `25+7` Visibility Buffer (`visbuf/`):** `8x8` tile Reversed-Z rasterizer writing canonical `floki_gpu.VisPixel` (`25-bit visible_meshlet_id + 1 | 7-bit local_tri_id`, up to `33,554,431` meshlets/frame, `<= 128` local triangles/meshlet, `0` = sky, matching [`pkg/gpu/visbuf/`](../gpu/README.md#visibility-buffer-gpu-abi-and-compute-shaders)). Includes `HiZPyramid` culling (`visbuf/hiz_binning.blood`), homogeneous barycentric derivatives (`visbuf/barycentric.blood`), MikkTSpace normal pulling, 5-bin `LookBin` (`OpenPbr`, `RetroVhs`, `SootCel`, `Hair`, `Water`) 2D `IndirectDispatchArgs` (`<= 65535`/axis), `BlasRefitPlanner` handoff, three raster resolve modes (`PhotorealOpenPbr`, `RetroVhsHorror`, `SootStorybookCel` with `XeGTAO`/OKLCH), and BVH `OfflinePathTrace` (`visbuf/path_trace.blood`).
- **Shadows, GI, VSM, TSR, denoise:** `shadows/` packs up to 8 Reverse-Z casters (Practical Split CSM, spot, 6-face point) into a `4096x4096` desktop or `2048x2048` mobile atlas with 16-tap PCF/PCSS; `radiance_cascades.blood` merges 3D octahedral probes; `vsm.blood` manages `16384x16384` clipmaps (`128x128` pages, LRU, dirty-AABB invalidation); `tsr.blood` runs Halton 2D Reversed-Z reprojection with `3x3` YCoCg clamping; `denoise/graph.blood` wires GPU AOV denoising.
- **Scale and look-dev proofs ([`g6_dual_proof_tests.blood`](g6_dual_proof_tests.blood)):** Exercises LWC (`1e12` mm) + 10M-instance LOD + 4K 5-bin `LookBin` + 16-pass FrameGraph aliasing (`>= 40%` savings) and the procedural horror slice (`.fpcg` + Surface Nets + KTX2 `.fpak < 50 MB`) across all four Look-Dev modes with bit-exact BLAKE3 replay.

## Measure a scene

Use `shot_plan(world, part, t)` (`plan/world.blood`) on a serialized room at a zero-based part and timestamp to dress the set via `scene_builder.blood`, pull cameras from [`../cinema/camera_pair.blood`](../cinema/camera_pair.blood), sample 17 instants across the shot, reject duplicate names, and keep decals out of solid checks. Call `RenderScene.plan()` (`plan/survey.blood`) on an admitted exposure for world triangles, 128-bit stable IDs, and bounds in metres; add oriented solids to `ScenePlan.new(title)?` and query `plan.swing` / `plan.bearing(receiver, underside, tolerance_m)?` (`plan/checks.blood`). See [docs/scene-plan.md](../../docs/scene-plan.md).

## Scene raster, picking, and ray queries

Build one `RenderScene` (`scene/types.blood`) per rational frame, stage revision, and seed (or via `SceneInstance.from_sop` in `scene/sop.blood`, matching [GLB export](../interop/README.md#export-an-edited-polygon-mesh-to-glb) triangle IDs). Frame views with `SceneView.new` (`scene/camera.blood`), evaluate `raster_pair` or tiled `strips()` (`<= 65,536` pixels, `<= 1,048,576` fragments/window), and query `Pick` (`scene/visibility.blood`) for hits, normals, barycentrics, depth, and first opaque blocker (glass stays pickable). `scene/history.blood`, `scene/style.blood`, `scene/duotone.blood`, and `scene/pack.blood` handle temporal resets, ink/Slang passes, and packing; `scene/query.blood` builds inline ray-query plans checked in [docs/vulkan-query.md](../../docs/vulkan-query.md#compare-a-scene).

## Film studies, NPR, and CPU compositing

Film studies construct `floki_film.FilmScene` and [`floki_film`](../film/material.blood) finishes directly for the [GPU film camera](../gpu/film/host/camera.blood); parameter tables and capture steps live in [docs/film-studies.md](../../docs/film-studies.md) and each study guide above. `finish_catalog.blood` supplies a JSON-round-trippable catalog (brass, enamel, oak, basalt, iron) for [layered film faces](../gpu/README.md#layered-finishes-on-the-film-camera). `npr_pipeline.blood` reads show-neutral `floki_rig` kinds, converts sRGB via `color.Rgb.from_srgb_u8`, validates target layout, and defers device submission to the [CLI](../cli/README.md#render-on-a-supported-device) and [Vulkan setup](../gpu/vulkan/README.md). Scene-linear AP1 compositing (`comp/`) is in [docs/compositing.md](../../docs/compositing.md).

## CPU materials and light transport

Bind an admitted `RenderScene` with `PbrScene.build` and trace via `Queue` (`transport/wavefront/queue.blood`) using clustered direct lighting, power-heuristic MIS, optional first-vertex reservoir reuse, and tile moments (`Queue.render_scene` in `transport/wavefront/image.blood`; see [light_plate_tests.blood](../cli/light_plate_tests.blood)):

```blood
let bound = floki_render.PbrScene.build(scene, lens, move bindings, move lamps, floki_math.vec3(0.0, 0.0, 0.0), floki_render.PbrGrid { columns: 8, rows: 8, slices: 8, capacity: 16 })?
let rgb = floki_render.transport.Queue.new(1)?.trace_scene(bound, bound.config(), [bound.request(0, 0, 0)?], [])?[0].radiance()
```

- **OpenPBR (`pbr/`) and indirect (`indirect/`):** Linear diffuse, anisotropic GGX, metallic, coat, three-band film, fuzz, thin sheets, tangent/bump lookup, projection-only LOD, plus multi-bounce volumes, liquids, nested dielectrics, and motion reprojection ([docs/indirect.md](../../docs/indirect.md)).
- **Cinema Core (`cinema_core/`):** CPU-only reference primitives (no GPU/Slang/BVH parity; `pbr/` defaults unchanged): Kulla-Conty GGX multiscatter, Cauchy dispersive dielectric, Charlie sheen, analytic sphere/slab SSS walks, and hair capsule/BCSDF models.
- **ADR 0006 references (`transport/`):** `FilmChart` (`transport/chart.blood`), `SkinWax` (`transport/skin_wax.blood`, [docs/skin-wax.md](../../docs/skin-wax.md)), `CoatedGlass` (`transport/glass.blood`, [DXR bounds](../gpu/README.md#plan-coated-glass-on-dxr), [publish](../film_host/README.md#publish-a-coated-glass-cpu-reference)), and `SimulationVolume` (`transport/sim_volume.blood`, `16x16x16` Woodcock/residual-ratio pyro grid, [publish](../film_host/README.md#publish-a-simulation-volume-cpu-reference)).

### Inspect macro hair on the CPU

[`MacroHair`](transport/macro_hair.blood) frames nine crossing fibers at 24 mm focus (66 to 82 micrometres wide, 20 paired ribbon spans/fiber) with backlight (`TT`) and front lights (`R`, `TRT`). `MacroHair.new(.Dxr)?` plans the DXR candidate offline (`hair.request()`, `hair.scene()`, `hair.plan()`, `hair.inputs().digest()`); `hair.mean(540 * 1920 + 960, 4096)?` evaluates the binary64 CPU reference via `transport/fiber.blood` (impact-parameter Fresnel, melanin absorption, trimmed-logistic azimuth, folded-Gaussian elevation, residual internal lobe; no inter-fiber multiple scattering). Run `transport/macro_hair_tests.blood` and use [the film host](../film_host/README.md#publish-a-macro-hair-cpu-reference) to publish full references.

## Asset baking and streaming

`BakeCell` (`bake/pipeline.blood`) bakes a low-res receiver against a high-res scene in metres (`<= 262,144` texels/map, `<= 4,096`/axis, straight linear sRGB): validate UVs/padding, project cage hits, shade RGBA8/normal/`ORM` mips, and build meshlet LOD pages (`cell.geometry(...)`, `bake/pages.blood`) and static/convex colliders (`cell.collider(...)`, `bake/collider.blood`).

### Prepare a compute dispatch

Call `let job = cell.dispatch(library)?` with `cell.maps(library)?` inputs to resolve cage hits, material tiles, and thickness on CPU while delegating AO rays to compute. Bind `job.buffer(i)?` (`0..=3`) per [the GPU asset kernel layout](../gpu/README.md#bake-normals-and-occlusion-offline), allocate `job.output_bytes()` at binding `4`, dispatch `job.groups()` workgroups in X (`1` in Y/Z), and call `job.finish(readback)?` once. Compare against `cell.maps(library)?` for device qualification (`bake/dispatch_tests.blood`, `bake/projection_tests.blood`).

## Verification

```sh
blood --frozen test pkg/render
blood --frozen test pkg/render/framegraph/compile_tests.blood pkg/render/visbuf/resolve_tests.blood pkg/render/visbuf/barycentric_tests.blood pkg/render/shadows/shadows_tests.blood pkg/render/radiance_cascades_tests.blood pkg/render/vsm_tests.blood pkg/render/tsr_tests.blood --release --engine native
blood --frozen --read-only-store test --release --engine native pkg/render/g6_dual_proof_tests.blood
blood --frozen test pkg/render/scene/raster_tests.blood pkg/render/transport/wavefront/pbr_scene_tests.blood pkg/render/transport/macro_hair_tests.blood pkg/render/transport/glass_tests.blood pkg/render/transport/sim_volume_tests.blood --engine native
blood --frozen test pkg/render/cinema_core/ggx_multiscatter_tests.blood pkg/render/cinema_core/subsurface_tests.blood pkg/render/cinema_core/hair_bsdf_tests.blood --engine native --release
blood --frozen --read-only-store bench pkg/cli/film/scene_bench.blood -k bench_cinder_scene --samples 5
```
