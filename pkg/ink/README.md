# Floki ink

`floki_ink` is the Pure Blood 2D/2.5D vector ink canvas, world-space lighting, planar pattern receiver and GPU visibility-gated raster compiler paired with [`floki_visibility`](../visibility/README.md).

- **Capabilities ([`package.blood`](package.blood)):** `caps: []` (zero host I/O, zero FFI, zero `std.Unsafe`).
- **Dependencies:** `color` (`.Blood`), `math` (`.Blood`), `abi` (`.Blood`), `floki_visibility`, `floki_core`.

## Module map

| Area | Key modules | Purpose |
| --- | --- | --- |
| Binding and coverage | [`binding.blood`](binding.blood), [`coverage.blood`](coverage.blood), [`depth_order.blood`](depth_order.blood), [`winding.blood`](winding.blood), [`face_blocks.blood`](face_blocks.blood), [`seams.blood`](seams.blood) | `chart(scope, key)`, `BoundPath`, `Coverage`, `MaskPaint`, 16 px strip index, 16-tri bounds, seams |
| Canvas | [`canvas/surface.blood`](canvas/surface.blood), [`paint.blood`](canvas/paint.blood), [`owners.blood`](canvas/owners.blood), [`receiver.blood`](canvas/receiver.blood) | `Canvas2D`, `blit_plate`, planar receivers (`add_receiver`, `bind_receiver`), owners |
| Compiler (`compiler/`) | [`compile.blood`](compiler/compile.blood), [`state.blood`](compiler/state.blood), [`emit.blood`](compiler/emit.blood), [`finish.blood`](compiler/finish.blood), [`alpha.blood`](compiler/alpha.blood), [`group.blood`](compiler/group.blood), [`opt.blood`](compiler/opt.blood), [`plates.blood`](compiler/plates.blood), [`covered_frame.blood`](compiler/covered_frame.blood), [`sample_history.blood`](compiler/sample_history.blood), [`receiver.blood`](compiler/receiver.blood), [`tile_bin.blood`](compiler/tile_bin.blood) | `compile_canvas*`, `coverage_upload`, `SampleHistory.from_upload`, `.Transparent` batch flushing, RGB32F receiver upload |
| Geometry and shading | [`geometry/curves.blood`](geometry/curves.blood), [`shapes.blood`](geometry/shapes.blood), [`shading/illumination.blood`](shading/illumination.blood), [`incident.blood`](shading/incident.blood), [`material.blood`](shading/material.blood) | Curves, outlines, `PointLamp`, `SurfaceOptics`, `LightSpace`, `ArtMaterial` |
| GPU shaders | [`hlsl.blood`](hlsl.blood), [`metal.blood`](metal.blood), [`receiver_shader.blood`](receiver_shader.blood) | `hlsl_raster()`, `metal_raster()`, receiver filtering and Oklab shoulder |

## Surface binding and world-space lighting

- **Chart binding:** Name charts via `chart(scope, key)` (preserves `StableId.named(.Submesh, scope, key)`; omit camera/triangle order). Bind fitted primitive ranges once via [`Vis3dScene.bind_surfaces`](../visibility/surface.blood), lower [`BoundPath`](binding.blood) with `path.tag(scene.surfaces)` in local paint order, and reserve `Mark.Screen` for screen artwork. Depth tags survive clips/groups while alpha masks strip tags ([`visibility3d_tests.blood`](compiler/visibility3d_tests.blood)). Full-screen `canvas.blit_plate(slot, .Normal, 1.0, true)` replaces receiver color while keeping earlier depth-tagged painted witnesses and probe masks intact.
- **Lighting ([`shading/illumination.blood`](shading/illumination.blood)):** `PointLamp` weight is `power * visibility * max(N.L, 0) / (4 * pi * max(distance^2, radius^2))` (saturating at max finite `f32`). `SurfaceOptics` splits Fresnel specular, `transmission` and Lambertian diffuse (`1 / pi`):

```blood
let lamp = floki_ink.PointLamp { position_m: math.Vec3.Y, power: 12.0, radius_m: 0.03 }
let hit = lamp.sample(math.Vec3.ZERO, math.Vec3.Y, floki_core.Unit01.one())
let response = (floki_ink.SurfaceOptics { ior: 1.5, transmission: floki_core.Unit01.zero() }).response(hit.cosine)
let sum = floki_ink.LightSpace.Linear709.dark().add(floki_ink.ColorLin.from_hex(0xffcc88), hit.weight * response.diffuse_gain())
```

Sum lamps in [`shading/incident.blood`](shading/incident.blood), then multiply by linear pigment once (or call `material.diffuse_radiance(incident, response)` for `ArtMaterial`) before exposure and sRGB encoding.

## Light a repeating pattern across a planar receiver

Project the four world rectangle corners into local space in order `(0,0), (1,0), (1,1), (0,1)` (keep offscreen corners). Sample endpoints inclusively (`u = i / (columns - 1)`, `v = j / (rows - 1)`), row-major with columns varying fastest, storing [linear Rec.709](../core/color/rec709.blood) energy per unit albedo after diffuse normalization while leaving pattern tiles unlit and highlights > 1 intact (`2..=256` samples/axis in [`canvas/receiver.blood`](canvas/receiver.blood)):

```blood
let .Some(wall) = canvas.add_receiver(corners, columns, rows, samples) else { return false }
for id in panel_patterns { if !canvas.bind_receiver(id, wall) { return false } }
```

Bind before appending and reuse the receiver across cuts. [`compiler/receiver.blood`](compiler/receiver.blood) uploads one RGB32F grid (12 B/node, <= 768 KiB) per used receiver and packs the homography in the 160-byte path. [`receiver_shader.blood`](receiver_shader.blood) filters straight sRGB pigment premultiplied in linear light, multiplies by the clamped bilinear field, applies the [Oklab highlight shoulder](../core/color/oklab.blood) and encodes sRGB. See [backend pattern receiver checks](../film_gpu/README.md#pattern-receiver-checks).

## GPU execution

Pack compiled scenes and fitted geometry via [`compiler/covered_frame.blood`](compiler/covered_frame.blood) and validate cross-batch tile history via [`compiler/sample_history.blood`](compiler/sample_history.blood):

```blood
let packet = scene.coverage_upload(geometry, probe)?
let (history, words) = floki_ink.SampleHistory.from_upload(packet.view_of(), version)?
```

- **Evidence and history:** Allocate `words` `u32` elements (4 witness words/pixel + optional probe + 1,280-word history tiles). Pass `history.operation(i, scene.ops.len())` in upper 30 control bits (low 2 bits = clear/visibility), synchronize dependent dispatches, and keep the packet immutable until done. Low 30 evidence bits store 1-based hit primitive; bit 30 = equal-depth overlap; bit 31 = accepted physical paint. See [evidence header](../visibility/README.md#read-four-samples-per-pixel) and [retaining samples between ink batches](../visibility/README.md#retaining-samples-between-ink-batches).
- **Coverage, masks and transparency:** [`Coverage`](coverage.blood) builds per-16x16-tile chains, `MaskPaint`/`attach_mask` masks, `paint_alpha` (word 15; fractional brushes skip opaque lists), 16 px [`winding.blood`](winding.blood) strip offsets (bit 31 of word 13), and 16-triangle [`face_blocks.blood`](face_blocks.blood) bounds. `.Transparent` paths peel at batch end in [`hlsl.blood`](hlsl.blood) / [`metal.blood`](metal.blood), and [`compiler/state.blood`](compiler/state.blood) flushes open transparent batches before unbound 2D draws, inline clips or blend groups.
- **Bindings:** `floki_visibility.hlsl_visibility` / `metal_visibility` + `hlsl_raster` / `metal_raster` bind coverage on D3D12 `t2`/`t5` (Metal `3`/`6`) and evidence UAV on D3D12 `u5`/`u5` (Metal `4`/`7`).

## Verification

```sh
blood --frozen test pkg/ink pkg/visibility
blood --frozen test pkg/ink/shading pkg/ink/canvas/receiver_tests.blood pkg/ink/compiler/receiver_tests.blood pkg/ink/compiler/covered_frame_tests.blood --engine native
```
