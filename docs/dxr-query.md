# D3D12 inline ray queries

Use [`floki_gpu.query_windows`](../pkg/gpu/dx/query/windows.blood) to check one batch of rays against one instanced triangle mesh on a Windows x64 adapter. Each call builds both acceleration structures, dispatches a compute shader and compares every GPU result with the [double-precision reference](../pkg/gpu/vk/query/reference.blood). The API returns the observed records, including any floating-point differences within tolerance. It does not render a frame, encode video or reuse a previous build.

## Choose an operation

| Operation | Inputs | Result |
| --- | --- | --- |
| [`query_source(QUERY_NEAR)`](../pkg/gpu/vk/query/shader.blood) | The shared near limit of 0.0001 | Generated Slang, a source map and a `digest()` method |
| [`inspect_dx_query(reflection, dxil)`](../pkg/gpu/dx/query/shader.blood) | Slang reflection JSON and DXIL as byte slices | An offline `ShaderReceipt` or `DxQueryFault` |
| [`query_windows(request, frame, reflection, dxil)`](../pkg/gpu/dx/query/windows.blood) | [`DxQueryRequest`](../pkg/gpu/dx/query/types.blood), [`floki_gpu.vk_probe.QueryFrame`](../pkg/gpu/vk/query/scene.blood) and the same two byte slices | A `DxQueryReport` or `DxQueryFailure` |

The first two operations need no host services. The third needs `std.Unsafe`, `floki_gpu.DxProbeWindows`, `floki_gpu.DxComCalls` and `floki_gpu.DxQueryCalls`. The [GPU package](../pkg/gpu/package.blood) keeps its existing FFI grants and empty capability list. Only the host opens files and starts external tools.

`DxQueryRequest {}` returns `Disabled` before inspecting input or loading a DLL. A hardware caller sets `allow_hardware: true` and selects a DXGI `adapter_index` explicitly. The index defaults to zero. No alternate adapter is tried. The device must be a hardware adapter with feature level 12.0, `ID3D12Device5`, DXR tier 1.1 or later and shader model 6.6 or later. A tier 1.0 or SM 6.5 device cannot run this program.

## Verify the program offline

The [query generator](../pkg/gpu/vk/query/shader.blood) emits one `flokiCompute` entry with 8 by 8 by 1 threads. For file-based compilation, set `let target: floki_pass.ShaderTarget = .Dxil` and use `target.slang_args(floki_pass.SlangPaths { input, reflection, output })`. The [CLI example](#cli-example) uses the same argument generator. Always start with a fresh output directory and stop if a tool fails.

| Root descriptor | Register in space 0 | Resource |
| --- | --- | --- |
| 0 | `t0` | Top-level acceleration structure (TLAS) |
| 1 | `t1` | `StructuredBuffer<uint4>` of ray rows |
| 2 | `u2` | `RWStructuredBuffer<uint4>` of hit rows |

The [DXIL checker](../pkg/gpu/dx/query/dxil.blood) checks the DXBC part table, shader model, bitcode header, raytracing feature, entry name, group dimensions and all three PSV0 register ranges, classes and resource kinds. The scene at `t0` uses the raytracing acceleration structure kind. A material constant buffer at `b0` fails. Reflection must fit in 1 MiB. Both global parameter lists, both copies of the group ID and group index parameters, and the entry's used bindings must agree. The checker accepts omitted or explicit defaults for register space zero, descriptor count one and read access. It rejects nulls, unknown fields, duplicate keys, trailing values, changed access modes and incorrect `uint4` widths or alignment.

The source and executable are pinned. The receipt hashes the supplied reflection bytes, so equivalent whitespace changes that digest. The reviewed toolchain is Slang 2026.24.2 with DXC and DXV 1.10.2611.19.

| Input or output | BLAKE3 |
| --- | --- |
| Generated source | `43ef26460a0184619d04947780992c187cf6276558443c90c642bfd4428880e2` |
| DXIL, 5,076 bytes | `ed2758c9fb3d74780914c1d1d46311f70cc2efa5522ce7609ec657611aa0af47` |
| Reflection from this build, 6,876 bytes | `04abaeea59af17781d9cd3c5bcc4d5ceb014d654727a73c763dace12b982995e` |

Before changing a pin, compile twice, compare both outputs byte for byte, run DXV and inspect the same DXIL with `dxc -dumpbin`. Check for inline trace, traversal, committed status, instance ID, primitive index, geometry index, ray parameter, both barycentrics and two result stores. The receipt alone establishes neither independent validation nor execution on an adapter.

## Geometry and results

Supply a non-indexed triangle list, one or more nonsingular row-major 3 by 4 instance transforms and rays with finite origins and nonzero finite directions. Give each instance a unique 24-bit ID and an eight-bit mask. An intersection requires a common mask bit. Near must be nonnegative and far must exceed `max(near, QUERY_NEAR)`. The shared validator limits a frame to 1,048,576 triangles, 65,536 instances and 1,048,576 rays. The reference additionally limits their product to 16,777,216. Avoid equal-depth ties and exact shared edges when comparing devices.

The [upload layout](../pkg/gpu/dx/query/rows.blood) stores 12-byte positions, padding to 16 bytes, 64-byte instances and 48-byte ray records. Each instance packs its ID into the low 24 bits and its mask into the high eight. Each row below contains four 32-bit words. Floats retain their bit patterns.

| Row | Words |
| --- | --- |
| Ray 0 | Origin X, Y, Z and near |
| Ray 1 | Direction X, Y, Z and far |
| Ray 2 | Mask, one-based ray index, total ray count and zero |
| Hit 0 | Hit flag, instance ID, primitive index and geometry index |
| Hit 1 | Ray parameter, barycentrics U and V, and the one-based ray index |

The dispatch uses `ceil(ray_count / 64)` groups. Every miss must have seven zero words and its nonzero index. Every hit must match the reference identities exactly. Distance tolerance is `0.00001 * max(1, abs(expected))` and barycentric tolerance is 0.00001 per component. Distance is a ray parameter and represents metric distance only for a unit direction. Stale indices, nonfinite values, invalid intervals and partial misses fail the call.

## Memory and retirement

The default `budget` is 512 MiB with zero current use and reserve. Set all three fields of [`Budget`](../pkg/gpu/contract/scene.blood) to account for other commitments. The estimate covers six committed buffers, each rounded separately to 64 KiB. It excludes driver overhead and does not measure free VRAM.

1. Before opening a module, reserve space in the estimate for upload, output, readback and at least one placement each for the bottom-level acceleration structure (BLAS), TLAS and scratch. The smallest possible estimate is 393,216 bytes.
2. Use the upload buffer's GPU address for the prebuild queries. Round each AS result and the larger shared scratch requirement to 256 bytes. Reject zero sizes, sizes above 4 GiB per buffer, or an over-budget total before allocating the other five buffers. Check alignment, address overflow and overlap.
3. Build the opaque triangle BLAS. A global UAV barrier orders both the BLAS write and shared scratch reuse. Build the TLAS and issue its UAV barrier before traversal. Transition the output to copy source and copy 32 bytes per ray into readback.
4. Signal a fresh fence at one and wait on a private auto-reset event. `timeout_ms` defaults to 5,000 and accepts 1 through 60,000. It bounds the event wait only. A blocked driver call still needs an external watchdog. Check fence completion and device removal before mapping. A timeout is a failure even if the final check observes completion.

The report includes the adapter index, PCI IDs, both LUID halves, tier and shader model, the shader receipt, BLAS, TLAS and scratch sizes, estimated total buffer use, group count, fence value and observed hits. On a pre-submit failure, confirmed completion or confirmed removal, the host releases acquired COM references in reverse order. Every successful map has a matching unmap. The host trusts the driver to return readable COM objects and tables. A malformed object without a valid Release method cannot be safely released.

**Use a disposable process for hardware.** On failure inspect `cause`, `retained_in_flight`, `event_close_error` and `unload_failures` (mask values 1 for DXGI, 2 for D3D12 and 8 for kernel32). If retirement cannot be confirmed, `Unresolved` records the signal, registration and wait results, last error and final fence value. The host keeps the references, event and modules alive. If `retained_in_flight` is true, exit immediately. Do not retry in that process.

## CLI example

Build the [CLI](../pkg/cli/README.md) with Blood 0.0.30. Start PowerShell 7 in an empty directory with `floki`, `slangc` and `dxv` available. The [query plan](../pkg/cli/ray/files.blood) uses the same source as [Vulkan](vulkan-query.md). The host checks the emitted source, reflection and compiled program before dispatch.

```powershell
$plan = floki shader-plan query dxil | ConvertFrom-Json
if ($LASTEXITCODE -ne 0) { throw "Cannot prepare query" }
Set-Content -LiteralPath $plan.input -Value $plan.source -Encoding utf8NoBOM -NoNewline
$arguments = $plan.arguments
slangc @arguments
if ($LASTEXITCODE -ne 0) { throw "Slang compilation failed" }
dxv $plan.artifact
if ($LASTEXITCODE -ne 0) { throw "DXIL validation failed" }
floki shader-audit query dxil .
if ($LASTEXITCODE -ne 0) { throw "Query audit failed" }
```

The [device command](../pkg/cli/ray/dxr.blood) submits the four calibration frames in order, one query per frame. It checks adapter identity, fence completion and the shader receipt across calls. It writes one JSON record only after the last frame passes.

## CPU checks and hardware limits

Run only the focused test files for this diagnostic. The native tests use CPU-owned COM tables and a Windows event control. Their callbacks inspect the root descriptors, build records, barriers, bindings, copy, fence status, readback and release order. They do not call a graphics driver.

```powershell
$env:BLOOD_NO_VERDICT_CACHE = "1"
$tests = @(
    "pkg/gpu/dx/query/query_tests.blood",
    "pkg/gpu/dx/query/rows_tests.blood",
    "pkg/gpu/dx/query/shader_tests.blood",
    "pkg/gpu/dx/query/cpu_tests.blood",
    "pkg/gpu/dx/query/create_tests.blood",
    "pkg/gpu/dx/query/submit_tests.blood"
)
blood --frozen test @tests --engine native --dev
blood --frozen test @tests --engine native --release
blood --frozen test @tests --engine native --guard
```

The [Win64 records](../pkg/gpu/dx/query/abi.blood) and [indirect call signatures](../pkg/gpu/dx/query/calls.blood) correspond to the Windows SDK `dxgi.h`, `d3d12.h` and `d3dcommon.h`. The loader resolves `CreateDXGIFactory1`, `D3D12CreateDevice` and `D3D12SerializeRootSignature` from the system directory. It uses `CreateEventW`, `WaitForSingleObject`, `CloseHandle` and `GetLastError` for the fence event. Only the event test resolves `SetEvent`. The CPU callbacks use the existing `floki_gpu_*` symbol allowance. The diagnostic requires neither Vulkan nor an encoder session.

Only on an authorized Windows x64 adapter, run `floki device-query dxr DIRECTORY --enable-hardware INDEX` in a disposable process. Enable the D3D12 debug layer and GPU-based validation externally before device creation. Record the runtime, driver, LUID and shader receipt. Require a consistent adapter across four calls, fence value one each time and agreement on all 44 rays. Frame zero ray zero hits instance 17 at parameter 2 with barycentrics (0.125, 0.25). Ray two hits instance 0xabcdef at 5. Rays three and four miss by mask. Frame three ray eight hits primitive two.

A physical pass still requires the driver to serialize the root signature, accept the DXIL, build both structures and return the expected hits. Inspect a capture for the three root addresses, both builds, barriers, dispatch and copy. Check device removal, tier refusal and budget pressure separately. The offline checks do not establish device support, debug-layer cleanliness, live memory use or performance.
