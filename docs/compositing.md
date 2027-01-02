# CPU compositing in scene-linear AP1

Use the [composition graph](../pkg/render/comp/graph.blood) to combine linear image plates, masks and effects in `floki_render`. Every operation runs on the CPU. The output is a signed-window `CompFrame` of associated, scene-linear AP1 samples. Preserve this frame as the master. Apply a display view to a separate buffer.

## Start with two pixels

The following Blood test uses `floki_core` and `floki_render`. The first sample has half coverage and a red value above one. The second has a hidden green value under zero coverage. After the merge, the red highlight and negative blue survive, and the second pixel shows the background.

```blood
namespace example_comp

test "compose two scene-linear samples over gray" {
    let canvas = floki_render.CompWindow {
        x: -1, extent: floki_core.Extent { width: 2, height: 1 },
    }
    let plate = floki_render.CompPlate {
        window: canvas, profile: "lin_ap1_scene", alpha: .Straight,
        pixels: [
            floki_core.RgbaF32 { r: 4.0, g: 0.0, b: -0.5, a: 0.5 },
            floki_core.RgbaF32 { r: 0.0, g: 8.0, b: 0.0, a: 0.0 },
        ],
    }
    let gray = floki_core.RgbaF32 { r: 0.25, g: 0.25, b: 0.25, a: 1.0 }
    let graph = floki_render.CompGraph {
        canvas, plates: [plate], output: 2,
        nodes: [.Plate(0), .Solid(gray), .Merge { front: 0, back: 1, mode: .Over }],
    }
    let program = floki_render.CompProgram.compile(move graph)?
    let t = floki_core.TimeNs { value: 0 }
    let full = program.render(t, .Full)?
    assert full.frame.pixels[0] == floki_core.RgbaF32 {
        r: 2.125, g: 0.125, b: -0.125, a: 1.0,
    }
    let right = floki_render.CompWindow {
        x: 0, extent: floki_core.Extent { width: 1, height: 1 },
    }
    let work = program.inspect(t, .Tile(right))?
    assert work.requests.len() == 3 && work.peak_pixels == 3
    let tile = program.render(t, .Tile(right))?
    assert tile.frame.pixels[0] == gray && tile.frame.pixels[0] == full.frame.pixels[1]
}
```

The graph takes ownership of its arrays when compiled. Keep the resulting program for repeated renders at different times and crops. Compile a new graph after editing its inputs. Calls share no mutable playhead, previous frame or tile cache.

## Connect a plate

A [window](../pkg/render/comp/pixels.blood) starts at signed pixel center `(x, y)`. X increases rightward and Y downward. The last center is `(x + width - 1, y + height - 1)`. Supply exactly `width * height` samples, left to right and top to bottom. A smaller source window is transparent elsewhere. Operations see transparent black outside the working canvas. Include overscan in the canvas before applying transforms or filters, then request the display crop.

For the [profiled EXR reader](../pkg/interop/exr/codec.blood), use a caller that can already access both packages. The bridge below accepts the explicit ACEScg profile and preserves the data window origin. The caller retains the original metadata and data planes. The render package only consumes core values.

```blood
namespace example_comp

pub fn ap1_plate(image: floki_interop.ExrImage)
    -> floki_render.CompPlate fails { floki_core.FlokiError } {
    let profile: floki_interop.ExrProfile = .AcesCg
    let beauty = image.beauty(profile)?
    let data = image.metadata.data_window
    let window = floki_render.CompWindow {
        x: data.min_x, y: data.min_y, extent: beauty.extent,
    }
    let pixels = std.mem.replace(mut beauty.pixels, Vec.new<floki_core.RgbaF32>())
    floki_render.CompPlate {
        window, profile: profile.interop_id(), alpha: .Premultiplied, pixels,
    }
}
```

- Keep the data and display windows separate. Pass the decoded data coordinates even for files stored in decreasing scanline order. Preserve pixel aspect, line order, channel types and color metadata alongside the master for export. The compositor operates in pixel units.
- Use `lin_ap1_scene` only for confirmed linear AP1 samples. Convert other color spaces upstream. A missing profile, primaries alone and a compression hint do not establish the transfer function.
- Keep packed RGBA8 previews separate. The renderer's `ReferenceFrame.rgba` is a byte buffer and cannot be passed directly as an AP1 plate.
- Pass each UINT ID plane as `CompIds` with its original `integers` and window. `IdMask` compares exact 32-bit words. Missing samples never match, even for ID zero. Depth, motion, normals and other data planes stay outside the RGB path.
- Provide finite RGB and coverage in `[0, 1]`. The compositor rejects out-of-range alpha even when a file can carry it. A straight plate is associated once at compile time. `Solid` and `CompFrame` already use associated RGBA.

### Coverage and light

For ordinary associated color, `RGB = alpha * straightRGB`. The over operation computes `front + (1 - front.a) * back` for RGB and alpha. Keep negative color and HDR radiance throughout the stack. Mask and key operations bound their own coverage factors.

`comp_convert_alpha` clears hidden straight RGB at exactly zero coverage. Associated RGB at zero coverage represents additive light. It survives the linear merge, but a straight representation would lose it. Conversion to straight, a `Look` node and a display view therefore reject that case. Merge emission onto a covered background or keep it in a separate lighting plane first. Positive alpha uses double-precision division without an epsilon cutoff. A result outside finite float32 fails.

## Build the graph

Node IDs are zero-based offsets into `nodes`. References may point in either direction. A fixed scheduling order resolves shared producers, and compilation rejects a cycle even in a disconnected subgraph. Resource indices address their respective arrays. The program renders only the ancestors of `output`.

| Node | Behavior |
| --- | --- |
| `Plate`, `Solid` | Read a cropped input or fill the canvas with associated RGBA. |
| `Merge` | Read `front` over `back` in the specified order. `Over`, `Multiply` and `Screen` use union coverage. `AddLight` sums RGB and keeps the back coverage. |
| `Layer` | Parent an entire subgraph, remap time, transform the associated samples with bilinear interpolation and apply opacity. Each layer has its own resampling boundary. |
| `IdMask`, `Roto` | Produce white associated coverage from a UINT equality test or a closed animated contour. |
| `Matte` | Multiply all four source channels by alpha or AP1 luminance, optionally inverted. Luminance uses associated RGB once, clamped to the coverage range before inversion. Use `InvertedAlpha` for a holdout. |
| `Grade` | Apply a scalar gain and a row-major 3 by 3 matrix, then add `alpha * lift`. The matrix and gain also affect additive light. |
| `Look` | Sample a scene look in straight space and reassociate the result. Explicitly choose `Reject` or `Clamp`. |
| `Blur`, `Glow` | Use normalized separable box, tent or Gaussian taps. Glow extracts excess associated luminance above its threshold, scales the filtered light and preserves coverage. |
| `Key` | Compute straight AP1 distance from the key color and smoothly vary retained coverage from zero at the inner radius to full at the outer radius. Zero-alpha light passes through. |
| `Displace` | Sample at `(x + dx, y + dy)` using a separate `CompField` of pixel offsets. Outside its window, the offset is zero. |

### Check a masked grade

For a small end-to-end check, load a signed EXR data window with associated RGB and a UINT `object.ID` plane. Apply `Grade` with gain 2 to the plate. Use an `IdMask` selecting 16,777,217 as the mask for a `Matte` in `.Alpha` mode on the graded plate, then merge the result over opaque 0.25 gray.

| Input ID | Associated input RGBA | Expected output RGBA |
| --- | --- | --- |
| 16,777,216 | (84000, 1, 1, 1) | (0.25, 0.25, 0.25, 1) |
| 16,777,217 | (2, -0.25, 0.25, 0.5) | (4.125, -0.375, 0.625, 1) |
| 16,777,217 | (1, 0, 0, 0) | (2.25, 0.25, 0.25, 1) |

Use FLOAT for red to carry 84000. Converting the IDs to float32 would make the first two IDs indistinguishable. The last row tests additive light at zero coverage. Apply a display LUT only after the merge.

### Parent space and time

[Layer controls](../pkg/render/comp/transform.blood) use integer pixel centers. Scale about the pivot, rotate clockwise in degrees, then translate. Negative scale mirrors a layer. Each parent samples its own properties before requesting the child at

```text
source_ns + floor((parent_ns - start_ns) * rate_num / rate_den)
```

A negative rate reverses time. A zero numerator freezes it. A `CompValue` is a constant, an absolute-time ramp in units per second or an index into `curves`. Keys must be strictly ordered. Each key chooses hold, linear or smoothstep interpolation until the next key. Outside a curve, its nearest endpoint holds. Nested layers can reference the same child at different local times.

### Animated masks

A [mask](../pkg/render/comp/mask.blood) is one closed cubic Bézier contour with an even-odd fill. Use stable, distinct point IDs in the same order on every key. Handles are offsets from the anchor. The incoming and outgoing handles interpolate with the anchor. The current key's `occluded` flag appears on the corresponding inspection request. Geometry continues to interpolate behind an occluder. Use a separate matte to cut the covered region.

Positive expansion grows the contour. Negative expansion contracts it. Feather is the total linear transition width in pixels. The CPU evaluator subdivides each cubic to a control-hull distance of at most 1/32 pixel from the finite chord. A fixed 4 by 4 subpixel grid estimates coverage in the edge band. Thin details smaller than the grid can be missed. Compose multiple contours as separate masks.

## Calibrate color once

The [LUT API](../pkg/render/comp/lut.blood) accepts a uniform, bounded three-dimensional lattice over straight AP1 RGB. Each channel has its own finite lower and upper endpoint. Both endpoints are included. `CompLut.from_samples` consumes exactly `edge³` finite RGB triples in red-fastest order, then green, then blue. `CompLut.bake` samples a pure Blood function at those vertices. Runtime interpolation is trilinear.

This illustrative view maps the interval `[-1, 7]` linearly into `[0, 1]`. It is a synthetic proof transform with no monitor calibration.

```blood
namespace example_comp

pub fn preview_lut() -> floki_render.CompLut fails { floki_core.FlokiError } {
    let spec = floki_render.CompLutSpec {
        edge: 17,
        low: floki_core.LinearRgb { r: -1.0, g: -1.0, b: -1.0 },
        high: floki_core.LinearRgb { r: 7.0, g: 7.0, b: 7.0 },
        revision: "linear-proof-v1", purpose: .Display, output_space: "proof-linear",
    }
    floki_render.CompLut.bake(move spec) { c =>
        floki_core.LinearRgb {
            r: (c.r + 1.0) / 8.0, g: (c.g + 1.0) / 8.0, b: (c.b + 1.0) / 8.0,
        }
    }?
}
```

1. Choose `SceneLook` for AP1-to-AP1 processing and set the output space to `lin_ap1_scene`. Choose `Display` and a different explicit output label for a terminal view. An in-graph look rejects a display LUT.
2. Record the processor configuration, version, domain, interpolation, output encoding and independent reference chart with the bake. Use a stable revision string that identifies the configuration. `digest()` commits to the algorithm version, edge, revision, output label, bounds and float32 sample bits.
3. Before use, compare the pinned digest and independent straight-RGB control pairs with `lut.verify(pinned, chart.view_of(), tolerance)?`. Supply a finite nonnegative absolute channel tolerance. The result is the maximum absolute channel error. Invalid or out-of-domain controls, a different digest or an error above tolerance fail verification. A finite chart checks those swatches only.
4. Choose `Reject` to fail on an out-of-domain input. `Clamp` projects each offending channel to the nearest calibrated endpoint. It never extrapolates or clips the output to a nominal display range. `CompResult.clamped_samples` counts clipped samples across evaluated look nodes, including halos. `CompView.clamped_pixels` counts clipped display pixels.
5. Call `frame.display(lut, .Reject)?` for a separate, straight-RGBA view. Store its output label and LUT digest. Keep the unmodified linear master for further compositing.

An externally baked transform can come from an authorized color pipeline. This API has no OCIO configuration parser, processor selection, built-in AgX table, automatic gamut conversion or claim of matching a specific third-party view. A uniform lattice can miss a steep transfer curve. Increase the sampling density or narrow the calibrated domain and verify again before using that bake.

## Check a tile against the master

`program.inspect(time, area)?` returns the [execution schedule](../pkg/render/comp/plan.blood), including each node's local time and requested window. Requests for the same node and time share one bounding rectangle. The [filter passes](../pkg/render/comp/filter.blood) accumulate tap weights in a fixed order with transparent padding. X and Y support accumulate through successive effects. Bilinear transforms project tile corners into source space, and displacements expand the source by the field's maximum absolute offsets rounded up.

- Use `.Full` as a control. Every reachable job evaluates the entire canvas. This can surface an invalid sample that a tile never reads.
- Use `.Tile(window)` for a nonempty subwindow of the canvas. Compare the returned pixels at their absolute coordinates. The result contains no halo. Conservative support may include samples beyond the visible crop.
- `peak_pixels` counts live intermediate and result RGBA samples including the horizontal filter buffer. Multiply by 16 for their payload bytes. Budget separately for source arrays, LUTs, masks, schedules and allocator overhead. The executor frees each producer at its last use.

### Bounds

| Resource | Accepted range |
| --- | --- |
| Windows | At most 67,108,864 pixels. All sample coordinates must lie strictly between -1,073,741,823 and 1,073,741,823. |
| Graph | Up to 4,096 nodes and 4,096 entries in each resource array. At most 8,192 distinct node and time requests per render. |
| Live RGBA samples | At most 67,108,864, equivalent to 1 GiB of payload. A smaller tile may fit when a full render exceeds this limit. |
| Clock | Absolute times through ±2⁵² ns. Numerator magnitude at most 1,000,000. Denominator from 1 through 1,000,000. |
| Properties | Up to 65,536 keys per scalar curve. Scale magnitude from 10⁻⁶ through 10⁶, opacity from zero through one. Maximum magnitudes of 1,073,741,823 pixels per pivot coordinate, 2,147,483,648 pixels per translation axis and 3,600,000 degrees of rotation. |
| Mask | 1 to 4,096 keys with 3 to 1,024 knots each and at most 65,536 knots total. At most 8,192 flattened segments and 16 subdivision levels. Feather width and expansion magnitude through 65,536 pixels. |
| Filter and displacement | Integer radii from zero through 256 pixels per axis. The Gaussian radius is three standard deviations. Maximum absolute displacement of 65,536 pixels per axis. |
| LUT | Edge from 2 through 65. Revision and output labels from 1 through 256 UTF-8 bytes. Up to 65,536 reference swatches. |

## Run the focused checks

From the workspace root with the locked Blood toolchain, run the focused files in the render package.

```sh
blood --frozen test pkg/render/comp/pixels_tests.blood pkg/render/comp/lut_tests.blood pkg/render/comp/transform_tests.blood
blood --frozen test pkg/render/comp/graph_tests.blood pkg/render/comp/plan_tests.blood pkg/render/comp/render_tests.blood
blood --frozen test pkg/render/comp/filter_tests.blood pkg/render/comp/mask_tests.blood pkg/render/comp/tiles_tests.blood
```

The [tile controls](../pkg/render/comp/tiles_tests.blood) compare float32 bits for every channel across overlapping crops, one-pixel requests, animated masks, distortion, filters and nested layer seeks. The [color controls](../pkg/render/comp/lut_tests.blood) include a pinned lattice and a synthetic 5 by 5 by 5 cube. For the latter, the reference digest covers 68 RGB swatches processed by FFmpeg 9.0.2 with trilinear interpolation in planar float32. Running the test only requires Blood. These checks establish no GPU, cross-platform or external color-configuration parity.
