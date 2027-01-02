# Vulkan compute chains

The [Blood executor](../pkg/gpu/vk/compute/execute.blood) records storage uploads, dependent compute passes, barriers and selected final reads on one Vulkan command buffer. It uses the Windows x64 discrete Vulkan 1.4 profile from [inline ray queries](vulkan-query.md). The host checks device limits, push descriptors and the available heap budgets before allocating. A compute dispatch does not trace rays.

## Run the gas check

Use Blood 0.0.30, the built [CLI](../pkg/cli/README.md) and Slang 2026.24.2 with SPIR-V validation on PATH. Start PowerShell 7 in a fresh directory. The host writes the exact UTF-8 bytes from the build plans and starts the compiler. These steps need no device.

```powershell
$ErrorActionPreference = 'Stop'
foreach ($name in 'pyro-reaction','pyro-buoyancy','pyro-pressure') {
    $plan = floki shader-plan $name spirv | ConvertFrom-Json
    if ($LASTEXITCODE) { throw 'Plan failed' }
    Set-Content -LiteralPath $plan.input -Value $plan.source -Encoding utf8NoBOM -NoNewline
    $arguments = $plan.arguments
    slangc @arguments
    if ($LASTEXITCODE) { throw $name }
    floki shader-audit $name spirv .
    if ($LASTEXITCODE) { throw 'Audit failed' }
}
```

With a reserved device, choose the same ordinal as the [Vulkan probe](vulkan-probe.md). This example explicitly selects adapter zero. Run one command per disposable process.

```powershell
floki device-compute vulkan . --enable-hardware 0
if ($LASTEXITCODE) { throw 'Vulkan compute failed' }
```

The [calibration](../pkg/cli/shader/compute_pyro.blood) creates 72 cells with mixed ignition and a solid neighbor. It also supplies the [DirectCompute](direct-compute.md) case. The [Vulkan workload](../pkg/cli/vk/compute_chain.blood) dispatches reaction and buoyancy in sequence. It uploads a separate signed pressure stencil prepared by the CPU and keeps sixteen Jacobi iterations on the GPU. These two paths meet at the terminal readback. The Vulkan test ends before face projection, advection, obstacle heat exchange or a committed tick.

A second pressure problem has two neighboring cells. Its initial pressure is zero. Opposite right-hand sides of magnitude three and unit degree give impulses of +2 and -2 after the first pass. The second pass reverses the input and output buffers and produces +4/3 and -4/3. The [reader](../pkg/cli/vk/compute.blood) checks their binary32 words and six padding words exactly.

| Readback order | Size | Acceptance |
| --- | ---: | --- |
| Material after buoyancy | 1,152 bytes | Per component, absolute error at most `2e-6 * max(1, abs(reference))` |
| Lifted motion and dose | 1,152 bytes | Same finite bound |
| Final pressure stencil | 1,152 bytes | Same finite bound |
| Final pressure impulse | 1,152 bytes | Same finite bound |
| Two-cell control | 32 bytes | All eight words exact |

Expect 20 dispatches, 38 groups, 18,944 resident bytes including alignment, 7,360 bytes uploaded and 4,640 bytes read back. The observation includes the device, allocations, heap snapshots, three program identities, maximum scaled error, readback SHA-256 and 1,160 little-endian words. Compare the output words across builds. Free memory and other live heap observations can change between runs.

## Compose a chain

1. Supply one [VkProgram](../pkg/gpu/vk/compute/artifact.blood) per used kernel. Its source, reflection and module must all match the reviewed identities. Build every module from its own plan.
2. Declare [VkBuffer and VkDispatch](../pkg/gpu/vk/compute/plan.blood) values. Each buffer is a separate 256-byte-aligned range. Supply all its initial bytes or leave it empty for a future write. The executor owns binding zero for constants. Bind each remaining slot once, with distinct logical buffers per dispatch. Use `kernel.groups` to derive dispatch dimensions from the header.
3. Keep the two streams of each generation together. Alternate read and write buffers and keep pressure links fixed. FLIP correction consumes a potential from the host. A gather writes displacement, which must pass through the host collision sweep before a new scatter.
4. Name only written buffers in terminal `VkRead` ranges. Offsets and lengths are multiples of four. Ranges are concatenated in request order. An empty list skips download. Run `chain.validate()` for CPU admission.
5. Call `compute` with explicit adapter consent and a cancellation callback. A cancellation after submission waits for retirement. A pending fence requires process exit with no retry. Only a complete report may enter the numerical comparison.

The planner accepts up to ten programs, 32 buffers, 256 dispatches and 4,194,304 groups. One logical buffer can occupy at most 512 MiB. The resident limit is 768 MiB including padding. Up to 32 validation ranges can request a total of 128 MiB. Hardware limits can be lower.

For CPU tests run `blood --frozen test pkg/gpu/vk/compute/compute_tests.blood pkg/gpu/vk/compute/compute_native_tests.blood pkg/cli/vk/compute_tests.blood --engine native`. These tests use injected calls and in-memory files. The explicit device command supplies the hardware evidence.
