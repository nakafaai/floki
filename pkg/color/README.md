# Floki color foundation

`floki_color` is the Pure Blood cinema color core ([ADR 0006](../../docs/adr/0006-cinema-core-pure-blood.md)). It has no host capabilities (`caps: []`), no FFI, no file I/O and no third-party libraries. Its only workspace dependency is `floki_core` for `LinearRgb` and `FlokiError` in the LUT bake types.

This package provides linear RGB/XYZ conversion with Bradford adaptation among five published primary sets, exact sRGB and Rec.709 transfer curves, SMPTE ST 2084 PQ and ITU-R BT.2100 HLG transfer curves, terminal display views (including calibrated AgX, the ACES 1.x Hill RRT+ODT fit, Display P3, Rec.2020 HLG and Rec.2020 PQ), CIE xy chromaticity and gamut hulls, OKLab/OKLCH gamut compression, and deterministic 1D/3D lattice baking with SHA-256 fingerprints. It is a foundation for a later color configuration, GPU and CLI layer.

## Modules and exact exports

### `spaces.blood`

- `Vec3 { x, y, z: f64 }`: `Vec3.new`, `add`, `sub`, `scale`, `dot`, `cross`.
- `Mat3 { r0, r1, r2: Vec3 }`: `Mat3.IDENTITY`, `transform`, `transpose`, `mul`, `det`, `inverse() -> Option<Mat3>`.
- `ColorSpace`: `.Srgb`, `.Rec709`, `.DisplayP3D65`, `.Rec2020`, `.AcesCg`, `.Aces2065_1`.
- `ColorSpace.name() -> str`, `white_xy() -> (f64, f64)`, `white_xyz() -> Vec3`, `to_xyz() -> Mat3`, `from_xyz() -> Mat3`.
- `adapt_bradford(source_white_xyz, destination_white_xyz) -> Option<Mat3>`.
- `ColorSpace.matrix(from, to) -> Mat3` and `convert_space(from, to, rgb) -> Vec3`.

The RGB to XYZ matrices are derived from published primaries and white points: sRGB and Rec.709 share D65 `(0.3127, 0.3290)`; Display P3-D65 uses D65; Rec.2020 uses D65; ACEScg (AP1) and ACES2065-1 (AP0) use D60 `(0.32168, 0.33767)`. Forward matrices are the standard normalized matrices with XYZ `Y = 1`; inverse matrices are their double-precision inverses. Cross-white conversions use the Bradford cone-response matrix `M`:

```text
M = [[ 0.8951,  0.2664, -0.1614],
     [-0.7502,  1.7135,  0.0367],
     [ 0.0389, -0.0685,  1.0296]]
```

The conversion matrix is `to_from_xyz * M^-1 * diag(cone(to_white) / cone(from_white)) * M * from_to_xyz`. No channel clipping, matrix offset or tone mapping occurs.

Provenance: ITU-R BT.709-6, IEC 61966-2-1 sRGB, Display P3, ITU-R BT.2020-2, ACES S-2014-004 (AP1) and SMPTE ST 2065-1 (AP0), plus Bradford (1997) chromatic adaptation.

### `transfer.blood`

- `Transfer`: `.Srgb`, `.Rec709`, `.Pq`, `.Hlg` with `name`, `oetf`, `eotf`, `encode_rgb`, `decode_rgb`.
- `srgb_oetf(linear)`, `srgb_eotf(encoded)`.
- `rec709_oetf(linear)`, `rec709_eotf(encoded)`.
- `pq_eotf(encoded)`, `pq_oetf(linear)`.
- `hlg_oetf(linear)`, `hlg_eotf(encoded)`.
- `linear_to_xyz(rgb, space)`, `xyz_to_linear(xyz, space)`.
- Constants `SRGB_EOTF_THRESHOLD = 0.04045`, `SRGB_OETF_THRESHOLD = 0.0031308`, `REC709_OETF_ALPHA = 1.099296826809442`, `REC709_OETF_BETA = 0.018053968510807`.
- PQ constants `PQ_M1 = 2610 / 16384`, `PQ_M2 = 2523 / 4096 * 128`, `PQ_C1 = 3424 / 4096`, `PQ_C2 = 2413 / 4096 * 32`, `PQ_C3 = 2392 / 4096 * 32`, `PQ_PEAK_NITS = 10000.0`.
- HLG constants `HLG_A = 0.17883277`, `HLG_B = 0.28466892`, `HLG_C = 0.55991073`, `HLG_LINEAR_KNEE = 1 / 12`, `HLG_ENCODED_KNEE = 0.5`.

Exact sRGB formulas (IEC 61966-2-1):

```text
EOTF(V) = V / 12.92                              if V <= 0.04045
          ((V + 0.055) / 1.055)^2.4              otherwise
OETF(L) = 12.92 * L                              if L <= 0.0031308
          1.055 * L^(1 / 2.4) - 0.055            otherwise
```

Exact Rec.709 formulas (ITU-R BT.709-6, continuous-knee coefficients so the two branches meet without a gap):

```text
OETF(L) = 4.5 * L                                if L < beta
          alpha * L^0.45 - (alpha - 1)           otherwise
EOTF(V) = V / 4.5                                if V < 4.5 * beta
          ((V + (alpha - 1)) / alpha)^(1 / 0.45) otherwise
```

with `alpha = 1.099296826809442` and `beta = 0.018053968510807`. The Rec.709 `eotf` is the exact inverse of the camera OETF, not the BT.1886 display EOTF. Both curves extend through the origin for negative values and beyond 1.0 for HDR; non-finite inputs map to 0. There is no hue or gamut clipping in this module.

SMPTE ST 2084 PQ (normalized luminance `Y` where `1.0 = 10000 cd/m^2`, normalized signal `N` in `[0, 1]`):

```text
EOTF:  Y = (max(N^(1 / m2) - c1, 0) / (c2 - c3 * N^(1 / m2)))^(1 / m1)
OETF:  N = ((c1 + c2 * Y^m1) / (1 + c3 * Y^m1))^m2
```

PQ inputs are clamped to the nominal `[0, 1]` signal and luminance ranges and non-finite inputs map to 0. Reference values: `pq_oetf(0.01) = 0.508078421517399` (100 cd/m^2), `pq_oetf(0.0203) = 0.5806888810416109` (203 cd/m^2), `pq_eotf(0.5) = 0.009224570899406526`.

ITU-R BT.2100 HLG OETF and its exact inverse:

```text
OETF(E)  = sqrt(3 * E)                           if 0 <= E <= 1 / 12
           a * ln(12 * E - b) + c                if 1 / 12 < E <= 1
EOTF(E') = E'^2 / 3                              if 0 <= E' <= 0.5
           (exp((E' - c) / a) + b) / 12          if 0.5 < E' <= 1
```

with `a = 0.17883277`, `b = 0.28466892`, `c = 0.55991073` (ITU-R BT.2100-2 rounded published constants). HLG functions clamp to `[0, 1]` and non-finite inputs map to 0. The OOTF system gamma is not part of these curves. The rounded constants meet at 1.0 within 3e-8, so the HLG inverse clamps its output to `[0, 1]`; round-trip tolerance is 1e-6.

### `agx.blood`

- `AgxLook`: `.Base`, `.Punchy` with `name() -> str`.
- `agx_log_encode(linear) -> f64`, `agx_contrast(x) -> f64`, `agx_look(rgb, look) -> Vec3`, `agx_inset(rgb) -> Vec3`, `agx_outset(rgb) -> Vec3`, `agx_formation(rec2020, look) -> Vec3`.
- Constants `AGX_MIN_EV = -12.47393`, `AGX_MAX_EV = 4.026069`, `AGX_MIDDLE_GREY = 0.18`, `AGX_LOG_FLOOR = 1.0e-10`, `AGX_LINEARIZE_EXPONENT = 2.4`, `AGX_PUNCHY_POWER = 1.35`, `AGX_PUNCHY_SATURATION = 1.4`.

`agx_formation` consumes straight scene-linear Rec.2020 (D65) RGB and returns formed, non-negative, display-referred linear Rec.2020 RGB:

1. Clamp input channels at 0 (non-finite to 0); apply the AgX inset matrix.
2. Log2 encode each channel as `clamp((log2(max(c, 1e-10)) - min_ev) / (max_ev - min_ev), 0, 1)` with `min_ev = log2(0.18 * 2^-10) = -12.47393` and `max_ev = log2(0.18 * 2^6.5) = 4.026069`, 16.5 stops centered on 0.18 middle grey.
3. Apply the default contrast sigmoid `clamp(15.5 x^6 - 40.14 x^5 + 31.96 x^4 - 6.868 x^3 + 0.4298 x^2 + 0.1191 x - 0.00232, 0, 1)` on `x` in `[0, 1]`.
4. Apply the look on the AgX Base signal: `.Base` is the identity; `.Punchy` applies CDL power 1.35 then saturation 1.4 around Rec.709 luma `(0.2126, 0.7152, 0.0722)`, clamped to `[0, 1]`.
5. Raise to 2.4 to linearize the AgX Base signal, apply the outset matrix, clamp negative channels at 0. The formed result is bounded by 1.251936 (the largest positive row sum of the outset matrix).

Inset matrix (row-major, Rec.2020 primaries):

```text
[[ 0.856627153315983, 0.0951212405381588, 0.0482516061458583],
 [ 0.137318972929847, 0.761241990602591,  0.101439036467562 ],
 [ 0.11189821299995,  0.0767994186031903, 0.811302368396859 ]]
```

Outset matrix (row-major, Rec.2020 primaries):

```text
[[ 1.1271005818144368, -0.11060664309660323, -0.016493938717834573],
 [-0.1413297634984383,  1.157823702216272,   -0.016493938717834257],
 [-0.14132976349843826, -0.11060664309660294, 1.2519364065950405  ]]
```

Provenance: AgX by Troy James Sobotka (`sobotka/AgX`, SB2383), as integrated in Blender 4.0 and in the minimal AgX implementations of Filament (`google/filament`, `ToneMapper.cpp`) and three.js (`AgXToneMapping`). The inset matrix and log2 range are Blender 4.0 AgX Log parameters for Rec.2020 primaries (`EaryChow/AgX_LUT_Gen`, `AgXBaseRec2020.py`). The outset matrix is Filament's `AgXOutsetMatrix` (inverse of `AgXOutsetMatrixInv`). The sigmoid is the degree-6 three.js polynomial fit to Sobotka's `AgX_Default_Contrast.spi1d`; measured against that published 4096-sample table it has RMS error 0.00266 and maximum error 0.00577. Linearizing by 2.4 before the outset matches `exponent_function_basic(col, 2.4)` in `AgXBaseRec2020.py`. `.Punchy` is Sobotka's Appearance Punchy CDL look (published AgX Base configuration, power 1.35, saturation 1.4).

Limits: this is the minimal analytic AgX formation, not the full Blender 4.x AgX 3D LUT pipeline. It omits Blender's lower and upper luminance compensation guard rails, the HSV hue-mix (chroma angle interpolation) and the 57^3 formation LUT. Neutral output is exact within 1e-12 and the sigmoid is monotone, but saturated colors are not bit-identical to Blender's AgX. Pinned examples for scene-linear AP1 input: black maps to 0; 0.18 grey maps to 0.469050748584 sRGB (Punchy 0.355218890635); 1.0 white maps to 0.775132772006 (Punchy 0.708327386468).

### `aces.blood`

- `aces_fitted(linear_srgb) -> Vec3`.

`aces_fitted` is Stephen Hill's fitted ACES 1.0 SDR-video (sRGB) RRT+ODT output transform, published in MJP and David Neubelt's Baking Lab as `BakingLab/ACES.hlsl`. It consumes and returns linear sRGB (D65) RGB clamped to `[0, 1]`:

```text
pre    = M_in * rgb
a      = pre * (pre + 0.0245786) - 0.000090537
b      = pre * (0.983729 * pre + 0.4329510) + 0.238081
out    = clamp(M_out * (a / b), 0, 1)
```

Matrices (row-major, published 5-decimal coefficients):

```text
M_in  = [[ 0.59719,  0.35458,  0.04823],
         [ 0.07600,  0.90834,  0.01566],
         [ 0.02840,  0.13383,  0.83777]]
M_out = [[ 1.60475, -0.53108, -0.07367],
         [-0.10208,  1.10813, -0.00605],
         [-0.00327, -0.07276,  1.07602]]
```

`M_in` embeds linear sRGB to XYZ, D65 to D60 chromatic adaptation, AP1 primaries and RRT_SAT; `M_out` embeds the inverse ODT_SAT path back to linear sRGB (D65). Limits: this is a rational fit to ACES 1.x RRT plus the sRGB ODT, not the exact ACES CTL reference transform, not ACES 1.3 and not ACES 2.0. No exposure scale (such as three.js's 1/0.6 viewing factor) is applied. The published output matrix rows sum to 1.0, 1.0 and 0.99999, so neutral output differs in blue by up to about 4e-6. Pinned values: linear sRGB 0.18 maps to 0.105591247229 linear (0.358457390717 after the sRGB view OETF); linear sRGB 1.0 maps to 0.619115426941 linear (0.808954034487 encoded).

### `view.blood`

- `View`: `.Srgb`, `.Rec709`, `.AcesFilmicPreview`, `.Agx`, `.AgxPunchy`, `.AcesFitted`, `.DisplayP3`, `.Rec2020Hlg`, `.Rec2020Pq` with `name()` and `apply(ap1_rgb)`.
- `aces_filmic_preview(linear) -> f64`.
- `PQ_REFERENCE_WHITE_NITS = 203.0`.

Every view consumes straight scene-linear ACEScg (AP1, D60) RGB and returns encoded display RGB clamped to `[0, 1]`:

- `.Srgb`: convert AP1 to linear sRGB (D65 via Bradford), apply the sRGB OETF, clamp each encoded channel.
- `.Rec709`: convert AP1 to linear Rec.709 (D65 via Bradford), apply the Rec.709 OETF, clamp each encoded channel.
- `.AcesFilmicPreview`: convert AP1 to linear Rec.709 (D65), apply the published Narkowicz (2015) ACES filmic fit per channel, clamp, then encode with the sRGB OETF. The curve is:

```text
f(x) = x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14)
```

with `x = max(linear, 0)` and the result clamped to `[0, 1]`. This is a published preview approximation only. It is not an exact ACES RRT, RRT+ODT, ACES 2.0 or AgX transform.
- `.Agx`: convert AP1 to linear Rec.2020 (D65), run `agx_formation(rec2020, .Base)`, convert formed Rec.2020 to linear sRGB (D65), apply the sRGB OETF, clamp. The exact IEC 61966-2-1 OETF is used instead of the gamma 2.2 approximation in three.js.
- `.AgxPunchy`: same pipeline with `agx_formation(rec2020, .Punchy)`.
- `.AcesFitted`: convert AP1 to linear sRGB (D65), apply `aces_fitted`, apply the sRGB OETF, clamp.
- `.DisplayP3`: convert AP1 to linear Display P3 (D65), apply the sRGB OETF (IEC 61966-2-1), clamp. Display P3 uses P3 primaries with the sRGB transfer curve.
- `.Rec2020Hlg`: convert AP1 to linear Rec.2020 (D65), apply the BT.2100 HLG OETF per channel, clamp. Scene-linear 1.0 maps to the nominal HLG peak 1.0; no OOTF system gamma or 1000-nit display mapping is applied.
- `.Rec2020Pq`: convert AP1 to linear Rec.2020 (D65), clamp negative values at 0, scale luminance so scene-linear 1.0 equals `PQ_REFERENCE_WHITE_NITS = 203` cd/m^2 (ITU-R BT.2408 HDR Reference White), divide by `PQ_PEAK_NITS = 10000`, apply the ST 2084 PQ inverse EOTF per channel, clamp. Scene-linear 1.0 maps to PQ signal 0.580688881042.

### `gamut.blood`

- `Chromaticity { x, y }`: `Chromaticity.new`, `xy_from_xyz(xyz) -> Option<Chromaticity>`, `xyz_from_xy(c, luminance) -> Option<Vec3>`.
- `GamutHull { red, green, blue: Chromaticity }`: `gamut_hull(space)`, `vertices() -> [Chromaticity; 3]`, `contains(c) -> bool`, `contains_xy(x, y) -> bool`.
- `unit_gamut_contains(rgb) -> bool`.
- `Oklab { l, a, b }`: `linear_srgb_to_oklab(rgb)`, `oklab_to_linear_srgb(lab)`, `space_to_oklab(space, rgb)`, `oklab_to_space(space, lab)`.
- `compress_gamut(space, rgb) -> Vec3`, constant `GAMUT_COMPRESSION_STEPS = 32`.

`xy_from_xyz` computes `(X / (X + Y + Z), Y / (X + Y + Z))` and returns `.None` for non-finite XYZ, a non-positive sum or non-finite results. `xyz_from_xy` computes `(Y * x / y, Y, Y * (1 - x - y) / y)` and returns `.None` for non-finite inputs, `y <= 0` or negative luminance.

`gamut_hull(space)` takes the CIE xy chromaticity of the three columns of `space.to_xyz()`. `GamutHull.contains` tests closed triangle membership with signed edge areas (boundary inclusive within `1e-12` of the triangle area); degenerate hulls and non-finite points return false. Published primary chromaticities are pinned for all five primary sets in `gamut_tests.blood`.

OKLab uses Bjorn Ottosson's published 2020 constants for linear sRGB with D65 white:

```text
M1 (linear sRGB to LMS) = [[ 0.4122214708, 0.5363325363, 0.0514459929],
                           [ 0.2119034982, 0.6806995451, 0.1073969566],
                           [ 0.0883024619, 0.2817188376, 0.6299787005]]
M2 (cbrt(LMS) to Lab)   = [[ 0.2104542553, 0.7936177850, -0.0040720468],
                           [ 1.9779984951, -2.4285922050, 0.4505937099],
                           [ 0.0259040371, 0.7827717662, -0.8086757660]]
```

The inverse matrices are the double-precision inverses of these published forward matrices, so OKLab round trips are within 1e-12. `space_to_oklab` and `oklab_to_space` Bradford-adapt between the working space white and D65. The signed cube root handles out-of-sRGB real values. OKLab is not CIELAB; its lightness is the cube-root lightness with 0.18 grey at `L = 0.564621613644` and white at `L = 1`.

`compress_gamut(space, rgb)` performs bounded OKLCH chroma compression into the linear `[0, 1]^3` RGB cube:

1. Non-finite input maps to black; in-cube input is returned unchanged.
2. Out-of-range neutral input (equal channels) is clamped to neutral grey; otherwise the RGB is converted to OKLab, lightness is clamped to `[0, 1]`, and OKLab chroma `C = sqrt(a^2 + b^2)` and hue unit vector are taken.
3. If `C <= 1e-12`, the neutral at that lightness is returned clamped. Otherwise 32 bisection steps find the largest fraction `t` in `[0, 1]` whose candidate OKLab `(L, t * C * unit)` converts back into the `[0, 1]^3` cube (with `1e-12` boundary tolerance). The result is clamped to `[0, 1]`.

The map is deterministic and non-expansive (output OKLab chroma never exceeds input chroma up to `1e-8`), preserves OKLab lightness and hue for in-range lightness, and is monotone in chroma along a constant lightness and hue ray, saturating at the gamut boundary. Limits: it is not the ACES 1.3 Reference Gamut Compression, does not use JzAzBz or CAM16, compresses only into the unit RGB cube of the requested `ColorSpace`, and assumes the OKLab constant-hue slice is star-shaped from neutral (bisection finds one boundary crossing). For input lightness outside `[0, 1]` the clamped result near black can deviate from the clamped lightness by up to about 1e-4 because OKLab is cube-root stretched near zero. `View.apply` never calls `compress_gamut`; views only hard clamp at display encoding.

### `bake.blood`

- `LatticeOutside`: `.Reject`, `.Clamp`.
- `LatticeSpec { edge, low, high, revision }` and `Lattice`: `from_samples`, `bake`, `sample`, `digest`, `specification`.
- `CurveSpec { size, low, high, revision }` and `CurveLut`: `from_samples`, `bake`, `sample`, `apply`, `digest`, `specification`.
- `lattice_color_valid(c) -> bool`.

A `Lattice` is a uniform 3D lattice over straight scene-linear AP1 RGB with `edge` from 2 through 65, finite per-channel bounds with `low < high` on every axis, and a nonempty revision label of at most 256 UTF-8 bytes. `from_samples` and `bake` consume exactly `edge^3` finite `floki_core.LinearRgb` samples in red-fastest order, then green, then blue. Sampling is trilinear over straight RGB. `.Reject` fails with `.OutOfRange` outside the box; `.Clamp` projects each channel to the nearest calibrated endpoint and reports whether clipping occurred. No extrapolation is performed.

A `CurveLut` is the 1D companion: `size` through 65 stops over a bounded finite scalar interval, sampled by linear interpolation. `CurveLut.apply` applies the curve independently to each straight RGB channel.

Fingerprints are SHA-256 over the version tag, dimensions, revision bytes, domain bounds and float32 sample bits:

- 3D: `"floki.ap1.trilinear.v1"`, `u32 edge`, `u32 revision_len`, revision bytes, low RGB, high RGB, then every sample RGB.
- 1D: `"floki.ap1.curve1d.v1"`, `u32 size`, `u32 revision_len`, revision bytes, low, high, then every stop.

All little-endian float32 values use their raw IEEE-754 bits. The same specification and samples always produce the same bytes and digest.

## Example

```blood
let spec = floki_color.LatticeSpec {
    edge: 3,
    low: floki_core.LinearRgb { r: 0.0, g: 0.0, b: 0.0 },
    high: floki_core.LinearRgb { r: 1.0, g: 1.0, b: 1.0 },
    revision: "identity-cube-v1",
}
let cube = floki_color.Lattice.bake(move spec) { c => c }?
let (view, clipped) = cube.sample(
    floki_core.LinearRgb { r: 0.5, g: 0.25, b: 0.75 }, .Reject
)?
let display = floki_color.View.apply(.Srgb, floki_color.Vec3.new(0.18, 0.18, 0.18))
let graded = floki_color.View.apply(.Agx, floki_color.Vec3.new(0.18, 0.18, 0.18))
let wide = floki_color.convert_space(
    .AcesCg, .Srgb, floki_color.Vec3.new(1.0, 0.0, 0.0)
)
let mapped = floki_color.compress_gamut(.Srgb, wide)
```

## Limits

- No external color-configuration parser, processor selection, colorspace role model or ICC support yet. The matrices, transforms and views here are fixed built-ins. No `.cube`, `.spi1d`, `.clf` or EXR parsing or writing, no multilayer AOV pipeline, no 3D shaper combination and no residual verifier yet.
- `.AcesFilmicPreview` remains only the Narkowicz fit and is labelled as an approximation. `agx.blood` is the minimal analytic AgX formation, not the Blender 4.x 3D LUT AgX (no guard rails, hue mix or 57^3 formation LUT) and not the newer EaryChow formation; it approximates Sobotka's default contrast table with the published degree-6 polynomial (RMS error 0.00266, max error 0.00577 on the table).
- No ACES 2.0 output transform (the ACES 2.0 CAM16/JzAzBz style model needs tables and many more matrices) and no ACES 1.3 Reference Gamut Compression. `aces_fitted` is a 5-decimal rational fit to ACES 1.x RRT plus the sRGB ODT, not the exact CTL reference transform, and no ACES HDR PQ/HLG ODTs are provided.
- PQ and HLG are transfer curves only. There is no BT.2390 or other HDR tone mapping, no HLG OOTF system gamma, no HDR10 mastering metadata and no display calibration. `.Rec2020Pq` fixes scene-linear 1.0 at 203 cd/m^2 without configurable exposure or peak nits.
- Display views clamp encoded channels at the `[0, 1]` boundary; that is a hard clip, not hue-preserving gamut mapping. Use `compress_gamut` before display encoding when bounded hue-preserving compression is required.
- `compress_gamut` is an OKLCH bisection into the unit RGB cube of one working space, not an arbitrary-gamut or perceptual CAM16/JzAzBz compressor. It relies on monotone membership along the OKLab hue ray (star-shaped slice) and its lightness preservation degrades near black or white when the clamped lightness lies outside `[0, 1]`.
- `CurveLut` and `Lattice` are CPU-only pure functions. There is no CLI verb, GPU shader, device proof, render integration, or cross-backend parity measurement in this slice.
- Calibration is validated against published formulas, constants and pinned swatches in `calibration_tests.blood` and `gamut_tests.blood`, not against a third-party color-managed application or external renderer. No third-party vendor LUTs or external color-configuration built-ins are embedded.
