# Floki AOV denoise reference

`floki_denoise` is the zero-host-capability (`caps: []`) Pure Blood library for deterministic AOV-guided denoising in the film pipeline. It defines typed AOV descriptors, pure history identity, a CPU spatial reference, a CPU temporal accumulation reference and a combined resolve reference. It has no FFI, file access, wall-clock reads, or GPU dispatch.

## SVGF-v2 for mirrors and glass

Use [`svgf_resolve`](resolve.blood) when the renderer can supply separate light paths. The original single-color API and its compiled artifact identities remain available. Neither API dispatches a device or traces scene geometry.

### Prepare three planes

Build a [`SvgfInput`](lobe_guides.blood) with one row-major `LobeSample` per pixel in each plane, an unfiltered RGB emission plane, a `DenoiseFrame` and a `HistoryKey`. Store linear demodulated RGB and its luminance moments (mean and mean square) before applying the RGB modulation. Use zero radiance, moments and modulation for an inactive path, with valid guides and absent motion.

| Plane | Guide and motion | Modulation |
| --- | --- | --- |
| Diffuse | Primary hit, depth, shading normal and surface motion | Diffuse albedo |
| Reflection | Virtual reflected point, reflected segment length, reflected hit normal, reflected motion and GGX alpha | Specular environment BRDF |
| Transmission | Apparent refracted point, transmitted segment length, transmitted hit normal, refracted motion, alpha and IOR | Transmission tint |

Use a shared local world origin, a stable primary `surface_id` and the path's `object_id`. Positions and distances use scene units. Normals must be finite and nonzero. Alpha and modulation channels are in [0, 1]. IOR must be positive and finite. The same color and moment bounds apply as for `DenoiseAov`.

For each frame, supply the solved interface point, local normal and corresponding secondary target to `reflection_hit` or `refraction_hit`. Reflection mirrors the target in the tangent plane. A curved receiver requires a fresh point and normal at each glint. Refraction inverts Snell's law for one interface with an observer-facing normal and the transmitted-to-incident index ratio. An impossible path fails validation. For multi-interface paths, supply the renderer's solved apparent `HitPoint` and path length directly.

Call `current.motion(previous, frame, view_projection, previous_view_projection, footprint)` on the two corresponding hits. The helper projects in f64 before converting previous minus current displacement to pixels. The footprint is the previous hit's world-space distance per pixel. Supply `.None` if correspondence is unknown. A stationary mirror can have large nonzero reflected motion. Never substitute its primary motion for missing secondary motion.

### Reproject, filter and composite

Pass `.None` for the first frame and `.Some(result.history)` for the next. [`svgf_temporal`](reprojection.blood) applies the existing history key rules, then validates each bilinear corner independently against receiver, hit identity, predicted previous depth and position, normal, alpha and transmission IOR. It renormalizes valid corners with at least 25% combined support. Sharp paths have smaller depth, angle and parallax tolerances. The effective count caps at 64 for diffuse and `4 + floor(60 * alpha)` for secondary paths.

The 3 by 3 same-path neighborhood bounds history independently per RGB channel using two standard deviations, a luminance variance floor and the center sample. Isolated noisy fireflies require disagreement with valid history and at least three neighbors. Sharp secondary paths bypass this current-sample suppression. History retains the temporal estimates and their own moments before spatial filtering.

The [wavelet filter](spatial.blood) runs five normalized binomial passes at strides 1, 2, 4, 8 and 16. It propagates variance with squared normalized weights. Depth, normal, luminance, roughness and IOR differences reduce cross-edge weights. A secondary path with alpha below 0.03 bypasses filtering. Wider lobes admit larger strides. Zero variance also bypasses the filter, so single-sample callers need a variance estimate in the second moment to filter a first frame.

The final linear RGB is `albedo * diffuse + environment_brdf * reflection + tint * transmission + emission`. The bound is four times `DENOISE_MAX_COLOR`. The caller owns the material's energy partition. No exposure or tone mapping is applied.

### GPU contract

[`svgf_plan`](gpu/svgf_plan.blood) validates the same inputs and encodes the history decision on the host. [`svgf_source`](gpu/shader.blood) emits HLSL or Slang. Use `stage.svgf_entry()` with `gpu_denoise_compile_args`. The temporal and spatial grids have three z planes in diffuse, reflection, transmission order. Resolve has one. All groups are 8 by 8 by 1. Bind the 32-byte header at b0 and insert a write-to-read dependency between dispatches.

| Entry | Reads | Writes |
| --- | --- | --- |
| `flokiSvgfTemporal` | t1 AOV, t2 previous history | u4 A, u5 next history |
| `flokiSvgfSpatial` | t1 AOV, t3 current scratch | u4 opposite scratch, alternating A and B |
| `flokiSvgfResolve` | t1 AOV, t3 B, t6 emission | u4 composite |

The [little-endian records](gpu/records.blood) use 112 bytes per lobe for AOVs, 80 for history and 16 for RGB plus variance scratch. Emission and composite use 16 bytes per pixel. `SvgfPlan.decode` accepts separate composite and temporal readbacks, checks the uploaded guides and returns a `SvgfResult`. Keep the origin close enough for f32 guides to resolve subpixel differences.

For offline Metal compilation, translate each Slang entry separately with `-stage compute -fp-mode precise -target metal` and build a separate library per entry. Slang can emit shared helper symbols that collide if separately translated objects are linked together. The package has no native MSL dialect. Offline compilation and ABI checks do not establish device parity or renderer integration.

### Regression fixtures

Run `blood --frozen test pkg/denoise --engine native`. The [SVGF tests](svgf_tests.blood) move a four-pixel emissive stripe four pixels per frame across eight frames on a uniform secondary plane. They measure residual energy in the previous stripe divided by its original energy, check exact lit and dark values, and require accepted history on the moving target. Controls use a stationary running average and the same filter with primary motion. A seeded 32 by 32 noisy plate checks at least fourfold variance reduction at alpha 0.45, alongside an exact step edge at alpha 0.01.

## Single-color exports

- **`aov.blood`:** `DenoiseFrame` (width, height, sample count, schema), `DenoiseAov` (linear HDR `color` plus optional `albedo`, `normal`, `depth`, `motion`, `variance`, and `moments`), `denoise_aov_from_f32_planes` (converts flat `[f32]` guide planes from GPU film-path readbacks into validated `DenoiseAov`), `DenoiseMoments`, `DenoiseIssueKind`, `DenoiseIssue`, and the bounds `DENOISE_SCHEMA`, `DENOISE_MAX_EXTENT`, `DENOISE_MAX_PIXELS`, `DENOISE_MAX_SAMPLES`, `DENOISE_MAX_COLOR`, `DENOISE_MAX_VARIANCE`, `DENOISE_MAX_DEPTH`, `DENOISE_MAX_MOTION`. `DenoiseFrame.validate`, `DenoiseAov.validate`, and `DenoiseAov.check` reject schema, extent, sample, layout, value, and ambiguous variance issues. `DenoiseFrame.pixel_count`, `moment_variance`, and `DenoiseAov.variance_at` derive per-pixel luminance variance from explicit variance or moments.
- **`history.blood`:** `HistoryKey` with cut, view, epoch, frame, 240 Hz tick, scene digest, light digest, and shutter stratum; `HistoryReset` reasons (`Keep` marks an accepted continuation); `HistoryDecision`; `HISTORY_SHUTTER_STRATA`; `HistoryKey.validate` and `history_decide`. Comparison order is first frame, invalid reprojection (disocclusion-like), cut, view, epoch, scene or light digest, shutter stratum, consecutive frame, and tick advance within one 240 Hz window.
- **`spatial.blood`:** `SpatialConfig`, `SpatialDiagnostics`, `SpatialResult`, `SpatialConfig.validate`, and `spatial_denoise`. The reference runs one to four edge-stopping a-trous passes in f32 with stride `1, 2, 4, 8` and five taps per pass (center plus four axis neighbours).
- **`temporal.blood`:** `TemporalConfig` (`depth_tolerance`, `normal_dot_threshold`, `variance_gamma`, `firefly_luminance`, `max_history_samples`), `TemporalDiagnostics`, `TemporalHistory`, `TemporalInput`, `TemporalResult`, `TemporalConfig.validate`, `TemporalHistory.empty`, `TemporalHistory.validate`, `TemporalInput.check`, and `temporal_accumulate`. History state carries the previous accumulated `color`, previous `current_color`, luminance `moments`, effective `samples`, `key` (including frame and tick), `frame`, and optional previous `depth`, `normal`, and `object_id` guides. Diagnostics count `pixels`, `reprojected_pixels`, `accumulated_pixels`, `reset_pixels`, `first_frame_pixels`, `disoccluded_pixels`, `identity_reset_pixels`, `motion_rejected`, `depth_rejected`, `normal_rejected`, `object_rejected`, `variance_clamped_pixels`, `firefly_clamped_pixels`, minimum and maximum history weight, and the largest absolute change from the input color.
- **`gpu/artifact.blood`:** reviewed DXC 1.10.2611.19 DXIL identities for the `.Hlsl` translation unit compiled with `gpu_denoise_compile_args(.Hlsl, ...)` flags `-T cs_6_6 -O3 -WX -Gis`. `DenoiseGpuStage.artifact_bytes` and `DenoiseGpuStage.artifact_digest` report the pinned lengths and BLAKE3 digests: temporal 12,980 bytes, spatial 8,208 bytes, resolve 7,440 bytes. `inspect_gpu_denoise_dxil(stage, dxil)` admits only the exact reviewed DXIL bytes when the emitted HLSL source digest still matches the pin, returning `DenoiseGpuArtifact`.
- **`resolve.blood`:** `ResolveConfig` (`temporal`, `spatial`, `temporal_enabled`, `spatial_enabled`), `ResolveResult` (`frame`, `color`, `history`, `temporal`, `spatial`, `digest`), `ResolveConfig.validate`, and `resolve_denoise`. The resolve runs temporal accumulation when `temporal_enabled` is true and then, when `spatial_enabled` is true, the existing spatial reference on the stage output using the input AOV guides. Disabling temporal copies the input color, bypasses history, and returns an empty reset history with `key = .None`; disabling spatial yields bit-identical temporal output and zero spatial diagnostics. The returned history stores the final color for the next frame, and `digest` is a SHA-256 `[u8; 32]` of the output identity and pixels.

All config, state, input, and AOV validation errors are typed `floki_core.FlokiError` values with stable field names such as `denoise.temporal.depth_tolerance`, `denoise.history.color.layout`, `denoise.object.layout`, and `denoise.history.frame`.

## Algorithm and provenance

The CPU reference is implemented from scratch in Blood. The spatial reference follows the public edge-stopping a-trous idea (Dammertz et al., 2010) and variance-guided weighting in the spirit of SVGF (Schied et al., 2017), reusing only the energy-weight concept from the existing `resolve_film` guide in `pkg/render/film_resolve.blood`. The temporal reference uses the public ideas of temporal reprojection with guide rejection and variance-clipped history (Salvi; SVGF, Schied et al., 2017), and reuses only the YCoCg and variance-clipping concept from `pkg/render/tsr.blood`; the implementation, sampling, diagnostics, and state are new.

### Spatial reference

For each filtered pixel, every neighbour tap combines four factors that each lie in `[0, 1]`:

- Luminance: `f = support / (support + distance)` squared, with Rec.709-weighted squared channel difference and `support = variance_gain * (variance_center + variance_neighbour)`.
- Albedo: squared Cauchy weight over the mean squared channel difference divided by `3 * albedo_sigma^2`.
- Normal: squared Cauchy weight over `clamp(1 - dot(normalize(a), normalize(b)), 0, 2) / normal_sigma`.
- Depth: squared Cauchy weight over `|depth_a - depth_b| / max(depth_a, depth_b, 1e-6) / depth_sigma`.

Colour is accumulated around the center as `center + sum(weight * (tap - center)) / (1 + sum(weight))`. Pixels whose variance is zero bypass filtering. Diagnostics report evaluated tap counts, minimum and maximum tap weights, minimum and maximum normalization energy, and the largest absolute change from the input.

### Temporal reference

`temporal_accumulate(input, history, config)` validates the config, the `TemporalInput` (key, AOV layout and values, object identifier layout), and any supplied history (frame equality, buffer layouts, finite bounded values, sample counts, moments, key). Inputs and history are read without mutation. Missing history, `TemporalHistory.empty(frame)`, or a state with `key = .None` is a first frame.

Reprojection is per pixel. `aov.motion` gives the previous minus current displacement in pixels (the same sign convention as `tsr.blood`); absent motion is zero displacement. The previous continuous pixel index is `(x + motion.x, y + motion.y)` in pixel-center coordinates. Coordinates outside `[0, width - 1] x [0, height - 1]` are rejected as motion out of bounds. For in-bounds coordinates:

- History color and moments use deterministic bilinear interpolation in delta form: first interpolate along x with `a + tx * (b - a)`, then along y. Integer translation has `tx = ty = 0` and is exact; constant neighborhoods are exact under any fractional translation.
- History sample count, depth, normal, and object identifier use the nearest previous pixel rounded half up (`floor(coordinate + 0.5)`).

Validity checks run in this order and stop at the first failure: bounds, relative depth tolerance (`|current - previous| <= depth_tolerance * max(current, previous, 1e-6)` when both frames carry depth), normalized normal dot threshold (`dot >= normal_dot_threshold` when both frames carry normals), and object identifier equality (when both frames carry `object_id`). A guide present on only one side is skipped. `history_decide(previous.key, current.key, valid)` then applies the existing identity rules: first frame, disocclusion, cut, view, epoch, scene or light digest, shutter stratum, consecutive frame, and a tick advance of 1 through 240 within one 240 Hz window.

Accepted pixels are processed as follows:

1. Firefly clamp: if Rec.709 luminance exceeds `firefly_luminance`, all channels are scaled uniformly in f64 to that luminance before accumulation, preserving hue. Reset and first-frame pixels return this clamped current color.
2. Variance clipping: convert the firefly-clamped current 3x3 neighborhood (borders clamp to edge pixels, always 9 samples) to YCoCg in f64, compute per-channel mean and standard deviation, and widen the luma sigma to `max(neighborhood_sigma_y, sqrt(current_guide_variance))` using `aov.variance_at` (explicit variance or moments). The clip box is `mean +/- variance_gamma * sigma` per channel. If the reprojected history YCoCg lies inside the box, the original RGB is kept bit-exactly; otherwise it is clamped in YCoCg, converted back to RGB, and clamped to `[0, DENOISE_MAX_COLOR]`.
3. Blend: in f32, `output = current + weight * (history_clipped - current)` with `weight = previous_samples / (previous_samples + current_samples)` using effective counts capped at `max_history_samples`. The delta form preserves constants bit-exactly. The updated sample count is `min(previous_samples + current_samples, max_history_samples)`.
4. Moments: current luminance moments come from `aov.moments`, or from the clamped color's luminance and `aov.variance` with `second = mean^2 + variance * max(frame.samples - 1, 1)`, capped at `DENOISE_MAX_VARIANCE`. Accepted moments are the history-weight blend of reprojected history moments and current moments; reset pixels take current moments.

Each pixel is classified exactly once: first frame, validity disocclusion (partitioned by motion, depth, normal, and object counters), identity reset, or accumulated. `reprojected_pixels` counts pixels with valid bounds and guides, equal to `accumulated_pixels + identity_reset_pixels`; `first_frame_pixels + disoccluded_pixels + reprojected_pixels = pixels`. `variance_clamped_pixels` counts accepted pixels whose reprojected history lay outside the clip box, `firefly_clamped_pixels` counts pixels clamped by luminance, and `max_abs_change` is the largest channel change from the raw input color.

### Resolve reference

`resolve_denoise(input, history, config)` validates `ResolveConfig` (temporal and spatial configs are always validated, even when a stage is disabled), runs `temporal_accumulate` when `temporal_enabled` is true, and optionally runs `spatial_denoise` with `config.spatial`:

- With `temporal_enabled = false`, the temporal stage is skipped, the input AOV and key still validate, the stage color is the input color, `temporal` diagnostics report only `pixels`, and the returned history is an empty reset state (`TemporalHistory.empty`) with `key = .None` and `history.color` set to the final color. Any supplied previous history is ignored and not mutated.
- With `temporal_enabled = true`, temporal accumulation runs exactly as described above; a missing history, `TemporalHistory.empty(frame)`, or a reset key such as a new cut starts a first frame, and per-pixel identity resets are reported by `history_decide` through the temporal diagnostics.
- With `spatial_enabled = false`, the final color is bit-identical to the stage input (the temporal color when temporal is enabled, or the input color when disabled), `spatial` diagnostics are zero, and `history.color` is the final color.
- With `spatial_enabled = true`, the spatial stage receives the stage input color, the input AOV `albedo`, `normal`, `depth`, `variance`, and `moments` guides, and the configured passes. Its output is the final color and becomes `history.color` for the next frame. Temporal moments, sample counts, key, and guides are kept from the temporal step when it ran.

The digest is SHA-256 using the same streaming `std.crypto.Sha256` pattern as `pkg/audio/channels.blood`. The hashed byte stream is the ASCII tag `floki.denoise.resolve.v1`, little-endian `u32` frame width, height, samples, and schema, a `u32` spatial-enabled flag, the new history key (`u32` presence, `u64` cut, `u32` view, `u64` epoch, `u64` frame, `u64` tick, `u64` scene digest, `u64` light digest, `u32` shutter stratum; presence is `0` when temporal is disabled), then the raw IEEE-754 `f32` bits of every final RGB channel in row-major order. `std.crypto` is unaudited as noted in `docs/limits.md`; the digest is a drift detector, not an adversarial security claim.

## GPU contracts and compiled artifacts

The `gpu` folder defines the offline GPU contract beside the CPU reference. `gpu/shader.blood` emits one compute translation unit from Blood through `gpu_denoise_source(.Hlsl)` or `gpu_denoise_source(.Slang)` with shared ABI records and three entry points (`flokiDenoiseTemporal`, `flokiDenoiseSpatial`, `flokiDenoiseResolve`); `gpu_denoise_digest` returns the BLAKE3 hex digest of the selected dialect and `gpu_denoise_compile_args` returns deterministic compiler arguments for `.Hlsl`, `.Dxil` and `.Spirv` targets. `gpu/format.blood` holds packet sizes, entry names, flag bits and group rounding; `gpu/plan.blood` builds `DenoiseGpuPlan` buffers, dispatches and readbacks from `gpu_denoise_plan(input, history, config)` using the same validation order and flag rules as `resolve_denoise`; `gpu/decode.blood` decodes readback bytes through `DenoiseGpuPlan.decode` into `DenoiseGpuOutput` with the same color, history and digest contract. `pkg/render/denoise/graph.blood` builds the three-pass denoise chain with `build_denoise_framegraph` and `DenoiseFrameGraph.compile`.

`gpu/artifact.blood` pins the reviewed Windows x64 DXC 1.10.2611.19 DXIL outputs for the three HLSL entry points: 12,980 bytes temporal, 8,208 bytes spatial and 7,440 bytes resolve, plus the shared emitted HLSL source digest `d89495d170118ba3065f7552aeff2fcabd33051bfacb032c5575f1d46988b189`. Two fresh builds were byte-identical and each DXIL passed DXV validation. The compiler binaries and artifact payloads are not committed; only digests and byte counts are pinned. Refresh the source digest, byte counts and digests together only after repeating the two fresh builds and DXV validation.

## Tolerance

- Constant images are preserved bit-exactly (0 ULP) through spatial filtering, temporal first frames, temporal accumulation with constant history, and the combined resolve, with zero or positive variance guides and zero or fractional motion.
- Integer translation reprojection with matching valid guides and zero variance-clip change is bit-exact; the blend delta form reproduces the current frame bit-exactly when history equals current.
- Fractional translation tests check the delta-form bilinear and sample-count blend against the documented formula within `1e-5` in f32.
- Variance clipping, firefly luminance scaling, and test expectations use exact documented f64 statistics converted to f32; tests use `1e-4` to `1e-5` tolerances on scaled or blended gray values and bit equality where the math is exact.
- Repeated `temporal_accumulate` and `resolve_denoise` calls on identical inputs are bit-identical in color, state, diagnostics, and digest. The tests assert bit equality of all f32 fields and equality of the full digest.
- General filtered output is deterministic f32 with no external denoiser oracle or GPU parity tolerance claimed in this slice. Tests check variance reduction, edge stopping, reset counts, clamping, and state invariants on fixed synthetic patterns. A deterministic 12-frame 16x16 noisy sequence with static motion checks that final mean squared error against the constant base falls below 30 percent of the mean single-frame error and final luminance variance falls below 50 percent of the single-frame variance, with the effective sample count reaching 12.

## Example

```blood
let frame = floki_denoise.DenoiseFrame { width: 64, height: 36, samples: 4 }
let aov = floki_denoise.DenoiseAov {
    color: linear_rgb_pixels,
    albedo: .Some(albedo_pixels),
    normal: .Some(normal_pixels),
    depth: .Some(depth_pixels),
    motion: .Some(motion_pixels),
    variance: .Some(variance_pixels),
}
let key = floki_denoise.HistoryKey {
    cut: shot_cut, view: view_index, epoch: camera_epoch, frame: film_frame, tick: sim_tick,
    scene_digest: scene_digest, light_digest: light_digest, shutter_stratum: shutter_stratum,
}
let input = floki_denoise.TemporalInput { frame: frame, aov: aov, key: key, object_id: .Some(object_ids) }
let temporal = floki_denoise.temporal_accumulate(input, previous_history, floki_denoise.TemporalConfig {})?
let resolved = floki_denoise.resolve_denoise(input, previous_history, floki_denoise.ResolveConfig {})?
// resolved.color is the final image, resolved.history feeds the next frame,
// resolved.digest pins deterministic replay, resolved.spatial and resolved.temporal hold diagnostics.
```

## Single-color limits

- The CPU reference is verified in tests; the GPU shader, dispatch plan, readback decode, FrameGraph chain and pinned DXIL artifacts are offline contracts only. Device dispatch, readback parity and a hardware receipt on the RTX 4070 Ti remain unproven.
- No albedo demodulation or remodulation, no specular guide, no temporal jitter, and no motion-vector dilation or closest-depth disambiguation. Guide validation samples the nearest previous pixel, so thin geometry and sub-pixel motion rely on the caller's motion vectors.
- Motion vectors are previous minus current pixel displacement; absent motion is treated as zero. Object identifiers are optional and compared only when both frames provide them; depth and normal checks run only when both frames carry those guides.
- Variance clipping uses a fixed 3x3 clamped-border current neighborhood in YCoCg, widens luma sigma with the current variance guide, and uses no separate chroma variance guide. Firefly clamping is an absolute Rec.709 luminance ceiling scaled uniformly per pixel.
- Effective sample counts and moments are capped at `max_history_samples`; moments are an accumulated estimate and are not an independent reference estimator per frame.
- The spatial stage receives the current frame's variance or moments guide, not a temporally reduced variance estimate. `ResolveConfig.validate` validates both nested configs even when a stage is disabled, and disabling temporal bypasses accumulation rather than blending history; the resulting history has no key and restarts at a first frame when temporal is enabled again.
- Frames are capped at 8192 pixels per side and 16,777,216 pixels total; values must be finite and within the documented bounds. History state must match the current `DenoiseFrame` descriptor exactly, including sample count.
- Config ranges: `depth_tolerance` in `[0.000001, 1]`, `normal_dot_threshold` in `[0, 1]`, `variance_gamma` in `[0.25, 4]`, `firefly_luminance` in `[0.001, DENOISE_MAX_COLOR]`, `max_history_samples` in `[1, DENOISE_MAX_SAMPLES]`. Spatial sigmas lie in `[0.0001, 1]` for albedo, `[0.0001, 2]` for normals, and `[0.000001, 1]` for depth; `variance_gain` lies in `[0.125, 64]`.
- No performance is claimed; this is a readable CPU reference, not a production-speed filter.
