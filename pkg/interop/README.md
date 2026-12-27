# Interchange

## Rotations

The [BVH adapter](bvh.blood) uses the [double-precision quaternion product](../math/README.md) to compose a parent rotation with each local pose. The conjugate removes a unit parent rotation when returning to local space. The [Euler conversion](gltf_bvh.blood) applies channels in the declared order.

## PNG

Use [`PngCodec.encode_rgba8`](png.blood) for pixels that already have a display transform. The input must contain four bytes per pixel in row order. The encoder uses `std.compress.deflate` and always writes 8-bit RGBA (PNG color type 6). It preserves the alpha channel on opaque frames and preserves RGB values under zero alpha.

The linear-image encoder quantizes normalized samples without applying a transfer curve. Out-of-range samples fail. The [decoder](png.blood) checks the Floki profile and bounds decompression by the expected image dimensions.

Run `blood --frozen test pkg/interop/png_tests.blood` for round trips and malformed input checks. Encoders can choose different filters. Compare decoded pixels when checking image fidelity.

## OpenEXR

Use [`ExrCodec.inspect`](exr_reader.blood) to read the header and `decode_image` to validate the scanlines and load every named channel. [`encode_image`](exr_writer.blood) accepts the planes in any order and writes them in lexical order. The codec supports a single uncompressed OpenEXR v2 scanline part with contiguous chunks and full-resolution channels. Both line orders decode to rows starting at the signed data window minimum. Preserve the separate display window when exporting a crop.

- Store finite HALF and FLOAT values in `ExrPlane.samples`. HALF rounds to nearest with ties to even on output and rejects magnitudes above 65,504. FLOAT retains the full float32 bit pattern of finite samples.
- Store UINT values in `ExrPlane.integers`. Keep object IDs in this array through masking so adjacent values above 2²⁴ stay distinct.
- Set [`ExrColor.scene_linear(.AcesCg)`](exr_profile.blood) only for known linear AP1 samples. [`image.beauty(.AcesCg)`](exr.blood) requires a matching explicit color ID and floating R, G, B and A planes. It preserves associated values, including light at zero coverage. The [compositing guide](../../docs/compositing.md#connect-a-plate) shows how to pass them to the renderer.

The original `encode` and `decode` API uses origin-zero ACEScg RGBA HALF files with AP1 chromaticities. Legacy files can lack a color ID. The typed reader preserves that absence. Neither API performs a color conversion.

Run `blood --frozen test pkg/interop/exr_tests.blood pkg/interop/exr_profile_tests.blood pkg/interop/exr_malformed_tests.blood` to check the legacy layout, mixed samples and invalid files.

## Offline asset exchange

Use [GlbCodec](glb_reader.blood) for embedded GLB 2.0 assets, [StageCodec](stage.blood) for editable ABI 1 USDA layers with shot physics and [VdbCodec](volume_reader.blood) for sparse scalar OpenVDB grids. Inspect `GlbProjection.losses` before using room proxies. The [profile guide](../../docs/interop.md) explains the limits, CPU tests and paired UsdVol export.
