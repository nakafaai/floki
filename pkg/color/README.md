# Floki color foundation

`floki_color` is Floki's zero-host-capability (`caps: []`) Pure Blood cinema color core ([ADR 0006](../../docs/adr/0006-cinema-core-pure-blood.md)). Its [manifest](package.blood) depends only on `floki_core` (`LinearRgb`, `FlokiError`) and `floki_math` (canonical `floki_math.Mat3` 3x3 color matrices), with zero FFI, file I/O, or third-party libraries.

## Module map

| Module | Key exports | Responsibility |
| --- | --- | --- |
| [`spaces.blood`](spaces.blood) | `Vec3`, `ColorSpace`, `adapt_bradford`, `transform_rgb`, `convert_space`, `ColorSpace.matrix`, `matrix_f32_rows` | Six linear spaces (`Srgb`, `Rec709`, `DisplayP3D65`, `Rec2020`, `AcesCg`, `Aces2065_1`), Bradford D60/D65 adaptation on `floki_math.Mat3`, and `[f32; 9]` GPU rows |
| [`transfer.blood`](transfer.blood) | `Transfer`, `srgb_*`, `rec709_*`, `pq_*`, `hlg_*`, `linear_to_xyz`, `xyz_to_linear` | IEC 61966-2-1 sRGB, continuous-knee BT.709-6 OETF/inverse, ST 2084 PQ (`10000 cd/m^2`), and BT.2100 HLG |
| [`agx.blood`](agx.blood) | `AgxLook` (`.Base`, `.Punchy`), `agx_log_encode`, `agx_contrast`, `agx_look`, `agx_inset`, `agx_outset`, `agx_formation` | Minimal analytic Rec.2020 AgX formation (16.5-stop log window, degree-6 sigmoid, Punchy CDL, 2.4 linearize + outset) |
| [`aces.blood`](aces.blood) | `aces_fitted` | Stephen Hill's 5-decimal rational fit to ACES 1.x SDR-video RRT+ODT in linear sRGB (D65) |
| [`filmic.blood`](filmic.blood) | `Filmic` (`.Aces`, `.Agx`), `DisplayGamut`, `Filmic.map` | Exposed AP1 to bounded D65 display-linear RGB keeping the OKLab hue ray; display encoding stays separate |
| [`view.blood`](view.blood) | `View`, `View.apply`, `aces_filmic_preview`, `PQ_REFERENCE_WHITE_NITS` (`203.0`) | Nine terminal display views mapping straight scene-linear AP1 (D60) to `[0, 1]` encoded display RGB |
| [`gamut.blood`](gamut.blood) | `Chromaticity`, `GamutHull`, `Oklab`, `gamut_hull`, `unit_gamut_contains`, `space_to_oklab`, `compress_gamut` | CIE xy triangle hulls, Ottosson OKLab transforms (Bradford D65), and 32-step OKLCH chroma bisection into `[0, 1]^3` |
| [`bake.blood`](bake.blood) | `LatticeSpec`, `Lattice`, `CurveSpec`, `CurveLut`, `LatticeOutside` | Bounded 3D (`2..=65`, red-fastest) and 1D (`2..=65`) AP1 LUT baking, trilinear/linear sampling, SHA-256 digests |
| [`config.blood`](config.blood), [`config_parse.blood`](config_parse.blood) | `ColorConfig`, `Transform`, `TransformChain`, `parse_color_config`, `apply_chain`, `apply_look`, `role_space` | ASCII YAML-subset parser (`<= 256 KiB`, `<= 8192` lines, depth `<= 16`) and closed-form RGB evaluator (`config_parse.blood` is private lexer/AST) |
| [`lut_io.blood`](lut_io.blood) | `cube3d_write`/`read`, `cube1d_write`/`read`, `spi1d_write`/`read` | Pure ASCII codecs (`<= 16 MiB`, size `2..=65`) round-tripping `Lattice` and scalar `CurveLut` with exact `f32` text |

### `filmic.blood`

Call [`Filmic.map`](filmic.blood) with straight, exposed scene-linear AP1 and a `DisplayGamut` (`.Rec709`, `.DisplayP3`, or `.Rec2020`). The result is bounded D65 display-linear RGB; apply the delivery transfer function once afterward. Existing encoded `View` transforms keep their calibration.

- `.Aces` follows the [ACES 2 rendering order](https://docs.acescentral.com/system-components/output-transforms/technical-details/rendering-overview/) with an analytic SDR response (Michaelis-Menten shoulder and quadratic toe mapping 18% gray to 10% white), using OKLab instead of Academy JMh with no HDR mastering controls.
- `.Agx { look: .Base }` and `.Agx { look: .Punchy }` reuse `agx.blood`, bending peaks above 2 into the log window and extending values below `0.001` linearly to black; formation sets lightness and chroma while the scene supplies hue.

Both paths use Bradford adaptation and compress toward neutral on the original [OKLab](https://bottosson.github.io/posts/oklab/) hue ray. [`filmic_tests.blood`](filmic_tests.blood) checks the gray ramp through 1000 and seven saturated colors (`0.5..100`); [`../gpu/post/tonemap_tests.blood`](../gpu/post/tonemap_tests.blood) compares 45 binary64 swatches against the float shader with no device.

## Provenance and contracts

- **Spaces and transfers:** Primaries and white points follow IEC 61966-2-1 sRGB, BT.709-6, Display P3-D65, BT.2020-2 (D65 `(0.3127, 0.3290)`), ACES S-2014-004 AP1, and ST 2065-1 AP0 (D60 `(0.32168, 0.33767)`), with Bradford (1997) adaptation. `srgb_*`/`rec709_*` extend through 0 and above 1 (`rec709_eotf` inverts the camera OETF, not BT.1886); `pq_*` (ST 2084) and `hlg_*` (BT.2100-2, round-trip `<= 1e-6`, no OOTF) clamp to `[0, 1]`.
- **AgX, ACES, and views:** `agx_formation` implements Troy James Sobotka's AgX (SB2383) Rec.2020 inset/log window (`-12.47393..4.026069` EV, Blender 4.0 / `AgXBaseRec2020.py`), Filament's outset matrix, the three.js degree-6 sigmoid fit to `AgX_Default_Contrast.spi1d` (RMS `0.00266`, max `0.00577`), and Punchy CDL (power `1.35`, sat `1.4`). `aces_fitted` uses Stephen Hill's `BakingLab/ACES.hlsl` fit. `View.apply` covers `.Srgb`, `.Rec709`, `.AcesFilmicPreview` (Narkowicz 2015), `.Agx`, `.AgxPunchy`, `.AcesFitted`, `.DisplayP3`, `.Rec2020Hlg`, and `.Rec2020Pq` (`1.0 = 203 cd/m^2`, BT.2408).
- **Gamut, LUTs, and config:** OKLab uses Ottosson's 2020 D65 matrices (`<= 1e-12` round-trip). `Lattice`/`CurveLut` hash domain tags (`floki.ap1.trilinear.v1` / `floki.ap1.curve1d.v1`), shape, revision (`1..=256` B), bounds, and `f32` bits with SHA-256. `config.blood` parses an OpenColorIO-inspired ASCII subset (`version: 1`) with closed-form `matrix`, `exponent`, `log`, `log_affine`, `cdl`, `clamp`, `builtin_matrix`, `builtin_transfer`, `colorspace`, `group`, plus unresolved `lut1d`/`lut3d` references for callers using `lut_io.blood` (`.cube` 3D or equal-triple 1D; single-component `.spi1d` `Version 1`).

## Example

```blood
let spec = floki_color.LatticeSpec {
    edge: 3, low: floki_core.LinearRgb { r: 0.0, g: 0.0, b: 0.0 },
    high: floki_core.LinearRgb { r: 1.0, g: 1.0, b: 1.0 }, revision: "identity-cube",
}
let cube = floki_color.Lattice.bake(move spec) { c => c }?
let (view, clipped) = cube.sample(floki_core.LinearRgb { r: 0.5, g: 0.25, b: 0.75 }, .Reject)?
let graded = floki_color.View.apply(.Agx, floki_color.Vec3.new(0.18, 0.18, 0.18))
let mapped = floki_color.compress_gamut(
    .Srgb, floki_color.convert_space(.AcesCg, .Srgb, floki_color.Vec3.new(1.0, 0.0, 0.0))
)
```

## Limits

- `agx.blood` is minimal analytic AgX, not Blender 4.x's 3D LUT pipeline (no guard rails, HSV hue-mix, or `57^3` LUT). `aces_fitted` is the ACES 1.x fit, `.AcesFilmicPreview` is the Narkowicz fit, and `Filmic.Aces` uses OKLab rather than Academy JMh; no ACES 2.0 CTL or ACES 1.3 RGC is included.
- PQ/HLG are transfer curves only (no BT.2390, HLG OOTF, HDR10 metadata, or configurable `.Rec2020Pq` peak). `View.apply` hard-clips to `[0, 1]`; call `compress_gamut` beforehand for hue-preserving compression (OKLCH bisection assumes a star-shaped slice and degrades near black/white for out-of-range lightness).
- `config.blood` is a strict ASCII subset (no flow mappings, anchors, tags, block scalars, expressions, `.clf`/ICC, or file I/O; `lut1d`/`lut3d` fail with `FlokiError.Unsupported` on evaluation). `lut_io.blood` rejects independent-channel 1D `.cube`, multi-component `.spi1d`, `LUT_*_INPUT_RANGE`, and binary/EXR LUTs.
- All routines are deterministic CPU references checked against published constants and pinned swatches in [`calibration_tests.blood`](calibration_tests.blood) and [`gamut_tests.blood`](gamut_tests.blood), not external renderers.

## Verification

```sh
blood --frozen test pkg/color
```

Covers [`color_tests.blood`](color_tests.blood), [`calibration_tests.blood`](calibration_tests.blood), [`filmic_tests.blood`](filmic_tests.blood), [`gamut_tests.blood`](gamut_tests.blood), [`config_tests.blood`](config_tests.blood), and [`lut_io_tests.blood`](lut_io_tests.blood).
