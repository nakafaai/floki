# GPU programs and devices

The [active driver](driver.blood) handles device sessions. The [optional Vulkan backend](vulkan/README.md) has its own build and runtime requirements. The APIs below generate new programs offline. Device execution requires a separate integration test.

## Compile a typed shader graph

Build a [`ShaderGraph`](ir.blood) with stable node IDs and ordered input ports. Call `compile(output)` to check every node and produce an immutable instruction sequence. Source order does not affect the result. Duplicate or missing IDs, cycles, dead nodes, type mismatches and invalid constant arithmetic fail before source generation.

- `program.reference(parameters, extent, samples)` computes a [CPU reference](ir_eval.blood). Use zero unused components and normalized directions.
- `program.uniforms(parameters, extent)` writes a [common layout](ir_layout.blood). A 16-byte header precedes 16-byte float4 slots and 64-byte row-major matrices. The constant buffer is limited to 64 KiB.
- `program.slang()` emits [Slang source](ir_slang.blood) and a line-to-node map for the `flokiCompute` entry. Bind constants at slot 0, optional linear float4 samples at slot 1 and float4 output at slot 2. Dispatch 8 by 8 threads per group, rounding both image dimensions up.

Run `blood test pkg/gpu/ir_tests.blood` for arithmetic, layout and diagnostics without opening a device.
