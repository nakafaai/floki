# Image interchange

Use [`PngCodec.encode_rgba8`](png.blood) for pixels that already have a display transform. The input must contain four bytes per pixel in row order. The encoder uses the Blood `image.png` row filters and compressor and always writes 8-bit RGBA (PNG color type 6). It preserves the alpha channel on opaque frames and preserves RGB values under zero alpha.

The linear-image encoder quantizes normalized samples without applying a transfer curve. Out-of-range samples fail. The [decoder](png.blood) checks the Floki profile and bounds decompression by the expected image dimensions.

Run `blood --frozen test pkg/interop/png_tests.blood` for round trips and malformed input checks. Encoders can choose different filters. Compare decoded pixels when checking image fidelity.
