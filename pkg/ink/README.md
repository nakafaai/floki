# Floki ink

Use `chart(scope, key)` with a permanent instance name and an unambiguous anatomical part, asset and chart name. The result preserves both words of `floki_core.StableId.named(.Submesh, scope, key)`. Keep camera and triangle order out of the name.

Collect the fitted primitive ranges, then call [Vis3dScene.bind_surfaces](../visibility/surface.blood) once. A [BoundPath](binding.blood) retains its rest coordinates, oriented tangent frame, material, local order and coverage role. Lower it with `path.tag(scene.surfaces)` and preserve local paint order. Use `Mark.Screen` only for intentional screen artwork. A detached physical path, singular frame or mismatched material fails before rasterization.

Run `blood --frozen test pkg/ink pkg/visibility` for the CPU contract. Device validation requires a renderer with a leased hardware backend.

## GPU execution

Build [Coverage](coverage.blood) from the same compiled path order and expanded segments used for color. Call `begin_path` for every path including clips, append each accepted edge, then check `balanced()`. Keep the resulting words resident through visibility and the final raster. Each 16 by 16 tile has independent coverage, outline and triangle-edge chains. The edge chain recovers hits lost to floating-point cancellation on projected boundaries. The GPU recomputes signed edges using homogeneous coordinates and applies the same clip and winding rules before comparing forward depths. The comparison has no distance bias. Primitives outside the authored patch stay ineligible, even when two folds share a chart. The camera, slot and clip directory belongs to a single gate. An out-of-order path or incorrect segment count invalidates the upload.

For an isolated solid vector mask, supply each normal brush's premultiplied channel and alpha as `MaskPaint` to `begin_path`. Keep clips in the same stream. After all paths, call `attach_mask(first, limit, start, end)` with the half-open source and mask ranges. The isolated compositor applies a resolved mask texel. Keep the four mask windings separate through every brush, then resolve each mask once. A zero texel contributes no depth. A partially transmitting texel needs the backing color under every covered source sample. The original compositor applies the tint after each source sample passes its own depth and clip checks. Inline geometric cutouts continue to test each lane independently.

Use `floki_visibility.hlsl_visibility(ray_query)` or `floki_visibility.metal_visibility()` for depth and `hlsl_raster()` or `metal_raster()` for color. Supply the immutable coverage buffer on D3D12 t2 for visibility and t5 for raster, with the evidence UAV at u5 in both. On Metal the buffer pair uses 3 and 4 for visibility and 6 and 7 for raster. Allocate four evidence words per pixel plus one word per path per selected pixel. The first four coverage words select x, y, width and height in pixels for per-path masks. Zero extent disables per-path recording.

The low 30 bits of each evidence word identify the one-based hit primitive. Bit 30 flags an undeclared equal-depth overlap and bit 31 records accepted physical paint. The probe tail uses original path indices and four-bit sample masks. Read before clearing. The separate one-sample owner texture retains the original parent for ambient occlusion.
