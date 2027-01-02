# Metal inline ray queries

[`floki_gpu.apple_probe.query`](../pkg/gpu/apple/query/execute.blood) traces the same [triangle frames and rays](../pkg/gpu/vk/query/scene.blood) as the [Vulkan](vulkan-query.md) and [DXR](dxr-query.md) paths. The implementation uses one Slang program, one primitive acceleration structure per frame and one instance structure over it. It reports measured nearest hits and misses only after checking every row against the [double-precision reference](../pkg/gpu/vk/query/reference.blood).

This diagnostic uses mapped buffers and the raw GPU driver. Its CPU and offline checks cover Blood 0.0.30, generated Metal source, reflection and the host ABI. Apple compiler acceptance, SDK linkage and physical traversal of this specific Slang program remain separate checks.

For a Git application rendering compiled ink, use [the typed film recorder](../pkg/film_metal/README.md#verify-a-standalone-client). It submits the visibility package's inline ray-query kernel through [floki_metal](../pkg/metal/README.md), builds a primitive acceleration structure and reads back owned planes. The [HD device result](adr/0008-film-runtime-show-boundary.md#implementation-status) covers that kernel. It does not exercise the diagnostic's instance descriptors, Slang artifact or cancellation test.

## Emit and verify offline

The [CLI](../pkg/cli/README.md#prepare-and-audit-an-offline-compute-program) exposes `floki shader-plan query msl` and `floki shader-audit query msl DIRECTORY`. These commands require no Apple libraries. The plan names the output `query.metal` and the reflection `query.metal.json`.

Use [`emit_metal_query()`](../pkg/gpu/apple/query/artifact.blood) in a build host. It returns a `QueryEmission` with the exact source, source digest, entry name, file names and argument vector. The host writes `plan.source` verbatim as UTF-8 without a BOM into `plan.input` in a fresh directory. Pass `plan.arguments` directly to Slang 2026.24.2. The GPU package starts no processes and opens no files.

The generated argument vector corresponds to this invocation.

```sh
slangc query.slang -entry flokiCompute -stage compute -warnings-as-errors all -matrix-layout-row-major -fp-mode precise -target metal -line-directive-mode none -reflection-json query.metal.json -o query.metal
```

Check compiler success. Read the original input, reflection and MSL into bounded byte buffers, then call `floki_gpu.inspect_metal_query(source, reflection, metal)`. Use host limits of 4 KiB, 1 MiB and 8 KiB respectively. The resulting `ShaderReceipt` records the BLAKE3 digests of the submitted bytes and the MSL byte count. Preserve the compiler identity and output independently. Neither the receipt nor successful Slang compilation proves Apple compiler acceptance.

| File | Line endings | Bytes | BLAKE3 |
| --- | --- | ---: | --- |
| `query.slang` | LF | 1,328 | `43ef26460a0184619d04947780992c187cf6276558443c90c642bfd4428880e2` |
| `query.metal.json` | LF | 7,721 | `6406d05ce2ccc56ac58365fa904792eac5cb89b796e3ad2f23f9525900876c5c` |
| `query.metal.json` | CRLF | 7,951 | `f24a2b2f1f428901223e8452ab8e0ce695f8b9900efd44c4496aec6d43da8c19` |
| `query.metal` | LF | 5,214 | `77cd956caff08dcff73fdffc4dfd0059eb56081a1b13a535a9f6bda31e90a8b8` |
| `query.metal` | CRLF | 5,328 | `08e42cdcc4660331eca9585e29adc6301103131281e5264b215d913bbb78ecd6` |

The [shared generator](../pkg/gpu/vk/query/shader.blood) compiles the near plane into the graph. The Metal target lowers `TraceRayInline` to an instanced triangle `intersection_query`, advances it to completion and reads the committed user instance ID, primitive ID, geometry ID, parameter and barycentrics. There are no uniform bytes. Reflection checks both global layouts, the entry bindings and both copies of the group ID and group index semantics. Each live Metal binding has an unused zero-length HLSL resource binding. Unknown fields, explicit nulls, duplicate keys and altered slots fail inspection. A structurally valid but unreviewed output also fails the byte checks.

## Input and readback contract

Use `floki_gpu.vk_probe.query_calibration()` for four reference frames or supply `plan.frames()` from a [scene query plan](../pkg/render/scene_v2/query.blood). The [batch preflight](../pkg/gpu/apple/query/rows.blood) checks 1 to 256 frames, at most 4,194,304 rays in total and at most 16,777,216 ray-instance-triangle intersections. A frame accepts 1 to 1,048,576 nonindexed triangles, 1 to 65,536 instances with unique 24-bit IDs and 1 to 1,048,576 rays. Nonfinite coordinates, singular transforms and zero directions fail before device access.

| Metal slot | Content |
| ---: | --- |
| 0 | Instance acceleration structure referencing the frame's primitive structure. Vertices are packed float3 values at stride 12. |
| 1 | Each ray occupies three packed uint4 rows. Origin and near, direction and far, then mask, stamp, ray count and zero. Float lanes preserve their bit patterns. |
| 2 | Each result occupies two packed uint4 rows. Hit flag, custom instance ID, primitive and geometry, then parameter, u, v and stamp. Eight guard words follow the last result. |

[Instance descriptors](../pkg/gpu/apple/query/build.blood) use the user-ID format at stride 68. Four packed float3 columns encode the original 3 by 4 transform. The five 32-bit words at offsets 48 through 64 hold options, mask, function table offset, bottom-level structure index and user ID. All placements reference structure zero. The nonzero user ID in the calibration scene is distinct from the descriptor ordinal. A valid hit may also have ID zero.

[Dispatch](../pkg/gpu/apple/query/dispatch.blood) uses `ceil(ray_count / 64)` groups along X, with 8 by 8 by 1 threads per group. The final partial group checks its lane before reading a ray. Traversal uses the intersection of the ray and instance masks, both triangle faces and the interval from `max(ray.near, QUERY_NEAR)` to `ray.far`. The direction retains its scale. A hit parameter is measured in units of that direction.

Each record carries `1 + (frame_index << 20) + ray_index`. A miss requires seven zero words before the stamp. The host checks the guard, every stamp, mask, ID, primitive, geometry and interval before accepting a result. It rejects nonfinite values, invalid barycentrics and wrong hit flags. Parameter tolerance is `0.00001 * max(1, expected)`. Each barycentric tolerance is 0.00001. Exact identities are mandatory. The report's `hits` are the observed rows in original order. Pass `report.hits.view_of()` to `plan.verify` when comparing a scene.

## CPU checks

Select only the focused tests from the repository root. Native tests borrow local memory to check the actual packing and readback functions.

```sh
blood pkg fetch
blood --frozen test pkg/gpu/apple/query/query_tests.blood pkg/gpu/apple/query/shader_tests.blood pkg/gpu/apple/query/safety_tests.blood --engine vm
blood --frozen test pkg/gpu/apple/query/query_tests.blood pkg/gpu/apple/query/shader_tests.blood pkg/gpu/apple/query/safety_tests.blood pkg/gpu/apple/query/native_tests.blood --engine native
```

The [analytic controls](../pkg/gpu/apple/query/query_tests.blood) cover all 44 calibration rows, nonunit directions, asymmetric transforms, zero ID and the near plane. The [native controls](../pkg/gpu/apple/query/native_tests.blood) check a 24-byte size return, descriptor offsets, untouched output, a short final mapping, damaged guards and stale rows. The [admission tests](../pkg/gpu/apple/query/safety_tests.blood) cover feature checks, limits, cancellation and memory accounting. The [shader tests](../pkg/gpu/apple/query/shader_tests.blood) change individual reflection fields independently.

## Device requirements and open checks

The [CLI hardware entry](../pkg/cli/README.md#inspect-an-apple-device) requires the explicit nonzero registry ID from the hardware diagnostic. It rechecks the files before any device submission.

An empty `floki_pass.MetalOptions {}` returns `Disabled` before inspecting input. Only an authorized, disposable arm64 macOS 15 or later process may opt in. The executable supplies `std.Unsafe`, then `floki_gpu.apple_probe.Runtime`, `floki_gpu.apple_probe.Metal` and `floki_gpu.apple_probe.RayMetal`. The main thread calls `query(options, frames, source, reflection, metal)` with the same bytes it inspected. If `registry_id` is set, the system default device must match. The [Apple ABI diagnostic](apple-probe.md) is a separate operation.

The [shared device bindings](../pkg/internal/mtl/pipeline.blood) and [instance operations](../pkg/gpu/apple/query/metal.blood) require Metal 3 family support, compute ray tracing, the required selectors and a pipeline that can run 64 threads with the requested dimensions. The runtime compiles the admitted MSL using Metal language 3.0. The [shared memory checks](../pkg/internal/mtl/memory.blood) reserve the larger of 256 MiB or one tenth of the recommended working set and apply `working_set_cap` as an absolute ceiling. They account for actual allocation sizes, check structure and scratch together and resample before submission and after completion. The peak figure is a sampled accounting value.

The [raw query host](../pkg/gpu/apple/query/memory.blood) checks mapped spans and rebuilds both levels for each submitted frame. It waits for the primitive build before the instance build, then declares the indirectly referenced primitive structure for compute reads. It compares all measured rows before submitting one additional dispatch behind a shared event on the last frame. That dispatch must cancel, signal and drain without reading its output. Any error rejects the entire report. Exit immediately on `WorkerUnproven` because the worker may still be executing.

On an authorized Mac, verify the SDK's descriptor layout and selectors, compile the exact MSL with the Apple compiler, link the host and enable Metal API Validation. Preserve model, registry ID, OS, SDK, compiler and binary identities, diagnostics, receipts, both structure size triples, working-set samples and all readback rows. Repeat the run independently. Check the first frame's ID 17 at parameter 2, the masked ID 11259375 at 5, the deformation at 2.5 and the new primitive 2 on the last frame. A capability bit cannot establish hardware acceleration. Refit, production rendering, throughput and device-loss recovery are outside this diagnostic.
