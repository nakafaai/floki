# Resident DirectCompute passes

Use [`DxComputeBatch`](../pkg/gpu/dx_compute.blood) to submit FLIP pressure projection and marker transfer, compact Pyro fields, dual-quaternion skinning and texture baking on one Windows x64 adapter. The queue accepts initial conditions and returns the final streams named in its schedule. A skinned occluder can feed the bake directly. The [DXR ray query](dxr-query.md) remains a separate command.

## Compile and verify offline

Build the [CLI](../pkg/cli/README.md) with Blood 0.0.30. Use PowerShell 7 with the CLI and the reviewed Slang 2026.24.2 distribution on PATH, including DXC and DXV 1.10.2611.19. Start in an empty directory. Each build has its own output folder. The CLI has no process capability. The build host runs the tools in the argument vector.

```powershell
$ErrorActionPreference = 'Stop'
$plans = floki direct-compute plan | ConvertFrom-Json
if ($LASTEXITCODE -ne 0 -or $plans.Count -ne 19) { throw 'Plan failed' }
foreach ($folder in 'first','second') {
    New-Item -ItemType Directory -Path $folder | Out-Null
    Push-Location $folder
    try {
        foreach ($plan in $plans) {
            Set-Content -LiteralPath $plan.input -Value $plan.source -Encoding utf8NoBOM -NoNewline
            $arguments = $plan.arguments
            slangc @arguments
            if ($LASTEXITCODE -ne 0) { throw $plan.input }
            dxv $plan.artifact
            if ($LASTEXITCODE -ne 0) { throw $plan.artifact }
            dxc -dumpbin $plan.artifact > "$($plan.artifact).txt"
            if ($LASTEXITCODE -ne 0) { throw 'Disassembly failed' }
        }
        floki direct-compute audit . > audit.json
        if ($LASTEXITCODE -ne 0) { throw 'Admission failed' }
    } finally {
        Pop-Location
    }
}
foreach ($plan in $plans) {
    foreach ($file in $plan.input,$plan.reflection,$plan.artifact) {
        if ((Get-FileHash "first/$file").Hash -ne (Get-FileHash "second/$file").Hash) {
            throw "Builds disagree on $file"
        }
    }
}
floki direct-compute oracle all > oracle.json
if ($LASTEXITCODE -ne 0) { throw 'CPU oracle failed' }
```

`audit` checks the complete set of nineteen artifacts. `run` reads only the programs returned by `plan.kernels()` for its selected case. Preserve the exact emitted string, including whether it ends with a newline. An added byte order mark or an extra line ending changes its identity.

The [kernel registry](../pkg/gpu/dx_compute_kernels.blood) declares the entry point, register numbers and access modes. The original seven [fluid plans](../pkg/cli/fluid_shader.blood) and [bake kernel](../pkg/gpu/bake_slang.blood) retain their emitted source. The other eleven programs cover pressure initialization, reduction, correction checks, inter-pass conversion and mesh deformation. All use 64 by 1 by 1 threads, space zero, one `b0` constant record and structured buffers.

[Admission](../pkg/gpu/dx_compute_shader.blood) checks the source, complete reflection JSON and DXIL against [BLAKE3 pins](../pkg/gpu/dx_compute_pins.blood). Whitespace changes in the JSON change its pin. The checker verifies both global layouts, the used entry bindings, the DXBC part table, CS 6.6, the DXIL bitcode header, PSV entry, group size, register ranges, resource kinds and flags. The module owns the same executable bytes passed to pipeline creation.

For an intentional compiler or kernel change, review both disassemblies before refreshing pins. Inspect the resource table, output stores, group barriers and calculation for every changed program. The four reduction programs must synchronize all 64 lanes, including incomplete groups. See [Slang compilation](https://shader-slang.org/slang/user-guide/compiling.html), [reflection](https://shader-slang.org/slang/user-guide/reflection.html) and the [DXC validation records](https://github.com/microsoft/DirectXShaderCompiler/blob/main/include/dxc/DxilContainer/DxilPipelineStateValidation.h). Offline admission establishes no device result.

## Submit a batch

1. Obtain a `DxComputeModule` for each required program with `DxComputeKernel.inspect`. The library also accepts the complete reviewed set. Duplicate or missing programs fail before opening a device.
2. Fill the optional fields of `DxComputeBatch`. Call `batch.plan(budget)` and inspect `plan.schedule()`. The typed builders derive buffer lengths, dispatch dimensions, state transitions and non-overlapping readback ranges. Empty batches fail. No public method accepts a raw address, arbitrary shader text or a partial command list.
3. In a disposable process provide `std.Unsafe`, `floki_gpu.DxProbeWindows`, `floki_gpu.DxComCalls`, `floki_gpu.DxQueryCalls` and `floki_gpu.DxComputeCalls`. Pass a [request](../pkg/gpu/dx_query.blood) with `allow_hardware: true`, the chosen DXGI index, the budget and a timeout to [`compute_windows(request, move plan, modules)`](../pkg/gpu/dx_compute_windows.blood). The default request fails at `Disabled`. There is no alternate adapter or software fallback.
4. Use `report.output(which)` to borrow a terminal byte range. The report retains the adapter PCI IDs and LUID, shader model, fence value, exact shader identities, schedule and one little-endian readback. The stream order follows the named ranges. For a texture packet, pass the texel range to [`BakeDispatch.finish`](../pkg/render/bake_dispatch.blood) before using its filtered maps.

The [device path](../pkg/gpu/dx_compute_device.blood) requires feature level 12.0 and shader model 6.6. It creates a COMPUTE queue, allocator and list with the base D3D12 interfaces. Each unique program has one pipeline and root signature per batch. Root parameter zero contains four or sixteen 32-bit constants. Subsequent parameters are [root SRVs or UAVs](https://learn.microsoft.com/en-us/windows/win32/direct3d12/using-descriptors-directly-in-the-root-signature), with register numbers taken from the program, including gaps. These descriptors have no hardware range metadata. Packet checks therefore precede buffer creation.

The [planner](../pkg/gpu/dx_compute_graph.blood) counts each committed resource independently, rounded up to 64 KiB, including a single upload and a single readback. Every buffer and each combined staging region is limited to 4 GiB. Set current use and reserve in `Budget` to cover other occupants. The total excludes driver and pipeline overhead. Measure actual VRAM consumption separately.

The [recorder](../pkg/gpu/dx_compute_commands.blood) copies initial bytes once into default heaps. It inserts [transitions and UAV barriers](https://learn.microsoft.com/en-us/windows/win32/direct3d12/using-resource-barriers-to-synchronize-resource-states-in-direct3d-12) for dependencies, including UAV reads of the old field before later writes. No intermediate field is mapped. Only after every dispatch does the list copy the named terminal buffers. A fresh fence at one, a bounded event wait and a device-removal check precede the sole readback mapping. The timeout covers the event wait, from 1 to 60,000 ms. Supervise the process separately for blocked driver calls. On `retained_in_flight`, exit the process immediately. Completion is unresolved and the host retains the event, libraries and COM objects.

## Packet contracts

### FLIP

Transfer only `uniforms`, `cells`, `ranges` and `markers` from [`FlipDispatch`](../pkg/physics/flip_dispatch.blood), together with the original pressure iteration cap and divergence limit. The dispatch helper also computes a comparison solution for diagnostics. Neither its pressure vector nor any reference field is an input to this queue.

[Scatter](../pkg/physics/flip_kernels.blood) writes the unconstrained and forced X, Y, Z MAC lattices in X-Z-Y storage order. The [projection](../pkg/gpu/dx_compute_pressure.blood) assembles the negative divergence and diagonal, initializes zero potential and applies the original pressure-product entry to each conjugate-gradient direction. The preconditioner divides by the open-face count for each row. See [Bridson and Müller-Fischer on pressure projection](https://www.cs.ubc.ca/~rbridson/fluidsimulation/). Separate reductions evaluate the preconditioned residual and curvature. The two reduction trees are reused across iterations. The high two words of the updated summary are zero after every row satisfies half the requested tolerance and no numerical fault remains. [D3D12 predication](https://learn.microsoft.com/en-us/windows/win32/direct3d12/predication) can then suppress subsequent solver dispatches. Schedule counts are recorded upper bounds.

Correct always applies the resulting impulse. An independent pass measures the actual corrected flux at the active cells. The four floats of `flip-divergence` are initial squared flux sum, final squared flux sum, maximum absolute remaining flux and a fault flag. If the recurrence exceeds half the requested tolerance on the last allowed iteration, the update sets the fault flag. A nonzero flag, an inconsistent squared sum or a peak divided by cell width above the requested limit fails the submission. Binary32 may fail a tight limit even when binary64 succeeds. The queue never relaxes that limit.

Gather returns `flip-markers` with displacement in metres, marker volume, blended velocity and a zero lane. A zero-marker window instead returns `flip-faces` and skips Gather. This is the existing single CFL-safe transfer interval. Swept collision, remapping, film exchange and clock advancement remain separate operations.

### Pyro

Take the validated reaction header, material and motion rows and compact links from [`PyroDispatch`](../pkg/physics/pyro_dispatch.blood). The reviewed programs use the default material configuration and assume no thermal wall exchange between reaction and buoyancy. Preserve the tick and supply 1 to 256 Jacobi iterations. Reaction and buoyancy feed the six-face stencil directly. The GPU computes the pressure right-hand side and degree, alternates buffers for the specified generations and projects face speeds back to centred velocities. Solid, ambient and top-exhaust links retain their distinct meanings.

`pyro-scalars` contains smoke, fuel, heat and radiation. `pyro-motion` contains three projected velocity components and the burn dose. These passes stop at projection, before sparse transport and subsequent source injection.

### Skin and bake

Use one rest and pose pair of float4 rows per joint in matching order. Store xyzw rotation followed by xyz translation and zero. The [mesh input](../pkg/gpu/dx_compute_mesh.blood) uses position/U and unit normal/V rows. Each vertex indexes a contiguous sequence of joint slots and binary32 weight bits. Resolve stable joint IDs first, normalize positive weights and use the highest weight for the hemisphere pivot, breaking ties by the smallest joint ID. The [palette and blend](../pkg/gpu/dx_compute_motion.blood) use [dual quaternions](https://users.cs.utah.edu/~ladislav/kavan06dual/kavan06dual.pdf) without a four-influence limit. Standalone skinning returns `skin-vertices` in the input vertex layout.

For a fixed receiver, use the header, receiver and hemisphere bytes of [`BakeDispatch`](../pkg/render/bake_dispatch.blood). Static blockers take its packed facet stream. Skinned blockers take a uint4 per triangle with three distinct zero-based vertex indices and the original one-based facet ID. Only the device converts posed vertices to facet rows. In this linked case, the bake consumes the vertices and the only mesh-related output is `bake-texels`. Each uint4 retains the packed normal, packed occlusion/roughness/metallic channels, source slot and blocked-ray count.

## Compare device evidence

The available cases are `all`, `flip`, `pyro`, `skin` and `bake`. The combined case links skinning to the bake. Run the separate skin case to inspect the posed vertices. Only an authorized hardware operator should run these commands, replacing zero with the intended adapter index.

```powershell
floki direct-compute run all first --enable-hardware 0 > observed.json
if ($LASTEXITCODE -ne 0) { throw 'Combined dispatch failed' }
floki direct-compute run all second --enable-hardware 0 > repeat.json
if ($LASTEXITCODE -ne 0) { throw 'Repeat failed' }
floki direct-compute oracle skin > skin-oracle.json
if ($LASTEXITCODE -ne 0) { throw 'Skin oracle failed' }
floki direct-compute run skin first --enable-hardware 0 > skin-observed.json
if ($LASTEXITCODE -ne 0) { throw 'Skin dispatch failed' }
```

Keep the compiler and driver versions, adapter identity, exact source revision, audit, oracle, both observations and exit codes together. Each named stream carries every original 32-bit word and its BLAKE3 digest. Compare repeated observations on the same adapter. The queue checks finite results, marker volume, flux, unburned and consumed fuel, skin UV coordinates, unit normals and packed bake channels where those streams are present. The command separately compares every word with the CPU reference. A failed operation emits no successful report. An oracle contains `reference: cpu` without a device identity or fence. A successful hardware observation contains `backend: d3d12-compute` and measured bytes.

- The [liquid case](../pkg/cli/direct_compute_fluids.blood) uses sixteen separated columns in a 9 by 4 by 9 window. The 96 markers see horizontal motion, gravity and two active layers. The CPU solves in binary64. The first column also has an [analytical check](../pkg/cli/direct_compute_tests.blood). With `b = 9.81 / 2048`, the matrix rows are `[5, -1]` and `[-1, 6]`, the right-hand side is `[b, 0]` and the impulses are `[6b/29, b/29]`. Compare velocity within 0.0000002 m/s, displacement within that tolerance times 1/2048 s and volume and padding exactly. The initial flux sum allows a relative error of 0.00002. The 32 active rows must meet the original peak limit of 0.00000001 per second.
- The gas case includes hot and cold injection across brick boundaries, a solid neighbor and 16 pressure iterations on 72 cells. The CPU uses the scalar reaction and buoyancy interpreter, the independent pressure packet and signed face recombination. Compare each component within `0.000002 * max(1, abs(expected))`.
- The [skin case](../pkg/cli/direct_compute_mesh.blood) compares positions and normals against [`SkinBinding.deform`](../pkg/rig/skinning.blood) with the same scaled tolerance and UV bits exactly. The [bake case](../pkg/cli/direct_compute_bake.blood) reconstructs the independently posed scene for a CPU visibility calculation. All 72 texels, including all 16-ray blocked counts, must agree byte for byte.
