# Floki color foundation

`floki_color` is the Pure Blood cinema color core ([ADR 0006](../../docs/adr/0006-cinema-core-pure-blood.md)). It has no host capabilities (`caps: []`), no FFI, no file I/O and no third-party libraries. Its workspace dependencies are `floki_core` (for `LinearRgb` and `FlokiError` in the LUT bake types) and `floki_math` (for canonical `floki_math.Mat3` 3x3 color matrices).

This package provides linear RGB/XYZ conversion with Bradford adaptation among five published primary sets, exact sRGB and Rec.709 transfer curves, SMPTE ST 2084 PQ and ITU-R BT.2100 HLG transfer curves, terminal display views (including calibrated AgX, the ACES 1.x Hill RRT+ODT fit, Display P3, Rec.2020 HLG and Rec.2020 PQ), CIE xy chromaticity and gamut hulls, OKLab/OKLCH gamut compression, deterministic 1D/3D lattice baking with SHA-256 fingerprints, a strict subset configuration parser/model with closed-form transform evaluation, and pure text codecs for `.cube` and `.spi1d` LUT files. It is a pure CPU foundation for a later GPU and CLI layer.

## Modules and exact exports

### `spaces.blood`

- `Vec3 { x, y, z: f64 }`: `Vec3.new`, `add`, `sub`, `scale`, `dot`, `cross`.
- `floki_math.Mat3` (canonical 3x3 matrix from `floki_math`): `transform_rgb(m, v) -> Vec3` and `ColorSpace.matrix_f32_rows(from, to) -> [f32; 9]` for direct GPU/metal matrix uploads.
- `ColorSpace`: `.Srgb`, `.Rec709`, `.DisplayP3D65`, `.Rec2020`, `.AcesCg`, `.Aces2065_1`.
- `ColorSpace.name() -> str`, `white_xy() -> (f64, f64)`, `white_xyz() -> Vec3`, `to_xyz() -> floki_math.Mat3`, `from_xyz() -> floki_math.Mat3`.
- `adapt_bradford(source_white_xyz, destination_white_xyz) -> Option<floki_math.Mat3>`.
- `ColorSpace.matrix(from, to) -> floki_math.Mat3` and `convert_space(from, to, rgb) -> Vec3`.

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

### `filmic.blood`

Call [`Filmic.map`](filmic.blood) with straight, exposed scene-linear AP1 and a
`DisplayGamut` of `.Rec709`, `.DisplayP3` or `.Rec2020`. The result is bounded
display-linear RGB with D65 white. Apply the delivery transfer function once,
after this operation. Existing encoded `View` transforms keep their calibration.

- `.Aces` follows the [ACES 2 rendering order](https://docs.acescentral.com/system-components/output-transforms/technical-details/rendering-overview/)
  with an analytic SDR response. Its Michaelis-Menten shoulder and quadratic
  toe map 18% gray to 10% of white. This approximation uses OKLab in place
  of the Academy JMh model and has no HDR mastering controls.
- `.Agx { look: .Base }` and `.Agx { look: .Punchy }` reuse the Rec.2020
  formation above. A common exposure adjustment bends peaks above 2 into
  the log window and extends values below 0.001 linearly to black. The
  formation sets lightness and chroma. The scene supplies the hue.

Both paths use Bradford adaptation and compress toward neutral on the
original [OKLab](https://bottosson.github.io/posts/oklab/) hue ray. The
[color tests](filmic_tests.blood) sample the gray ramp through 1000 and
seven saturated colors from 0.5 through 100. The [GPU reference tests](../gpu/post/tonemap_tests.blood)
compare 45 double-precision swatches with the float implementation before
display encoding. These checks require no device.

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

### `config.blood`

Exports:

- Constants `COLOR_CONFIG_VERSION = 1`, `COLOR_CONFIG_MAX_BYTES = 262_144`, `COLOR_CONFIG_MAX_LINES = 8_192`, `COLOR_CONFIG_MAX_DEPTH = 16`, `COLOR_CONFIG_MAX_NAME_BYTES = 64`, `COLOR_CONFIG_MAX_REFERENCE_BYTES = 256`.
- `TransferDirection`: `.Encode`, `.Decode`.
- `ColorSpaceDef { name, space, transfer }`, `RoleBinding { role, colorspace }`, `ViewSource` (`.Builtin { view }`, `.Chain { chain }`), `ViewDef { name, source }`, `DisplayDef { name, view, colorspace, looks }`, `LookDef { name, chain }`, `TransformChain { name, steps }`.
- `Transform`: `.Matrix { matrix, offset }`, `.Exponent { power }`, `.Log { base, floor }`, `.LogAffine { base, floor, scale, offset }`, `.Cdl { slope, offset, power, saturation }`, `.Clamp { low, high }`, `.Lut1d { reference }`, `.Lut3d { reference }`, `.BuiltinMatrix { from, to }`, `.BuiltinTransfer { transfer, direction }`, `.Colorspace { from, to }`, `.Group { steps }`.
- `ColorConfig { version, colorspaces, roles, views, looks, displays, chains }`.
- `parse_color_config(raw) -> ColorConfig`, `Transform.apply(transform, rgb) -> Vec3`, `TransformChain.apply(chain, rgb) -> Vec3`, `ColorConfig.apply_chain(config, name, rgb) -> Vec3`, `ColorConfig.apply_look(config, name, rgb) -> Vec3`, `ColorConfig.role_space(config, role) -> Option<ColorSpace>`.

The parser is hand-written, allocation bounded and reads only `str`. It performs no file I/O and does not resolve LUT references. The text lexer and private syntax tree live in `config_parse.blood`; this module owns the public model, schema validation, evaluation and lookups. Order in every vector is declaration order. A complete configuration has this shape:

```text
version: 1
colorspaces:
  scene:
    space: acescg
  display-srgb:
    space: srgb
    transfer: srgb
roles:
  scene: scene
  output: display-srgb
views:
  film-view:
    builtin: agx
  print-view:
    chain: warm-chain
looks:
  warm:
    chain: warm-chain
displays:
  sdr:
    view: film-view
    colorspace: display-srgb
    looks: [warm]
chains:
  warm-chain:
    - cdl:
        slope: [1.05, 1.0, 0.95]
        offset: [0.0, 0.0, 0.0]
        power: [1.0, 1.0, 1.0]
        saturation: 1.1
    - lut3d: "luts/warm.cube"
```

Syntax subset (ASCII bytes only, spaces only):

- Lines contain only printable ASCII bytes (0x20 through 0x7E). Tabs, control characters and non-ASCII bytes fail. Blank lines and `#` comments (outside quoted scalars) are ignored.
- Indentation is spaces in multiples of two. Block mappings use `key: value` or `key:` with a nested block indented exactly two spaces past the key column. A nested block belongs to the preceding `key:` line.
- Block sequences use `- ` followed by a scalar, a flow list or one single-key mapping. A list item mapping `- op:` takes its nested block at four spaces past the list dash. Sequence and mapping lines cannot mix at one indentation level.
- Flow sequences `[a, b, c]` contain scalars only. Flow mappings `{...}` are rejected as unsupported. A trailing comma and empty elements are rejected; `[]` is accepted by the syntax and then checked by the schema.
- Plain scalars are single words of `[A-Za-z0-9_.+\-/=]`. Single-quoted scalars escape `'` as `''`. Double-quoted scalars support `\"`, `\\`, `\n`, `\t` and `\r`. A colon inside a plain scalar is not allowed; quote such text.
- Keys and user names match `[A-Za-z_][A-Za-z0-9_-]*` with at most `COLOR_CONFIG_MAX_NAME_BYTES` bytes. Duplicate keys in one mapping fail.
- Rejected constructs: tabs, odd indentation, unexpected indentation, leading `---`/`...`, anchors (`&`), aliases (`*`), tags (`!`), block scalars (`|`, `>`), reserved indicators (`%`, `@`, backtick) and flow mappings.

Schema:

- Top-level keys: required `version` (must equal 1) and required nonempty `colorspaces`; optional `roles`, `views`, `looks`, `displays`, `chains`. Unknown keys fail. Other top-level types fail.
- A colorspace entry has required `space` (one of `srgb`, `rec709`, `display-p3-d65`, `rec2020`, `acescg`, `aces2065-1`) and optional `transfer` (`srgb`, `rec709`, `pq`, `hlg`).
- A role entry maps the role name to a declared colorspace name.
- A view entry has exactly one of `builtin` (one of the nine `View.name()` values) or `chain` (a declared chain name).
- A look entry has required `chain` (a declared chain name).
- A display entry has required `view` (a declared view name) and `colorspace` (a declared colorspace name), plus optional `looks` (a list of declared look names).
- A chain entry is a nonempty list of transform steps. Each step is a mapping with exactly one operation key; unknown operation keys fail as unsupported. Declared colorspace references in `colorspace` steps resolve to the underlying linear `ColorSpace` at parse time.

Closed-form operations, applied in listed order:

```text
matrix:      out = matrix * in + offset                    (rows are 9 row-major numbers, offset optional 3 numbers)
exponent:    out_c = sign(in_c) * |in_c|^power               (power > 0)
log:         out_c = log_base(max(in_c, floor))              (base > 0, base != 1, floor > 0)
log_affine:  out_c = scale * log_base(max(in_c, floor)) + offset
cdl:         clipped_c = clamp(in_c * slope_c + offset_c, 0, 1)
             graded_c = clipped_c ^ power_c
             luma = 0.2126 * graded_r + 0.7152 * graded_g + 0.0722 * graded_b
             out_c = clamp(luma + saturation * (graded_c - luma), 0, 1)
clamp:       out_c = clamp(in_c, low, high)                 (low < high)
lut1d/lut3d: reference only, not resolved by this package
builtin_matrix:  out = ColorSpace.matrix(from, to) * in    (canonical colorspace names)
builtin_transfer: per channel Transfer.oetf (encode) or Transfer.eotf (decode)
colorspace:      same linear matrix using declared configuration colorspaces
group:           apply nested steps in listed order
```

CDL validation requires `slope` components >= 0, `power` components > 0, `saturation >= 0` and finite slope, offset, power and saturation vectors. `Transform.apply` rejects non-finite input with `FlokiError.Invalid { field: "color.transform.input" }`, rejects non-finite intermediate or output values with `FlokiError.OutOfRange`, and rejects `Lut1d`/`Lut3d` with `FlokiError.Unsupported { feature: "color.lut_reference" }`. `ColorConfig.apply_chain` and `apply_look` reject unknown names with `color.config.chain.ref` and `color.config.look.ref`.

Parser failure fields (all `FlokiError.Invalid` with stable `field` strings):

- `color.config.size`, `color.config.lines`, `color.config.depth`: configured bounds exceeded.
- `color.config.syntax`, `color.config.indent`, `color.config.duplicate_key`, `color.config.root`: malformed text, tab/odd/unexpected indentation, duplicate mapping key, non-mapping root.
- `color.config.unsupported`: rejected marker, anchor, block scalar or flow mapping.
- `color.config.version`, `color.config.key`, `color.config.colorspaces`: schema version, unknown top-level key, missing or invalid colorspace section.
- `color.config.colorspace`, `color.config.roles`, `color.config.role`, `color.config.role.ref`: colorspace definition fields and role bindings.
- `color.config.views`, `color.config.view`, `color.config.view.builtin`, `color.config.view.ref`: view definition and built-in/chain references.
- `color.config.looks`, `color.config.look`, `color.config.look.ref`: look definition and chain reference.
- `color.config.displays`, `color.config.display`, `color.config.display.view`, `color.config.display.colorspace`, `color.config.display.looks`: display fields, references and looks list.
- `color.config.chains`, `color.config.chain`, `color.config.transform.op`, `color.config.transform.unsupported`: chain shape and operation dispatch.
- `color.config.matrix`, `color.config.exponent`, `color.config.log`, `color.config.log_affine`, `color.config.cdl`, `color.config.clamp`, `color.config.lut1d`, `color.config.lut3d`, `color.config.builtin_matrix`, `color.config.builtin_transfer`, `color.config.colorspace_transform`, `color.config.group`: per-operation fields, values and references.

Provenance: the parser is hand-written with no external grammar or library. The CDL-style grade uses the Rec.709 luma weights `(0.2126, 0.7152, 0.0722)` from ITU-R BT.709; built-in matrix and transfer steps reuse `spaces.blood` and `transfer.blood`; the remaining closed forms are defined above and require no lookup tables.

Limits: this is not a general YAML parser. It has no multi-document streams, anchors, aliases, tags, merge keys, block scalars, flow mappings, escapes beyond the listed set, BOM handling or Unicode identifiers. Variables, expressions, functions, processors, ICC profiles, `.clf` files, LUT content validation/inlining, display calibration metadata, exposure controls and channel-specific 3D LUT resolution are out of scope. Transform evaluation does not read files; resolving `lut1d`/`lut3d` references requires a caller to load the reference through `lut_io.blood` and compose it explicitly. All evaluation is double precision on RGB and deterministic; `group` nesting is bounded by the parser depth limit.

### `config_parse.blood`

Internal lexer and syntax-tree layer used by `config.blood`; it has no public exports. It owns line stripping and text bounds, indentation and comment scanning, plain and quoted scalar decoding, flow scalar lists, block mappings and sequences, the private `ConfigLine`, `ConfigNode` and `ConfigMapEntry` tree types, generic node accessors, and `config_parse_tree`. Splitting this text layer from the public model, schema validation, evaluation and lookups keeps both modules focused and at or below 500 non-doc lines.

### `lut_io.blood`

Exports:

- Constants `LUT_MIN_SIZE = 2`, `LUT_MAX_SIZE = 65`, `LUT_MAX_TEXT_BYTES = 16_777_216`.
- `cube3d_write(spec, samples, title) -> str`, `cube3d_read(raw, revision) -> Lattice`.
- `cube1d_write(spec, samples, title) -> str`, `cube1d_read(raw, revision) -> CurveLut`.
- `spi1d_write(spec, samples) -> str`, `spi1d_read(raw, revision) -> CurveLut`.

All helpers are pure functions over `str` and explicit slices; there is no file I/O. Writers validate their `LatticeSpec`/`CurveSpec` and samples by passing them through `Lattice.from_samples` or `CurveLut.from_samples` (with a clone of the specification), so writer errors reuse `color.lattice_*` and `color.curve_*` fields (size limits fail with `OutOfRange`). Readers construct the same types with the caller-supplied revision label; formats do not carry a revision. A round trip with the same specification, samples and revision produces the same specification and SHA-256 digest as direct construction, and writer output is deterministic.

Supported `.cube` subset:

```text
TITLE "Print 3D"
LUT_3D_SIZE 2
DOMAIN_MIN 0 0 0
DOMAIN_MAX 1 1 1
0 0 0
1 0 0
0 1 0
1 1 0
0 0 1
1 0 1
0 1 1
1 1 1
```

- Header lines precede data and are order independent: optional `TITLE "..."` (printable ASCII, at most 128 bytes, no quotes or backslashes inside, `#` inside quotes is literal), exactly one `LUT_3D_SIZE n` or `LUT_1D_SIZE n` with `n` from 2 through 65, and optional `DOMAIN_MIN r g b` / `DOMAIN_MAX r g b` (defaults `0 0 0` and `1 1 1`). `#` comments and blank lines are allowed anywhere.
- 3D data has `n^3` rows of three finite numbers in red-fastest, then green, then blue order, matching `Lattice.from_samples`. The writer emits the specification domain in `DOMAIN_MIN`/`DOMAIN_MAX`.
- 1D data has `n` rows of three finite numbers that must be equal (`r == g == b`), mapping to one shared scalar `CurveLut`; the specification domain is written as equal triples. Independent RGB 1D rows and non-equal 1D domain triples are rejected as unsupported/domain errors.
- Rejected: `LUT_3D_INPUT_RANGE`, `LUT_1D_INPUT_RANGE`, unknown header keywords, `LUT_1D_SIZE` in the 3D reader or `LUT_3D_SIZE` in the 1D reader (`color.lut.kind`), headers after data, duplicate headers, non-finite numbers, wrong row counts or component counts, and text over `LUT_MAX_TEXT_BYTES`.

Supported `.spi1d` subset:

```text
Version 1
From 0 1
Length 3
Components 1
{
0
0.5
1
}
```

- Tokens may be separated by spaces or newlines, with `#` comments and blank lines anywhere. Required token order: `Version 1`, `From low high` (`low < high`, finite), `Length n` (`n` from 2 through 65), `Components 1`, `{`, exactly `n` finite values, `}`, and no trailing tokens.
- Rejected: versions other than 1, `Components 3` or other component counts (`color.lut.unsupported`), malformed header order, wrong value count, non-finite values and trailing tokens.

Numeric text uses nine significant decimal digits with trailing zeros trimmed, fixed notation for decimal exponents from -4 through 8 and scientific notation such as `1.25e-7` or `1e+20` outside that range. This is deterministic across runs and round trips every finite `f32` value exactly through `std.num.parse_f32`. Input text is limited to 16 MiB ASCII (tabs, CR, LF and printable ASCII allowed); larger text fails before parsing.

Reader failure fields (all `FlokiError.Invalid` with stable `field` strings): `color.lut.text_size`, `color.lut.syntax`, `color.lut.header`, `color.lut.title`, `color.lut.unsupported`, `color.lut.kind`, `color.lut.size`, `color.lut.domain`, `color.lut.shape`, `color.lut.value`, `color.lut.revision`. Revision labels must be nonempty and at most 256 bytes. All syntax, size, domain, value and shape checks are strict; nothing falls back silently.

Provenance and limits: the `.cube` and `.spi1d` grammars follow the commonly published text conventions for 1D/3D cube LUTs and single-component `.spi1d` curves, reduced to the strict subsets above. Only these two text formats are supported; `.clf`, ICC profiles, EXR, binary LUTs, 3D input-range headers, multi-component `.spi1d` files, independent-channel 1D cube files and external binary validation are out of scope. The codecs do not read or write the filesystem and do not resolve configuration references; a caller reads text at its own boundary and passes it here. Writer output is bounded below the input text limit for every accepted size and finite value, and `.cube` 3D data is capped at 65^3 samples by the `Lattice` contract.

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

- `config.blood` and `config_parse.blood` implement a strict YAML-like subset, not a full external configuration language: no flow mappings, anchors, tags, block scalars, expressions, processor selection or `.clf`/ICC support, and no LUT content loading or resolution inside the parser. The transform set is fixed to the documented closed-form operations; unresolved `lut1d`/`lut3d` steps fail with `FlokiError.Unsupported` on evaluation. The matrices, transforms and views are fixed built-ins.
- `lut_io.blood` covers strict `.cube` (3D lattice and scalar 1D) and single-component `.spi1d` V1 text only, with bounded sizes and ASCII input. It has no file I/O, no binary or EXR LUT support, no `.clf`, no independent-channel 1D cube support, no 3D input-range headers and no external binary validation. No multilayer AOV pipeline, no 3D shaper combination and no residual verifier yet.
- `.AcesFilmicPreview` remains only the Narkowicz fit and is labelled as an approximation. `agx.blood` is the minimal analytic AgX formation, not the Blender 4.x 3D LUT AgX (no guard rails, hue mix or 57^3 formation LUT) and not the newer EaryChow formation; it approximates Sobotka's default contrast table with the published degree-6 polynomial (RMS error 0.00266, max error 0.00577 on the table).
- The filmic approximation provides no reference ACES 2.0 output transform or ACES 1.3 Reference Gamut Compression. `aces_fitted` remains the five-decimal ACES 1.x fit. ACES HDR PQ/HLG ODTs are outside this package.
- PQ and HLG are transfer curves only. There is no BT.2390 or other HDR tone mapping, no HLG OOTF system gamma, no HDR10 mastering metadata and no display calibration. `.Rec2020Pq` fixes scene-linear 1.0 at 203 cd/m^2 without configurable exposure or peak nits.
- Display views clamp encoded channels at the `[0, 1]` boundary; that is a hard clip, not hue-preserving gamut mapping. Use `compress_gamut` before display encoding when bounded hue-preserving compression is required.
- `compress_gamut` is an OKLCH bisection into the unit RGB cube of one working space, not an arbitrary-gamut or perceptual CAM16/JzAzBz compressor. It relies on monotone membership along the OKLab hue ray (star-shaped slice) and its lightness preservation degrades near black or white when the clamped lightness lies outside `[0, 1]`.
- `CurveLut` and `Lattice` are CPU-only pure functions. There is no CLI verb, GPU shader, device proof, render integration, or cross-backend parity measurement in this slice.
- Calibration is validated against published formulas, constants and pinned swatches in `calibration_tests.blood` and `gamut_tests.blood`, not against a third-party color-managed application or external renderer. No third-party vendor LUTs or external color-configuration built-ins are embedded.
