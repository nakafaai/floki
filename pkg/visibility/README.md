# Floki visibility

`floki_visibility` is the canonical, zero-duplication Pure Blood library package for Pass 1 3D GPU per-pixel visibility (Direct3D 12 SM 6.5 DXR 1.1 Inline RayQuery, Direct3D 12 SM 5.1 fallback compute, and Metal 3 fallback compute) and Pass 2 perspective-correct `1/z` visibility gating.

It declares zero host capabilities (`caps: []`), zero FFI imports, zero `std.Unsafe`, and zero internal Floki workspace dependencies beyond the pinned Blood `abi` package, so downstream repositories can import `pkg/visibility` directly via a `.Git` dependency without pulling in CLI, desktop, or native host adapters.

## Exports

- **ABI records (`abi.blood`, `vec3.blood`):** `@repr(C)` `Vis3dVec3` (12 bytes), `SampleOffset` (8 bytes), `Vis3dCamera` (80 bytes), `Vis3dTriMeta` (8 bytes), `DepthPlane` (16 bytes), and `DepthTag` (32 bytes), deriving `Eq`, `abi.C`, `abi.Metal`, and `abi.Hlsl` (plus `Copy` on records up to 64 bytes), along with `c_header()`, `hlsl_header()`, `metal_header()`, and bit-exact little-endian `to_bytes_le` / `from_bytes_le` codecs.
- **4x MSAA rotated grid (`abi.blood`):** `VIS_MSAA4_OFFSETS` (`(0.375, 0.125)`, `(0.875, 0.375)`, `(0.125, 0.625)`, `(0.625, 0.875)`), sub-sample coordinate helpers, and 4-bit coverage mask helpers shared across all GPU backends and CPU oracles.
- **Analytical perspective `1/z` math (`abi.blood`):** `DepthPlane.from_const_depth`, `DepthPlane.from_plane`, `DepthPlane.from_beam`, `DepthTag.eval_inv_z`, `DepthTag.eval_z`, `DepthTag.passes_sample`, and `DepthTag.gate_msaa4`.
- **Scene builders and CPU oracle (`scene.blood`):** `Vis3dScene` tightly packed `f32x3` triangle streams (`push_tri`, `push_quad`, `push_poly`, `push_box`, `push_ellipsoid`, `push_capsule`), binary upload packers, and a deterministic CPU Moller-Trumbore reference tracer (`trace_ray`, `trace_pixel_msaa4`).
- **GPU entry points (`shaders/coverage.blood`, `shaders/hlsl.blood`, `shaders/metal.blood`):** Assemble the shared coverage library with `hlsl_visibility(true)`, `hlsl_visibility(false)`, `metal_visibility()` or `metal_visibility_rayquery()` before compiling the respective kernel bodies. `HLSL_RAYQUERY_CS65` (`cs_6_5`, entry `floki_vis_rayquery`), `HLSL_FALLBACK_CS51` (`cs_5_1`, entry `floki_vis_fallback`), `MSL_FALLBACK_KERNEL` (Metal 3 compute, entry `floki_vis_fallback`) and `MSL_RAYQUERY_KERNEL` (Metal 3 ray-query visibility source exposed for the generic film GPU session).

## Fitted surfaces

[SurfaceTable](surface.blood) assigns dense slots in unsigned (hi, lo) order. Build the camera-independent scene with parent IDs and bind one contiguous primitive range per chart. Binding rejects duplicate names, gaps, overlaps, mismatched parents and invalid ranges before modifying metadata. Share the table across camera views with identical topology. Record `surfaces.digest()` with each readback.

Only uncut geometric occluders use `solid: true`. Other supports need painted coverage. Give separate folds of one chart disjoint patch ranges. Use `table.tag(id, first, count, role)` for a zero-based absolute triangle range. At byte 16 the tag holds the chart slot. At byte 24 the binding is the first triangle plus one. At byte 28 the upper 28 bits hold the count and the low nibble selects fill (1), detail (2), silhouette (3), seam (4) or transparency (5). A hit witness is the triangle index plus one. Slot and witness zero both mean miss. An analytical depth comparison never accepts a path solely on matching IDs.

## Read four samples per pixel

The [evidence contract](evidence.blood) uses the first 16 words of the [ink upload](../ink/coverage.blood). The host supplies `EVIDENCE_VERSION` (1) separately. Words 0 through 3 select x, y, width and height in pixels. Four zeroes disable per-path masks. Words 4 through 7 give the path count, frame width, frame height and triangle count. The last eight words hold the surface digest in little-endian order.

1. Parse the upload with `Evidence.from_header(words, version)?`. Reserve `layout.word_count()` words before any color history. A bad rectangle or a count beyond the 30-bit address range fails before allocation.
2. Plan a region with `read = layout.readback(area)?`. Allocate `read.lanes()` elements each for depth and slot, then `read.word_count()` evidence words. Only the exact recorded probe includes a path tail. Other strips still return all four lanes. For counts, use `layout.readback(area, false)?` to omit the path tail even when the strip matches the probe.
3. Before copying, check `layout.accepts(rect, depths.len(), slots.len(), words.len())` with the five values from `read.rectangle()`. Keep the frame resident until its fence signals and the copy completes.
4. Call `read.decode(header, move depths, move slots, move words)?` with the 16 words returned at completion. A changed header fails. A matching header alone cannot identify a submission, so the host must retain the association with its fence. Check `samples.table_digest` against the bound table before using its slots.

For a completed full-frame copy in tightly packed little-endian bytes, call `read.decode_le(depths, slots, evidence)?` on the plan retained from that exposure. Both planes need 16 bytes per pixel. The evidence buffer must cover the entire prefix and contain whole words. The reader gathers the requested rows and passes only the selected masks to the same decoder. It ignores retained color. A backend with padded rows must remove the padding first.

Each pixel has four consecutive depths, slots and one-based witnesses in rotated-grid order. Paint and ambiguity use one bit per lane. Read the path mask at `pixel * path_count + path`. Run `blood --frozen test pkg/visibility/evidence_tests.blood pkg/ink/coverage_tests.blood --engine native` to check the packet and transfer rules with independent CPU fixtures. Device copy and synchronization require separate backend tests.

## Ordering covered hits

The ink upload retains the 20-word header, 12-word triangle records and path offsets. The path offsets are followed by one depth line per triangle, then three signed edge equations per triangle. Each line uses six words for three signed 64-bit lower coefficients in low-word-first order and one word for the conservative upper error. The tile directory remains addressed by header word 18.

The three edge equations test the original ray against the triangle in either winding. An interval containing zero admits both incident sides. Opposite certified signs exclude an outside ray. Both hardware candidates and the replay of triangles touching a boundary tile use this test, so rounding in the initial intersection cannot widen an outside edge.

For each original triangle, the packer encloses the plane equation in binary64 with outward rounding. For the unnormalized camera ray through a sample, reciprocal forward depth is affine in the two integer eighth-pixel coordinates. The shared compute and inline ray query code evaluates the line with integer pairs. A direct hit wins only if its lower bound exceeds all competing slots' upper bounds. Coverage, sidedness and clips still decide which triangles participate. Off-support silhouette strokes still use their nearest boundary depth.

The high bit of the depth error word selects eight additional fractional bits for representable lines. After evaluating the exact sample coordinate, the device rounds the lower endpoint down and the upper endpoint up to the common `2^48` scale. Steep lines retain the original scale when the finer coefficients would exceed the signed range. An interval that cannot be represented stays unresolved.

An error word of zero means the plane cannot certify a comparison. Overlapping ranges across different charts, including true coincidences, produce evidence bit 30, no selected slot or witness, a miss depth and no bound paint. Explicitly authored shared seams retain their tie rule. Bit 31 continues to indicate accepted paint. Read the witness from the low 30 bits. The stored floating-point depth remains the measured hit in metres.

## Physical silhouette edges

The paint footprint uses the authored radius and the nearest projected segment. To compare it with another covered hit, the packer projects both world endpoints using the camera basis and bounds reciprocal depth along the projected line. The kernels evaluate that line at the original sample, then clamp the result to the endpoint bounds. A singular line retains the full endpoint range. A packet with paths stores one edge offset per triangle before the tile links. Only triangles supporting opaque silhouettes allocate the 36-word record. All strokes on a triangle share its three 11-word edge records and three vertex keys.

For an actual common edge, mark the owning triangle with `VIS_TRI_SEAM_OWNER << i` and its neighbor with `VIS_TRI_SEAM_MATE << j`. Local indices 0, 1 and 2 select AB, BC and CA. The endpoints must match in world coordinates in either direction. A missing match gives no priority. Marking both sides as owners, marking a single chart twice, or declaring a third incident face on the same segment fails the upload.

An interior silhouette tie requires both strokes to select that declared edge. At a clamped endpoint, two incident triangles can select different edges. They may share priority only at the identical world vertex if every incident declaration agrees on both charts and their roles. An unmatched claim, conflicting junction or undeclared vertex gives no endpoint priority. A third competing chart still blocks acceptance.

## Retaining samples between ink batches

The low two raster control bits still select clear and visibility. Leave the other bits at zero for ordinary resolves. For covered scenes, the upper bits can index a per-operation directory appended to the ink packet. A nonzero entry points to the packed tile origin, column count, row count and row-major triples of destination, source and matte addresses. Addresses refer to words after the witness and probe region of the evidence buffer. Zero disables history. Bit 31 on a destination starts a fresh lifetime. Each tracked pixel stores one active flag and four premultiplied RGBA8 values. Keep source, destination and matte storage distinct, synchronize writes between dispatches, and invalidate the affected tiles on clears, target reuse or external writes.

## Support ranges

When paths are present, each complete group of 16 triangles has four binary32 bounds immediately after the final signed edge equation, before the outline offsets. Word 18 continues to locate the tile directory. The lower corner and upper corner enclose the projection of all member triangles. The shaders expand this rectangle by the brush radius for silhouettes. They skip only complete groups inside a brush's support interval. The final partial group has no bounds. Use matching versions of the ink writer and the visibility reader.

## Winding lookup for covered paths

Build coverage with [Floki ink](../ink/README.md) at the same revision as the visibility shaders. When bit 31 of path word 13 is clear, the low bits address the original edge array. When the bit is set, they address a row directory. Subtract the path's first tile row from the sample tile row and read two adjacent offsets. Those offsets delimit all potential crossings for that strip, including edges already to the left of the sample.

The GPU still checks each original half-open Y interval, interpolates the X intersection and accumulates the signed winding independently for all four samples. The same lookup applies to clip ancestors, masks and transparent layers. A strip boundary can include a redundant edge. It cannot change a sample's winding.

## Offline verification

Run the CPU suite without a GPU or host capabilities:

```sh
blood --frozen test pkg/ink pkg/visibility
```
