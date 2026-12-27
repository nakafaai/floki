# GPU programs and devices

The [GPU manifest](package.blood) uses the Blood `abi` package to derive HLSL declarations for the scalar scene, surface and light records. The [active driver](driver.blood) handles device sessions. The [optional Vulkan backend](vulkan/README.md) has its own build and runtime requirements. The APIs below generate new programs offline. Device execution requires a separate integration test.

## Compile a typed shader graph

Build a [`ShaderGraph`](ir.blood) with stable node IDs and ordered input ports. Call `compile(output)` to check every node and produce an immutable instruction sequence. Source order does not affect the result. Duplicate or missing IDs, cycles, dead nodes, type mismatches and invalid constant arithmetic fail before source generation.

- `program.reference(parameters, extent, samples)` computes a [CPU reference](ir_eval.blood). Use zero unused components and normalized directions.
- `program.uniforms(parameters, extent)` writes a [common layout](ir_layout.blood). A 16-byte header precedes 16-byte float4 slots and 64-byte row-major matrices. The constant buffer is limited to 64 KiB.
- `program.slang()` emits [Slang source](ir_slang.blood) and a line-to-node map for the `flokiCompute` entry. Bind constants at slot 0, optional linear float4 samples at slot 1 and float4 output at slot 2. Dispatch 8 by 8 threads per group, rounding both image dimensions up.

Run `blood test pkg/gpu/ir_tests.blood` for arithmetic, layout and diagnostics without opening a device.

## Lower and inspect materials

[`VopGraph`](vop.blood) adds sRGB decoding, linear mixing and diffuse lighting. [`DiffuseMaterial.program()`](vop_surface.blood) separates the generated code from the tint, incoming irradiance, surface normal and light direction. Changing valid uniform values reuses the same source.

Use [`ShaderTarget.slang_args`](vop_targets.blood) in a fresh build directory. Check compiler success before calling [`program.inspect`](vop_artifact.blood) with the generated source, target, [reflection JSON](vop_reflection.blood) and artifact. This checks source consistency, entry point, bindings, layout and container structure. Retain the receipt with the compiler version and independent validator results. The receipt alone cannot establish that the compiler produced those bytes from that source.

SPIR-V uses version 1.6 and downstream validation. DXIL uses compute shader model 6.6 and also requires `dxv`. The Metal target emits MSL source. Run the Apple compiler and use real devices to verify shader execution and platform capabilities.

## Check the Vulkan kernel offline

The [NPR inspector](npr_dxil.blood) checks a separate, fixed kernel. Both sets of [Slang reflection](npr_layout.blood) must agree with the HLSL declarations derived from Blood records. The inspector checks dispatch dimensions, resource bindings, [SPIR-V](npr_spirv.blood) member offsets, array strides and ray queries, plus the member names, scalar types, offsets and stride in each DXC resource listing. The [build program](../../scripts/compile_slang.blood) compiles the returned C assertions against the native header and runs DXV on the binary.

Run `blood --frozen test pkg/gpu/npr_tests.blood` for parser tests with synthetic inputs. Follow the [Vulkan build guide](vulkan/README.md) to check actual compiler outputs on a Windows build host. Neither step opens a device.

## Inspect hardware support on Windows

With the [pinned compiler](../../workspace.blood), `blood --frozen test pkg/gpu/vk_probe_tests.blood pkg/gpu/vk_probe_native_tests.blood` checks the Vulkan ABI using CPU callbacks. The [Windows guide](../../docs/windows-probe.md#run-the-cpu-checks) covers the DXGI and NVENC tables. Running the entire GPU package on Windows or macOS also selects hardware tests.

The [Vulkan loader diagnostic](../../docs/vulkan-probe.md) tests device selection, allocation, queue submission and fence release on x64. Explicit hardware selection is required. The CPU tests use native callbacks with injected failures. They never submit work to Vulkan.

The [DXGI and NVENC diagnostic](../../docs/windows-probe.md) opens a D3D12 device and two concurrent encoder sessions to inspect capabilities. It does not encode frames. Each probe owns its loader references and releases them on ordinary failure. See the respective guides for exceptional cleanup and the exact native symbols.
