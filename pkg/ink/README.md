# Floki ink

Use `chart(scope, key)` with a permanent instance name and an unambiguous anatomical part, asset and chart name. The result preserves both words of `floki_core.StableId.named(.Submesh, scope, key)`. Keep camera and triangle order out of the name.

Collect the fitted primitive ranges, then call [Vis3dScene.bind_surfaces](../visibility/surface.blood) once. A [BoundPath](binding.blood) retains its rest coordinates, oriented tangent frame, material, local order and coverage role. Lower it with `path.tag(scene.surfaces)` and preserve local paint order. Use `Mark.Screen` only for intentional screen artwork. A detached physical path, singular frame or mismatched material fails before rasterization.

The [compiler tests](compiler/visibility3d_tests.blood) check that depth tags survive clips and isolated groups. Alpha masks strip the tag so the mask cannot occlude a physical surface.

A full-screen `canvas.blit_plate(slot, .Normal, 1.0, true)` on [Canvas2D](canvas/surface.blood) replaces the receiver's color. Earlier depth-tagged paths still write the receiver's painted witnesses and per-path probe masks. The [compiler](compiler/compile.blood) keeps those raster batches in order and clears the target before painting, either separately or in the first full raster. It can still skip an untagged backdrop and its clear when the plate overwrites them before any read.

Run `blood --frozen test pkg/ink pkg/visibility` for the CPU contract. Device validation requires a renderer with a leased hardware backend.

## Light a surface in world space

Give [PointLamp](shading/illumination.blood) a centre and radius in metres. Use the same axes and scale for the receiver. Its outward normal can have any nonzero length. Supply visibility from the path between the receiver and the lamp, once per sample. Zero blocks the direct path. Indirect light and camera exposure belong to separate steps.

```blood
let lamp = floki_ink.PointLamp { position_m: math.Vec3.Y, power: 12.0, radius_m: 0.03 }
let hit = lamp.sample(math.Vec3.ZERO, math.Vec3.Y, floki_core.Unit01.one())
let optics = floki_ink.SurfaceOptics { ior: 1.5, transmission: floki_core.Unit01.zero() }
let response = optics.response(hit.cosine)
let light = floki_ink.LightSpace.Linear709.dark()
let source = floki_ink.ColorLin.from_hex(0xffcc88)
let sum = light.add(source, hit.weight * response.diffuse_gain())
```

For a pattern, repeat the last addition on the running [linear sum](shading/incident.blood) for each lamp, using that lamp's own hit and response. Multiply the resulting `.Linear` channels by the linear pigment at the same surface point once. For a solid [ArtMaterial](shading/material.blood), use `light.add(source, hit.weight)` instead and pass the `.Linear` value to `material.diffuse_radiance(incident, response)` for each lamp. That method includes both the diffuse gain and the primary pigment. Sum radiance before exposure, roll-off and sRGB encoding.

The lamp emits total isotropic power per unit linear source channel. Its weight is `power * visibility * max(N.L, 0) / (4 * pi * max(distance², radius²))` for unit directions. Doubling distance outside the radius divides irradiance by four. The radius bounds close samples without setting a far cutoff. Zero radius gives an ideal point. Coincident points, degenerate normals and invalid lamp inputs give zero weight. The weight saturates at the largest finite `f32` on overflow.

Use the ratio of transmitted to incident refractive index for `ior`. Fresnel reflection reserves the specular share. Of the remainder, `transmission` passes through, and the pigment reflects a fraction of the diffuse share and absorbs the rest. The diffuse gain includes the Lambertian factor `1 / pi`. Set transmission to zero for an opaque substrate or one for a clear interface. Keep canvas coverage, material names and `sheer` independent of those coefficients. The split describes one interface. It does not trace reflected or refracted rays.

The model follows [PBRT point lights](https://pbr-book.org/4ed/Light_Sources/Point_Lights), [dielectric reflection and transmission](https://pbr-book.org/4ed/Reflection_Models/Specular_Reflection_and_Transmission), [diffuse reflection](https://pbr-book.org/4ed/Reflection_Models/Diffuse_Reflection) and [Filament's finite punctual lights](https://google.github.io/filament/main/filament.html#punctual-lights). Run the [CPU examples and energy checks](shading/illumination_tests.blood) with `blood --frozen test pkg/ink/shading`.

## Light a repeating pattern across a planar receiver

Project all four corners of one world rectangle into the path's local space in order (0,0), (1,0), (1,1), (0,1). Keep offscreen corners. A folded quad or a plane crossing the camera requires a different visible domain. Sample the full world rectangle including both endpoints of each axis. For column `i` and row `j` use `u = i / (columns - 1)` and `v = j / (rows - 1)` in world space. Store the rows consecutively with columns varying fastest.

Use the existing light transport and visibility at each sample. Supply [linear Rec.709](../core/color/rec709.blood) energy per unit albedo after the material's diffuse response, including its normalization once. Keep the pattern tile unlit. Leave highlights above one intact. The [receiver](canvas/receiver.blood) accepts 2 through 256 samples per axis and finite nonnegative channels representable in binary32.

```blood
let .Some(wall) = canvas.add_receiver(corners, columns, rows, samples) else { return false }
for id in panel_patterns {
    if !canvas.bind_receiver(id, wall) { return false }
}
```

Bind on the canvas owning the pattern definitions before appending it. The binding applies to every use of a definition. Keep the same receiver on both sides of a cut and the same pattern transform for continuous grain. Separate definitions can carry different fields over the same pigment. Use [the projection and binding fixtures](canvas/receiver_tests.blood) to check winding, rejected input, append and plate identity.

The [compiler](compiler/receiver.blood) uploads one RGB32F grid per used receiver. It stores the raster-to-receiver homography in unused pattern lanes of the 160-byte path. The grid occupies 12 bytes per node, up to 768 KiB. The [shared raster code](receiver_shader.blood) decodes the tile's straight sRGB pigment, filters it with premultiplied weights in linear light and multiplies it by the clamped, bilinear field. Only then does it apply the [Oklab highlight shoulder](../core/color/oklab.blood), encode sRGB and restore premultiplied coverage. The GPU uses a bounded chroma search. Check saturated highlights on hardware when matching the double-precision reference.

Run `blood --frozen test pkg/ink/canvas/receiver_tests.blood pkg/ink/compiler/receiver_tests.blood --engine native` to inspect the compiled resources and shared edge without a device. Follow the [backend instructions](../film_gpu/README.md#pattern-receiver-checks) for shader compilation and pixel checks.

## GPU execution

Pass a [probe](../visibility/evidence.blood) as the optional third argument to `Coverage.new(scene, paths, probe)` for per-path masks. The default records only the four witnesses per pixel. The constructor writes the [version 1 evidence header](../visibility/README.md#read-four-samples-per-pixel) before the path directory. Reserve `Evidence.word_count()` words for the proof, followed by any color history. Use the same packet for both passes.

For a compiled canvas, [pack the frame](compiler/covered_frame.blood) in one call. Supply its fitted geometry at the same camera extent and a probe in output pixels. The empty probe disables per-path capture.

```blood
let packet = scene.coverage_upload(geometry, probe)?
let (history, words) = floki_ink.SampleHistory.from_upload(packet.view_of(), version)?
```

Use the negotiated evidence version. Allocate `words` 32-bit elements for the entire evidence buffer. This includes the [sample history](compiler/sample_history.blood) for tiles that cross bound raster batches. For each raster or composite at index `i`, use `history.operation(i, scene.ops.len())` as the directory index in the upper 30 control bits. Keep the two low bits for clear and visibility. Preserve operation order and synchronize every write before a dependent dispatch. The prefix stays readable when an offscreen surface is cleared or reused.

Before allocating, `SampleHistory.from_upload` checks the packed tables in operation order and reconstructs first writes from the end of the evidence prefix. Every new tile reserves 1,280 consecutive words. Only a destination may carry the fresh bit. A nonzero source or matte address must point to a complete tile allocated in an earlier dispatch. Cells in the same dispatch can run concurrently. Discard the packet on any error and keep it immutable until the last dispatch finishes.

Run `blood --frozen test pkg/ink/compiler/covered_frame_tests.blood --engine native` to check receiver evidence across plate replacement, two adjacent tiles, both mask channels, scissored writes and rejected packets. These fixtures inspect the compiled commands, upload and allocation plan on the CPU. Execution and pixel equivalence require a device.

Build [Coverage](coverage.blood) from the same compiled path order and expanded segments used for color. Call `begin_path` for every path including clips, append each accepted edge, then check `balanced()`. Keep the resulting words resident through visibility and the final raster. Each 16 by 16 tile has independent coverage, outline and triangle-edge chains. The edge chain recovers hits lost to floating-point cancellation on projected boundaries. Each triangle carries three signed edge equations computed from its original world vertices and camera ray. The device evaluates their enclosing fixed-point intervals on the eighth-pixel grid. It checks every direct hit and replays every candidate in a touched boundary tile with the same equations before testing clips, winding and forward depth. The comparison has no distance bias. Primitives outside the authored patch stay ineligible, even when two folds share a chart. The camera, slot and clip directory belongs to a single gate. An out-of-order path or incorrect segment count invalidates the upload.

For an isolated solid vector mask, supply each normal brush's premultiplied channel and alpha as `MaskPaint` to `begin_path`. Keep clips in the same stream. After all paths, call `attach_mask(first, limit, start, end)` with the half-open source and mask ranges. The isolated compositor applies a resolved mask texel. Keep the four mask windings separate through every brush, then resolve each mask once. A zero texel contributes no depth. A partially transmitting texel needs the backing color under every covered source sample. The original compositor applies the tint after each source sample passes its own depth and clip checks. Inline geometric cutouts continue to test each lane independently.

For a solid brush, pass the compiled alpha in `[0, 1]` as the final `paint_alpha` argument to `begin_path`. The default is 1. Word 15 of each path record holds its binary32 bits. Fractional fills and silhouettes stay out of the opaque candidate lists. A visible patch in front of the backing can still paint, including an authored outline within its projected radius. Test the original support range and sidedness at the sample. The shader uses alpha for eligibility only and blends the original pigment once. A brush behind another opaque patch stays hidden.

The [winding index](winding.blood) groups long contours by 16-pixel strip. Keep calling `edge` in source order, once per segment. The last call builds the index when it saves traversal. On a direct path, word 13 is the first edge offset. With bit 31 set, its low bits point to the first of the strip offsets, including one end sentinel. Each strip keeps complete endpoint words. The shared GPU code still evaluates all four sample positions, half-open crossings, winding rules and clip ancestors. Use the packer and shaders from the same revision.

Use `floki_visibility.hlsl_visibility(ray_query)` or `floki_visibility.metal_visibility()` for depth and `hlsl_raster()` or `metal_raster()` for color. Supply the immutable coverage buffer on D3D12 t2 for visibility and t5 for raster, with the evidence UAV at u5 in both. On Metal the buffer pair uses 3 and 4 for visibility and 6 and 7 for raster. Allocate four evidence words per pixel plus one word per path per selected pixel. The first four coverage words select x, y, width and height in pixels for per-path masks. Zero extent disables per-path recording.

For covered paths, [chart bounds](face_blocks.blood) enclose consecutive groups of 16 triangles. They enclose both windings of the signed edge tests and the projected endpoints used by outline ink. A degenerate projection keeps the whole group. Partial groups and groups overlapping the sample still run the individual depth and edge tests in source order. The rectangle can exclude work but never supplies depth or coverage.

The low 30 bits of each evidence word identify the one-based hit primitive. Bit 30 flags an undeclared equal-depth overlap and bit 31 records accepted physical paint. The probe tail uses original path indices and four-bit sample masks. Read before clearing. The separate one-sample owner texture retains the original parent for ambient occlusion.

For isolated layers that share covered samples across dispatches, see [retaining samples between ink batches](../visibility/README.md#retaining-samples-between-ink-batches). Reserve the optional per-target color region after all probe words. Zero upper control bits require no extra allocation.

A `.Transparent` path defers to the batch-end peel loop in [hlsl_raster](hlsl.blood) and [metal_raster](metal.blood). The [compiler](compiler/compile_state.blood) flushes any open raster batch that contains a `.Transparent` path before emitting subsequent unbound 2D paths, inline clips, or inline blend groups, and isolates clip or mask groups that inherit or contain `.Transparent` tags so the peel pass preserves painter order and clip boundaries.
