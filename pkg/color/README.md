# Floki color foundation

`floki_color` is the first Pure Blood slice of the cinema color core ([ADR 0006](../../docs/adr/0006-cinema-core-pure-blood.md)). It has no host capabilities (`caps: []`), no FFI, no file I/O and no third-party libraries. Its only workspace dependency is `floki_core` for `LinearRgb` and `FlokiError` in the LUT bake types.

This slice provides linear RGB/XYZ conversion with Bradford adaptation among five published primary sets, exact sRGB and Rec.709 transfer curves, built-in terminal display views, and deterministic 1D/3D lattice baking with SHA-256 fingerprints. It is a foundation for a later color configuration, GPU and CLI layer.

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

- `Transfer`: `.Srgb`, `.Rec709` with `oetf`, `eotf`, `encode_rgb`, `decode_rgb`.
- `srgb_oetf(linear)`, `srgb_eotf(encoded)`.
- `rec709_oetf(linear)`, `rec709_eotf(encoded)`.
- `linear_to_xyz(rgb, space)`, `xyz_to_linear(xyz, space)`.
- Constants `SRGB_EOTF_THRESHOLD = 0.04045`, `SRGB_OETF_THRESHOLD = 0.0031308`, `REC709_OETF_ALPHA = 1.099296826809442`, `REC709_OETF_BETA = 0.018053968510807`.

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

### `view.blood`

- `View`: `.Srgb`, `.Rec709`, `.AcesFilmicPreview` with `name()` and `apply(ap1_rgb)`.
- `aces_filmic_preview(linear) -> f64`.

Every view consumes straight scene-linear ACEScg (AP1, D60) RGB and returns encoded display RGB clamped to `[0, 1]`:

- `.Srgb`: convert AP1 to linear sRGB (D65 via Bradford), apply the sRGB OETF, clamp each encoded channel.
- `.Rec709`: convert AP1 to linear Rec.709 (D65 via Bradford), apply the Rec.709 OETF, clamp each encoded channel.
- `.AcesFilmicPreview`: convert AP1 to linear Rec.709 (D65), apply the published Narkowicz (2015) ACES filmic fit per channel, clamp, then encode with the sRGB OETF. The curve is:

```text
f(x) = x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14)
```

with `x = max(linear, 0)` and the result clamped to `[0, 1]`. This is a published preview approximation only. It is not an exact ACES RRT, RRT+ODT, ACES 2.0 or AgX transform.

`view.blood` reserves a comment for a future calibrated AgX view (inset matrix, log encoding, contrast looks and outset/display encoding). No AgX curve is implemented in this slice, and no approximate AgX view is exposed.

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
```

## Limits

- No OCIO configuration parser, processor selection, colorspace role model or ICC support yet. The matrices and views here are fixed built-ins.
- No exact AgX table or calibrated AgX view yet. The reserved comment in `view.blood` marks the later measured feature; no substitute is provided.
- No exact ACES RRT, RRT+ODT or ACES 2.0 output transform. `.AcesFilmicPreview` is only the Narkowicz fit and is labelled as an approximation.
- No gamut clipping or gamut compression claims. The exact display views apply a straight per-channel boundary clamp after encoding; they do not perform hue-preserving gamut mapping, and negative or out-of-gamut values are clipped at the boundary rather than remapped. `.AcesFilmicPreview` clamps negative linear channels to zero before the curve.
- No `.cube`, `.spi1d`, `.clf` or EXR parsing or writing, no multilayer AOV pipeline, no 3D shaper combination and no residual verifier yet.
- `CurveLut` and `Lattice` are CPU-only pure functions. There is no CLI verb, GPU shader, device proof, render integration, or cross-backend parity measurement in this slice.
- P3, Rec.2020 and ACES spaces are linear only here; their display transfer functions (PQ, HLG and the ACES output transforms) are not implemented.
- The display views and transfer functions are validated against published formulas and reference points, not against a third-party color-managed application.
