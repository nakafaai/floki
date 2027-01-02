# Floki visibility

`floki_visibility` is the standalone Pure Blood library for Pass 1 3D GPU per-pixel visibility (D3D12 SM 6.5 DXR 1.1 Inline RayQuery, D3D12 SM 5.1 compute fallback, Metal 3 ray-query and compute fallback) and Pass 2 perspective-correct `1/z` visibility gating.

- **Capabilities (`package.blood`):** `caps: []` (zero host capabilities, zero FFI, zero `std.Unsafe`).
- **Dependencies:** `abi` (`.Blood`) only (zero internal Floki workspace dependencies, so downstream repos can pin `pkg/visibility` via `.Git`).
- **Backend guides:** [DXR inline ray queries](../../docs/dxr-query.md), [Vulkan inline ray queries](../../docs/vulkan-query.md), [Metal inline ray queries](../../docs/metal-query.md), [Floki ink](../ink/README.md).

## Module map

| Module | Purpose |
| --- | --- |
| [`abi.blood`](abi.blood), [`vec3.blood`](vec3.blood) | `@repr(C)` `Vis3dVec3` (12 B), `SampleOffset` (8 B), `Vis3dCamera` (80 B), `Vis3dTriMeta` (8 B), `DepthPlane` (16 B), `DepthTag` (32 B); C/HLSL/Metal headers, LE codecs, 4x rotated-grid `VIS_MSAA4_OFFSETS`, analytical `1/z` gating |
| [`scene.blood`](scene.blood) | `Vis3dScene` tightly packed `f32x3` triangle streams (`push_tri`, `push_quad`, `push_poly`, `push_box`, `push_ellipsoid`, `push_capsule`), binary packers, CPU Moller-Trumbore reference (`trace_ray`, `trace_pixel_msaa4`) |
| [`surface.blood`](surface.blood) | `SurfaceTable` deterministic chart slot assignment, primitive range binding, `table.tag(id, first, count, role)`, digest verification |
| [`evidence.blood`](evidence.blood) | 16-word ink header parsing (`Evidence.from_header`), readback planning (`readback`), and 4-lane evidence decoding (`decode`, `decode_le`) |
| [`shaders/coverage.blood`](shaders/coverage.blood), [`shaders/hlsl.blood`](shaders/hlsl.blood), [`shaders/metal.blood`](shaders/metal.blood) | Shared coverage assemblers (`hlsl_visibility(ray)`, `metal_visibility()`, `metal_visibility_rayquery()`) and kernels (`floki_vis_rayquery`, `floki_vis_fallback`) |

## Fitted surfaces and coverage contracts

- **`SurfaceTable` ([`surface.blood`](surface.blood)):** Assigns dense slots in unsigned `(hi, lo)` order and binds one contiguous primitive range per chart (rejecting duplicates, gaps, overlaps, or mismatched parents before mutation). Set `solid: true` only for uncut geometric occluders; give separate folds of one chart disjoint patch ranges. `table.tag` packs chart slot (byte 16), 1-based first triangle (byte 24), and count + role nibble (`1` fill, `2` detail, `3` silhouette, `4` seam, `5` transparency at byte 28). Slot/witness `0` means miss; depth gating never accepts solely on matching IDs.
- **Exact depth ordering and edge intervals:** The [ink upload](../ink/coverage.blood) appends one outward-rounded 7-word reciprocal-depth line and three signed edge equations per triangle. Both hardware ray query and boundary-tile replay test the exact ray against the three signed edge equations so intersection rounding never widens an edge. A direct hit wins only if its lower `1/z` bound strictly exceeds every competing chart's upper bound; overlapping ranges across distinct charts set evidence bit 30 (ambiguity), emit a miss depth, and suppress bound paint (bit 31 indicates accepted paint; low 30 bits store 1-based witness).
- **Physical silhouette edges and shared seams:** Triangles supporting opaque silhouettes allocate a 36-word edge record bounding `1/z` along each projected edge. Declare shared seams with `VIS_TRI_SEAM_OWNER << i` and `VIS_TRI_SEAM_MATE << j` (`0..2` for `AB`, `BC`, `CA`) on matching world endpoints (double owners, duplicate chart claims, or third faces fail upload). Interior and endpoint ties require unanimous incident seam declarations; a third competing chart still blocks acceptance.
- **Support ranges and winding row directory:** Complete 16-triangle groups store four `f32` projected bounds expanded by brush radius for group skipping. When bit 31 of path word 13 is set, low bits address a tile-row edge directory rather than the raw edge array; GPUs still evaluate exact half-open Y crossings for all four MSAA samples across clips, masks, and transparent layers. Keep `floki_ink` and `floki_visibility` at the same revision.

## Read four samples per pixel

[`evidence.blood`](evidence.blood) parses the first 16 words of the [ink upload](../ink/coverage.blood) with `EVIDENCE_VERSION` (`1`): words `0..3` probe rect (`x, y, w, h`; all zero disables per-path masks), words `4..7` path/width/height/triangle counts, words `8..15` little-endian surface digest.

1. Call `Evidence.from_header(words, version)?` and reserve `layout.word_count()` words before any color history (rejects invalid rects or counts beyond 30-bit addressing before allocation).
2. Plan a region with `read = layout.readback(area)?` (or `layout.readback(area, false)?` to omit path masks even on an exact probe match) and allocate `read.lanes()` depths/slots plus `read.word_count()` evidence words.
3. Verify `layout.accepts(rect, depths.len(), slots.len(), words.len())` before copying; keep buffers resident until the submission fence completes.
4. Call `read.decode(header, move depths, move slots, move words)?` (or `read.decode_le(depths, slots, evidence)?` for tightly packed unpadded full-frame LE bytes) and verify `samples.table_digest` against the bound `SurfaceTable`.

Each pixel stores four consecutive rotated-grid depths, slots, and 1-based witnesses; path masks index at `pixel * path_count + path`.

## Retaining samples between ink batches

Leave upper raster control bits zero for ordinary resolves (bits 0..1 select clear and visibility). For covered scenes, upper bits index a per-operation directory appended to the ink packet storing tile origin, dimensions, and row-major `(destination, source, matte)` word addresses placed after the witness/probe region in the evidence buffer (`0` disables history; bit 31 on destination starts a fresh lifetime). Each tracked pixel holds an active flag plus four premultiplied RGBA8 values. Keep source, destination, and matte regions disjoint, synchronize writes between dispatches, and invalidate affected tiles on clears, reuse, or external writes.

## Offline verification

Run the CPU visibility and ink coverage suites without a GPU or host capabilities:

```sh
blood --frozen test pkg/ink pkg/visibility
blood --frozen test pkg/visibility/evidence_tests.blood pkg/ink/coverage_tests.blood --engine native
```
