# Floki visibility

`floki_visibility` is the canonical, zero-duplication Pure Blood library package for Pass 1 3D GPU per-pixel visibility (Direct3D 12 SM 6.5 DXR 1.1 Inline RayQuery, Direct3D 12 SM 5.1 fallback compute, and Metal 3 fallback compute) and Pass 2 perspective-correct `1/z` visibility gating.

It declares zero host capabilities (`caps: []`), zero FFI imports, zero `std.Unsafe`, and zero internal Floki workspace dependencies beyond the pinned Blood `abi` package, so downstream repositories can import `pkg/visibility` directly via a `.Git` dependency without pulling in CLI, desktop, or native host adapters.

## Exports

- **ABI records (`abi.blood`, `vec3.blood`):** `@repr(C)` `Vis3dVec3` (12 bytes), `SampleOffset` (8 bytes), `Vis3dCamera` (80 bytes), `Vis3dTriMeta` (8 bytes), `DepthPlane` (16 bytes), and `DepthTag` (32 bytes), deriving `Eq`, `abi.C`, `abi.Metal`, and `abi.Hlsl` (plus `Copy` on records up to 64 bytes), along with `c_header()`, `hlsl_header()`, `metal_header()`, and bit-exact little-endian `to_bytes_le` / `from_bytes_le` codecs.
- **4x MSAA rotated grid (`abi.blood`):** `VIS_MSAA4_OFFSETS` (`(0.375, 0.125)`, `(0.875, 0.375)`, `(0.125, 0.625)`, `(0.625, 0.875)`), sub-sample coordinate helpers, and 4-bit coverage mask helpers shared across all GPU backends and CPU oracles.
- **Analytical perspective `1/z` math (`abi.blood`):** `DepthPlane.from_const_depth`, `DepthPlane.from_plane`, `DepthPlane.from_beam`, `DepthTag.eval_inv_z`, `DepthTag.eval_z`, `DepthTag.passes_sample`, and `DepthTag.gate_msaa4`.
- **Scene builders and CPU oracle (`scene.blood`):** `Vis3dScene` tightly packed `f32x3` triangle streams (`push_tri`, `push_quad`, `push_poly`, `push_box`, `push_ellipsoid`, `push_capsule`), binary upload packers, and a deterministic CPU Moller-Trumbore reference tracer (`trace_ray`, `trace_pixel_msaa4`).
- **GPU entry points (`shaders.blood`)** Assemble the shared coverage library with `hlsl_visibility(true)`, `hlsl_visibility(false)` or `metal_visibility()` before compiling the respective kernel bodies. `HLSL_RAYQUERY_CS65` (`cs_6_5`, entry `floki_vis_rayquery`), `HLSL_FALLBACK_CS51` (`cs_5_1`, entry `floki_vis_fallback`), and `MSL_FALLBACK_KERNEL` (Metal 3 compute, entry `floki_vis_fallback`).

## Fitted surfaces

[SurfaceTable](surface.blood) assigns dense slots in unsigned (hi, lo) order. Build the camera-independent scene with parent IDs and bind one contiguous primitive range per chart. Binding rejects duplicate names, gaps, overlaps, mismatched parents and invalid ranges before modifying metadata. Share the table across camera views with identical topology. Record `surfaces.digest()` with each readback.

Only uncut geometric occluders use `solid: true`. Other supports need painted coverage. Give separate folds of one chart disjoint patch ranges. Use `table.tag(id, first, count, role)` for a zero-based absolute triangle range. At byte 16 the tag holds the chart slot. At byte 24 the binding is the first triangle plus one. At byte 28 the upper 28 bits hold the count and the low nibble selects fill (1), detail (2), silhouette (3), seam (4) or transparency (5). A hit witness is the triangle index plus one. Slot and witness zero both mean miss. An analytical depth comparison never accepts a path solely on matching IDs.

## Offline verification

Run the CPU suite without a GPU or host capabilities:

```sh
blood --frozen test pkg/visibility
```
