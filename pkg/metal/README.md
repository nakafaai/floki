# Run a Metal compute pass

Call [`floki_metal.pass_arguments(spec)`](layout.blood) for the CPU mapping of a `.MetalSource` pass. The mapping keeps the declared indices, uniform size, storage stride and access, and maps all eight texture formats to Metal pixel formats and shader usage flags. The shared pass contract rejects writes to sRGB and depth textures.

For a compilation check, [`check_pass(options, spec)`](layout.blood) validates the declaration and [compiles the entry](compile.blood) with precise math. Use [`floki_metal.run_pass(options, request)`](dispatch.blood) for reflection, execution and synchronous readback on the Apple silicon main thread. Both require explicit device permission through `floki_pass.MetalOptions.allow_hardware`. Set `registry_id` to require a specific default device and `working_set_cap` to limit Metal memory usage.

Provide `floki_metal.PassHost` and construct a [`PassRequest`](request.blood) with a single `floki_pass.PassRun`, a frame extent and one `PassInput` per slot, in any order. Supply the complete initial bytes for every binding, including writable destinations. A uniform must match `uniform_bytes` exactly. Storage holds a nonzero whole number of records of the declared stride. Textures use tightly packed rows in the declared format. The caller supplies trusted MSL and must bound every index to the supplied data. Reflection cannot prove shader indexing.

The [reflection check](reflection.blood) requires the exact active argument set, binding kinds and indices, buffer sizes and strides, 2D textures with matching depth and scalar types, and compatible access. Metal reflects mutable device pointers as read-write even for output-only storage. Missing or extra slots, argument buffers and incompatible declarations fail before dispatch. The returned `PassReport.reflected` records the SDK data type and access for each slot separately from the declared arguments.

Metal copies input slices into owned buffers. One tracked command buffer orders texture uploads, compute and the [terminal storage blits](storage.blood). Writable storage uses a shared R32Uint staging image up to 8192 by 8192 words (256 MiB per output). The last short row is copied separately. After successful completion, typed texture reads fill bounded output slices. `PassReport.outputs` lists writable slots in declaration order. A successful `swap_after` publishes `ColorAlt` as `Color`. Each call owns and releases its resources independently. No textures persist across calls.

For a compiled ink scene and 3D visibility, use [the film recorder](../film_metal/README.md). For a frame with dependent dispatches, use [`run_sequence`](session.blood) with a [resource table and ordered steps](sequence.blood). Buffer and texture bindings default to dense `0..N-1` indices or set `SequenceBinding.slot` for explicit sparse `0..15` MSL slots. Steps accept 1D/2D/3D `threads` and `depth` in addition to square `edge`. Resources support extended [`SurfaceFormat`](surface.blood) textures (including planar video `R8Unorm` and `Rg8Unorm`, `Bgra8Unorm`, `R16Uint`, and `Rg16Float`), GPU-private zero-initialized buffers (`zero_bytes`), skip-clear full-overwrite textures (`clear: false`), retained GPU-private textures across submissions ([`retained.blood`](retained.blood): `retained`, `retain_as`, `evict_retained`, `clear_retained`), and zero-copy caller-owned [`ExternalTexture`](surface.blood) targets on the session's [`DeviceBinding`](surface.blood) (`SequenceSession.open()`). The triangle option builds a non-opaque primitive acceleration structure from the first float3 stream. Reflection validates each distinct pipeline before submission. Optional `split` and `post_split` boundaries record separately timed command buffers on one queue. GPU durations include encoded transfers and acceleration builds. Host wait and final readback durations are reported separately in nanoseconds. Callers must bound all indices and supply trusted programs as for a single pass.

## Reuse a device across sequences

Create a linear [`SequenceSession.new(options)`](session.blood) on the main thread under `PassHost`. Immediately register `defer session.close()`. Call `session.run(plan)?` for each exposure and consume its owned report. The constructor checks permission. The first valid plan selects the device and creates the queue. The one-shot `run_sequence` uses this same path.

The session retains up to 16 reflected pipelines between submissions, preferring the latest plan. A larger plan keeps every required pipeline through completion. Reuse requires identical source bytes, entry, threadgroup shape, triangle mode, and ordered argument layouts including access, strides and texture formats. A plan's source indices have no meaning in the next plan. Each report lists only that plan's distinct source slots and entries in first-use order.

Every submission samples current Metal usage again, charges the new resources and drains its autorelease pool. A rejected plan leaves the session unchanged. Once device acquisition starts, any execution error releases the session's references and subsequent calls return `AlreadyClosed`. Close the owner on every exit. The session never retries. [Device tests](session_tests.blood) cover failed admission, reflection changes and a plan that exceeds the retention limit.

Run `blood --frozen test pkg/metal --engine native --skip-tag hardware` for CPU checks. With permission to use the device, run `MTL_DEBUG_LAYER=1 blood --frozen test pkg/metal --engine native --guard --tag hardware --show-output`. The [sequence tests](sequence_tests.blood) check all 256 final words across two commands, including pipeline reuse, and reject mismatched threadgroup shapes. The [dispatch tests](dispatch_tests.blood) check every output word, mismatched reflection, registry constraints and budget failures. The [texture tests](textures_tests.blood) cover all eight formats, tight rows and a mixed storage and color swap.

## Use a frozen Git dependency

Add `floki_metal` from `pkg/metal` with `allow_ffi: true` and `floki_pass` from `pkg/pass` at the same full Floki revision. The application can keep `caps: []`. Grant only the [shared device package](../internal/mtl/README.md) transitively. Use the same repository URL in the dependencies and grant.

```blood
Grant {
    source: .Git { url: "https://github.com/nakafaai/floki.git", path: "pkg/internal/mtl" }
    via: ["floki_metal", "floki_mtl"]
    caps: []
    allow_ffi: true
}
```

Run `blood pkg lock`, `blood --frozen check` and `blood --frozen --read-only-store build`. The application root declares `ffi: .Some { value: Ffi { symbols: [] } }` and supplies the services in `main`. Blood 0.0.30 requires this declaration when providing a transitive service. No application symbols, callback grants or raw memory access are needed. For a compile-only check, provide `floki_metal.Compiler`. For execution, provide `floki_metal.PassHost`. Pass `floki_pass.MetalOptions { allow_hardware: true }` only on an authorized device. The [pass contract](../pass/README.md) owns the shader target, format, access and frame limits. The platform driver, video, audio and solver probes remain in [GPU](../gpu/README.md).
