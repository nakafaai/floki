# Floki AOV denoise reference

`floki_denoise` is the zero-host-capability (`caps: []`) Pure Blood library for deterministic AOV-guided denoising in the film pipeline. This first slice defines the typed AOV descriptors, pure history identity, and a CPU spatial reference. It has no FFI, file access, wall-clock reads, or GPU dispatch.

## Exports

- **`aov.blood`:** `DenoiseFrame` (width, height, sample count, schema), `DenoiseAov` (linear HDR `color` plus optional `albedo`, `normal`, `depth`, `motion`, `variance`, and `moments`), `DenoiseMoments`, `DenoiseIssueKind`, `DenoiseIssue`, and the bounds `DENOISE_SCHEMA`, `DENOISE_MAX_EXTENT`, `DENOISE_MAX_PIXELS`, `DENOISE_MAX_SAMPLES`, `DENOISE_MAX_COLOR`, `DENOISE_MAX_VARIANCE`, `DENOISE_MAX_DEPTH`, `DENOISE_MAX_MOTION`. `DenoiseFrame.validate`, `DenoiseAov.validate`, and `DenoiseAov.check` reject schema, extent, sample, layout, value, and ambiguous variance issues. `DenoiseFrame.pixel_count`, `moment_variance`, and `DenoiseAov.variance_at` derive per-pixel luminance variance from explicit variance or moments.
- **`history.blood`:** `HistoryKey` with cut, view, epoch, frame, 240 Hz tick, scene digest, light digest, and shutter stratum; `HistoryReset` reasons; `HistoryDecision`; `HISTORY_SHUTTER_STRATA`; `HistoryKey.validate` and `history_decide`. Comparison order is first frame, invalid reprojection (disocclusion-like), cut, view, epoch, scene or light digest, shutter stratum, consecutive frame, and tick advance within one 240 Hz window.
- **`spatial.blood`:** `SpatialConfig`, `SpatialDiagnostics`, `SpatialResult`, `SpatialConfig.validate`, and `spatial_denoise`. The reference runs one to four edge-stopping a-trous passes in f32 with stride `1, 2, 4, 8` and five taps per pass (center plus four axis neighbours).

## Algorithm and provenance

The spatial reference is implemented from scratch in Blood. It follows the public edge-stopping a-trous idea (Dammertz et al., 2010) and variance-guided weighting in the spirit of SVGF (Schied et al., 2017), reusing only the energy-weight concept from the existing `resolve_film` guide in `pkg/render/film_resolve.blood`.

For each filtered pixel, every neighbour tap combines four factors that each lie in `[0, 1]`:

- Luminance: `f = support / (support + distance)` squared, with Rec.709-weighted squared channel difference and `support = variance_gain * (variance_center + variance_neighbour)`.
- Albedo: squared Cauchy weight over the mean squared channel difference divided by `3 * albedo_sigma^2`.
- Normal: squared Cauchy weight over `clamp(1 - dot(normalize(a), normalize(b)), 0, 2) / normal_sigma`.
- Depth: squared Cauchy weight over `|depth_a - depth_b| / max(depth_a, depth_b, 1e-6) / depth_sigma`.

Colour is accumulated around the center as `center + sum(weight * (tap - center)) / (1 + sum(weight))`. Pixels whose variance is zero bypass filtering. Diagnostics report evaluated tap counts, minimum and maximum tap weights, minimum and maximum normalization energy, and the largest absolute change from the input.

## Tolerance

- Constant images are preserved bit-exactly (0 ULP) with zero variance (bypass) and with positive variance (delta accumulation against the center).
- Repeated calls on the same descriptor are bit-identical in colour and diagnostics.
- General filtered output is deterministic f32 with no external oracle or GPU parity tolerance claimed in this slice. Tests check variance reduction and edge stopping on fixed synthetic patterns.

## Example

```blood
let frame = floki_denoise.DenoiseFrame { width: 64, height: 36, samples: 4 }
let aov = floki_denoise.DenoiseAov {
    color: linear_rgb_pixels,
    albedo: .Some(albedo_pixels),
    normal: .Some(normal_pixels),
    depth: .Some(depth_pixels),
    variance: .Some(variance_pixels),
}
let result = floki_denoise.spatial_denoise(frame, aov, floki_denoise.SpatialConfig { passes: 2 })?
```

## Limits

- Spatial only: there is no temporal accumulation, motion reprojection, or history consumption yet. `HistoryKey` and `history_decide` are pure contracts for that next stage.
- `motion` vectors are validated and reserved for temporal reprojection; the spatial reference ignores them.
- No GPU Shader or dispatch is generated here. The Slang/GPU passes and FrameGraph integration belong to C2/E3.
- No albedo demodulation, remodulation, firefly clamp, or YCoCg variance clipping yet.
- Frames are capped at 8192 pixels per side and 16,777,216 pixels total; values must be finite and within the documented bounds.
- Spatial sigmas lie in `[0.0001, 1]` for albedo, `[0.0001, 2]` for normals, and `[0.000001, 1]` for depth; `variance_gain` lies in `[0.125, 64]`.
- No performance is claimed; this is a readable CPU reference, not a production-speed filter.
