# Floki AOV denoise reference

`floki_denoise` is Floki's zero-host-capability (`caps: []`) Pure Blood library for deterministic AOV-guided denoising. Its [manifest](package.blood) depends only on `floki_core` and `floki_math`, with zero FFI, file I/O, wall-clock reads, or GPU dispatch ([source-boundary.md](../../docs/source-boundary.md)).

All three denoiser paths unify on `floki_denoise`: [`denoise_aov_from_f32_planes`](aov.blood) adapts flat `[f32]` film-path planes into validated `DenoiseAov`, [`CanonicalFilmPathDenoise`](../gpu/film_path/denoise.blood) wraps `resolve_denoise`, [`DenoiseDevicePlan.from_gpu_plan`](../gpu/denoise/device.blood) runs `DenoiseGpuPlan` using canonical `floki_denoise` constants, and [`build_denoise_framegraph`](../render/denoise/graph.blood) derives its FrameGraph constants directly here.

## Module map

| Modules | Responsibility |
| --- | --- |
| [`aov.blood`](aov.blood), [`history.blood`](history.blood) | `DenoiseFrame`/`DenoiseAov`/`DenoiseMoments` bounds (`<= 8192`/axis, `<= 16,777,216` px, `<= 65,536` spp), `denoise_aov_from_f32_planes`, variance lookup, and `HistoryKey`/`history_decide` (cuts, epochs, digests, `16` strata, 240 Hz ticks) |
| [`spatial.blood`](spatial.blood), [`temporal.blood`](temporal.blood), [`resolve.blood`](resolve.blood) | Edge-stopping a-trous `spatial_denoise` (1-4 passes), `temporal_accumulate` (reprojection, guide checks, firefly + 3x3 YCoCg clip), `resolve_denoise` + SHA-256 `resolve_digest`, and `svgf_resolve` (`SVGF_PASSES = 5`) |
| [`lobe_guides.blood`](lobe_guides.blood), [`reprojection.blood`](reprojection.blood) | `HitPoint` (`reflection_hit`, `refraction_hit`, f64 `motion`), `SvgfInput`/`SvgfHistory` checks, per-corner bilinear `svgf_temporal` |
| [`gpu/format.blood`](gpu/format.blood), [`gpu/records.blood`](gpu/records.blood) | `8x8x1` dispatch geometry (`gpu_groups`), header/record strides, flag masks, little-endian encoders |
| [`gpu/plan.blood`](gpu/plan.blood), [`gpu/svgf_plan.blood`](gpu/svgf_plan.blood), [`gpu/decode.blood`](gpu/decode.blood) | Offline GPU plans (`gpu_denoise_plan`, `svgf_plan`) and verified readback decoders (`DenoiseGpuPlan.decode`, `SvgfPlan.decode`) |
| [`gpu/shader.blood`](gpu/shader.blood), `spatial_shader.blood`, `temporal_shader.blood`, [`gpu/artifact.blood`](gpu/artifact.blood) | HLSL/Slang compute emission (`gpu_denoise_source`, `svgf_source`, `gpu_denoise_compile_args`) and DXC 1.10.2611.19 DXIL pin checks (`inspect_gpu_denoise_dxil`) |

## Single-color resolve contract

Implemented from scratch in Blood following edge-stopping a-trous filtering (Dammertz et al., 2010) and variance-clipped temporal accumulation (Salvi; SVGF, Schied et al., 2017), sharing only the energy-weight concept from [`film_resolve.blood`](../render/film_resolve.blood) and the YCoCg clip / previous-minus-current motion convention from [`tsr.blood`](../render/tsr.blood).

- **Temporal (`temporal_accumulate`):** Validates frame, AOVs, optional `object_id`, and `TemporalHistory` without mutation; reprojects `(x + motion.x, y + motion.y)` via delta-form bilinear color/moments and nearest half-up guides, checking bounds, depth, normal, object ID, and `history_decide`. Accepted pixels run Rec.709 firefly clamping, 3x3 clamped-border YCoCg variance clipping widened by `aov.variance_at`, and delta-form f32 blending capped at `max_history_samples`.
- **Spatial (`spatial_denoise`):** Runs 1-4 axis-cross a-trous passes (`stride = 1, 2, 4, 8`) weighting luminance/variance, albedo, normal, and depth; zero-variance pixels bypass filtering.
- **Resolve (`resolve_denoise`):** Validates both nested configs even when disabled. Disabling temporal returns an empty reset history (`key = .None`); disabling spatial preserves temporal output bit-identically. `resolve_digest` hashes `floki.denoise.resolve.v1`, frame, spatial flag, key, and `f32` RGB via `std.crypto.Sha256` ([`channels.blood`](../audio/channels.blood); drift detector only, `std.crypto` is unaudited per [`docs/limits.md`](../../docs/limits.md)). Validation errors return `floki_core.FlokiError` with `denoise.*` fields.

## SVGF for mirrors and glass

Use [`svgf_resolve`](resolve.blood) with a [`SvgfInput`](lobe_guides.blood) holding row-major `LobeSample` planes (demodulated RGB + luminance moments), unfiltered emission, `DenoiseFrame`, and `HistoryKey`:

| Plane | Guide and motion | Modulation |
| --- | --- | --- |
| Diffuse | Primary hit, depth, shading normal, surface motion | Diffuse albedo |
| Reflection | Virtual reflected point, reflected length, hit normal, reflected motion, GGX alpha | Specular environment BRDF |
| Transmission | Apparent refracted point, transmitted length, hit normal, refracted motion, alpha, IOR | Transmission tint |

Compute secondary hits via `reflection_hit`/`refraction_hit` (or renderer-solved `HitPoint`) and `HitPoint.motion` in f64; never substitute primary motion for missing secondary motion. [`svgf_temporal`](reprojection.blood) validates bilinear corners independently (`>= 25%` support; caps at 64 diffuse, `4 + floor(60 * alpha)` secondary) and bounds history on the 3x3 same-path neighborhood. [`spatial.blood`](spatial.blood) runs five binomial wavelet passes (strides `1, 2, 4, 8, 16`), bypassing zero variance and secondary `alpha < 0.03`. Output composites `albedo * diffuse + environment_brdf * reflection + tint * transmission + emission` (`<= 4 * DENOISE_MAX_COLOR`).

## Offline GPU contract

`gpu_denoise_source`/`svgf_source` emit HLSL and Slang (`8x8x1` groups) paired with host-validated plans and decoders:

- **Single-color GPU:** `flokiDenoiseTemporal`, `flokiDenoiseSpatial`, `flokiDenoiseResolve` (192 B header, 128 B AOV, 96 B history, 16 B color). [`gpu/artifact.blood`](gpu/artifact.blood) pins DXC 1.10.2611.19 (`-T cs_6_6 -O3 -WX -Gis`, DXV-validated, two byte-identical builds) DXIL digests against the HLSL BLAKE3 digest; no binaries are committed.
- **SVGF GPU:** `flokiSvgfTemporal`, `flokiSvgfSpatial`, `flokiSvgfResolve` over three Z planes (resolve uses one; 32 B `b0` header, 112 B AOV, 80 B history, 16 B scratch/composite) with write-to-read barriers. For offline Metal translation, compile each Slang entry separately (`-stage compute -fp-mode precise -target metal`) into its own library; no native MSL dialect exists.

## Example

```blood
let frame = floki_denoise.DenoiseFrame { width: 64, height: 36, samples: 4 }
let input = floki_denoise.TemporalInput {
    frame, aov: linear_aov, key: history_key, object_id: .Some(object_ids),
}
let resolved = floki_denoise.resolve_denoise(input, previous_history, floki_denoise.ResolveConfig {})?
```

## Tolerance and limits

- **Accuracy:** Constant images and integer translations keep 0 ULP bit-equality; fractional translations match f64 within `1e-5` (f32); identical inputs are bit-identical across color, history, diagnostics, and digest. Tests verify `>= 4x` SVGF variance reduction (`alpha = 0.45`), exact step preservation (`alpha = 0.01`), and `> 70%` MSE / `> 50%` variance reduction over 12 frames.
- **Limits:** Hardware parity and renderer integration require separate device evidence (no CPU speed target claimed). Single-color denoise omits albedo demodulation, specular guides, jitter, and motion dilation, checks nearest-pixel guides, and passes current variance/moments to spatial filtering. Config ranges: `depth_tolerance`/`depth_sigma` `[1e-6, 1]`, `normal_dot_threshold` `[0, 1]`, `variance_gamma` `[0.25, 4]`, `firefly_luminance` `[0.001, DENOISE_MAX_COLOR]`, `albedo_sigma` `[1e-4, 1]`, `normal_sigma` `[1e-4, 2]`, `variance_gain` `[0.125, 64]`.

## Verification

```sh
blood --frozen test pkg/denoise --engine native
```

Covers [`denoise_tests.blood`](denoise_tests.blood), [`temporal_tests.blood`](temporal_tests.blood), [`resolve_tests.blood`](resolve_tests.blood), [`svgf_tests.blood`](svgf_tests.blood), [`gpu_plan_tests.blood`](gpu_plan_tests.blood), [`gpu_readback_tests.blood`](gpu_readback_tests.blood), and [`gpu_shader_tests.blood`](gpu_shader_tests.blood).
