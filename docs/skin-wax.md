# Compare skin and paraffin scattering

The left wedge models skin. The right models paraffin. Both taper from 6.5 mm at the base to 0.45 mm at the top. A white disk behind the upper edges reveals differences in transmission. A second disk above the camera lights the front. Since the lamps are neutral, a warm glow comes from wavelength-dependent transport in the material.

## Inspect the scene offline

```blood
let work = floki_render.transport.SkinWax.new(.Dxr)?
let inputs = std.json.encode(work.inputs())
let pin = work.inputs().digest()
let rim = work.mean(140 * 1920 + 500, 64)?
```

[SkinWax](../pkg/render/transport/skin_wax.blood) leaves hardware disabled. Review the inputs, request, scene and plan before approving a pin. Keep it with the source revision. The [benchmark](../pkg/film/benchmark.blood) specifies frame 12 at tick 96, 1920 × 1080 and seed 1102. Pixel indices start at the top left. The CPU and GPU share absolute pixel, sample and dimension addresses across four equal shutter strata. A positive multiple of four up to 4096 is valid for a diagnostic.

### Optical model

The parameters below are authored controls for a thickness comparison. They have no claim to being laboratory measurements. Distances use RGB channel order in linear AP1.

| Material | Apparent albedo | Diffusion distance in mm | Mean free path in mm | IOR | Roughness |
| --- | --- | --- | --- | --- | --- |
| Skin | 0.61, 0.29, 0.18 | 1.00, 0.36, 0.18 | 1.416, 0.907, 0.552 | 1.40 | 0.42 |
| Paraffin | 0.86, 0.79, 0.65 | 2.40, 1.65, 0.94 | 2.526, 1.832, 1.249 | 1.44 | 0.28 |

[Christensen and Burley (2015)](https://www.seanet.com/~myandper/abstract/memo1504.htm) describe the normalized diffusion profile. [Chiang, Kutz and Burley (2016), equations 1 to 3](https://media.disneyanimation.com/uploads/production/publication_asset/153/asset/siggraph2016SSS.pdf) map its controls to single-scattering albedo and mean free path. Their fit assumes a diffuse half-space. Here the [CPU](../pkg/render/transport/skin_wax.blood) and [Slang shader](../pkg/gpu/film_path/sss_shader.blood) trace the finite solids. See PBRT v4 on [volume scattering](https://www.pbr-book.org/4ed/Volume_Scattering), [path sampling](https://www.pbr-book.org/4ed/Light_Transport_II_Volume_Rendering/Volume_Scattering_Integrators) and [GPU rendering](https://www.pbr-book.org/4ed/Wavefront_Rendering_on_GPUs).

Both paths sample a GGX visible normal on entry, exponential free flights, isotropic collisions and smooth Fresnel exits with total internal reflection. Each collision multiplies throughput by the channel's single-scattering albedo. A ray hitting another solid after exit is occluded. The diffuse guide includes only paths with a volume collision. The shared 48-event limit discards unresolved energy and can bias thick regions darker. Increasing samples reduces statistical noise while retaining this truncation. CPU intersections use double precision and convex support planes. The shader uses single precision and ray queries. The planner allows at most 148 queries per sample. Only the DXR device path admits this optical layout.

### Work and memory bounds

The candidate launches 132,710,400 primary rays. The worst case is one primary plus 48 events and one escape ray for each of three channels, or 19,641,139,200 ray queries. At 16 samples per stratum, three 1920-pixel rows fit the [query limit](../pkg/gpu/film_path/plan.blood). Four rows exceed it. Each stratum takes 360 dispatches.

Six 16-byte rows per pixel require 199,065,600 bytes per stratum. A single frame transfers 796,262,400 bytes of raw readback before resolving the four strata. Divide that byte count by measured sustained readback bandwidth for a lower bound on transfer time. Ray traversal, shading, synchronization and host processing add work. These are capacity bounds, not measured speedups.

## Publish and compare

1. Give the independently approved input pin to `floki_film_host.export_skin_wax_reference(directory, pin)?`. The [reference writer](../pkg/film_host/reference.blood) traces 4096 samples for every pixel and verifies the staged RGB file and manifest. Retain the returned reference pin after review.
2. With a device reservation, use [capture_skin_wax](../pkg/film_host/skin_wax_capture.blood) in a fresh process. Supply a new directory, the reviewed input pin and a callback that copies the offline request, selects the authorized adapter and calls [film_path_windows](../pkg/gpu/film_path/dxr_frame.blood) with the admitted shader. The callback runs twice. The host checks both raw reports and requires identical receipt digests. It stages the capture with `benchmark.json` and returns both pins.
3. Put the approved reference files beside the candidate files and supply all three pins independently.

```sh
./floki linear-compare skin-wax captures/skin-wax --reference-sha256 "$referencePin" --receipt-sha256 "$receiptPin" --benchmark-sha256 "$benchmarkPin"
```

The [comparator](../pkg/cli/linear/comparison.blood) reports RGB MAE, RMSE and maximum absolute error, the pixel average of the estimated variance of the 64-sample luminance mean, and its square root. In the benchmark receipt, `work_ns` covers the first frame call, `total_ns` includes the checks and replay, and `peak_memory_bytes` is the peak resident memory of the host process through replay. It includes retained first-frame buffers and excludes dedicated GPU memory. Both output hashes bind the complete raw receipts. The optional benchmark pin can be omitted for an image-only comparison. One frame cannot establish temporal variance or cross-device parity.
