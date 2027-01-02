# Apple ABI diagnostic

[`floki_gpu.apple_probe.run`](../pkg/gpu/apple/core/runtime.blood) checks a Metal transfer and a hardware H.264 encode in a dedicated Apple silicon process. The two inputs are independent. The encoder reads an IOSurface filled by the CPU. The diagnostic writes no movies and makes no measurement of encoder concurrency, frame rate or zero-copy transport.

The [request and result types](../pkg/gpu/apple/core/probe.blood) use Blood 0.0.30. An empty `Options {}` returns `Disabled` before any call into an Apple framework. Neither offline compilation nor a passing CPU test qualifies a device. For the separate ray tracing diagnostic, see [Metal inline queries](metal-query.md).

## Run the CPU checks

Use the [locked packages](../package.lock) from the repository root. Select the files explicitly because a package-wide test run can include device tests.

```sh
blood pkg fetch
blood --frozen test pkg/gpu/apple/core/probe_tests.blood --engine vm
blood --frozen test pkg/gpu/apple/core/probe_tests.blood pkg/gpu/apple/core/layout_tests.blood pkg/gpu/apple/core/native_tests.blood --engine native
```

The [portable tests](../pkg/gpu/apple/core/probe_tests.blood) check signed timestamps and statuses, stride and size bounds, callback ownership and cancellation. The [layout tests](../pkg/gpu/apple/core/layout_tests.blood) compare each word of the payload and packed time against independent values. The [native CPU tests](../pkg/gpu/apple/core/native_tests.blood) call Blood functions through typed C pointers over local storage. They check pointer width, null delivery, negative status, high flag bits and duplicate delivery without a device.

## Host contract

For an authorized hardware check, `floki device-probe metal --enable-hardware default` invokes this entry once. See the [CLI guide](../pkg/cli/README.md#inspect-an-apple-device) before starting a new process.

Use an arm64 macOS 15 or later process with the Apple frameworks linked by the [GPU package](../pkg/gpu/package.blood). The executable's FFI entry supplies `std.Unsafe`, then `floki_gpu.apple_probe.Runtime`, `floki_gpu.apple_probe.Metal` and `floki_gpu.apple_probe.Video`. The caller must have explicit permission to set `Options.allow_hardware`. Validate the options before any host I/O. Call `run` once from the main thread.

A successful `Report` can be serialized with `std.json.encode`. Its `metal` field includes the registry ID, threadgroup dimensions, heap size and alignment, checked byte count and cancellation signal. Its `video` field includes the surface ID, stride, sample size, codec, actual presentation and duration fractions, output flags, callback thread comparison and encoder hardware property. The final field counts discarded callbacks from a second sequential session. A failure returns a `floki_pass.MetalError` without a partial report.

### Metal transfer and ownership

The [shared Objective-C bindings](../pkg/internal/mtl/device.blood) check selectors with `respondsToSelector:`. An unavailable selector serves as a negative control and is never sent. An asymmetric rectangle crosses the four-double arm64 ABI through `NSValue`. The [Metal transfer](../pkg/gpu/apple/core/metal.blood) requires Metal 3 support and a nonzero registry ID. It checks a two-word heap size and alignment return and a three-word threadgroup size return.

The default device and every successful `new` operation have one owned reference. A command buffer receives an explicit retain before its inner autorelease pool drains. The diagnostic requires retained command references and a fresh command status. It checks lengths, storage modes, pointer alignment and disjoint shared spans before writing. A producer blit copies a 64-byte [ABI payload](../pkg/core/ffi.blood) to untracked private memory and updates an encoder fence. A second blit waits on the fence and copies into a cleared shared destination. All 16 returned words must match.

A typed `dispatch_group_async_f` worker owns an independent command retain and calls `waitUntilCompleted`. The retained command lives in a dedicated typed slot immediately after the receipt. The worker records the unique inbox identity and its thread in the locked receipt. The owner joins the group with a five-second deadline. Publication requires a matching, single delivery, the completed status and no Metal error. The second transfer waits on a fresh shared event. After committing, the owner requests cancellation, signals the event and joins the worker. Cancellation discards the result after retirement.

### VideoToolbox and Core Media

The [video path](../pkg/gpu/apple/core/video.blood) creates a 320 by 240 BGRA pixel buffer with IOSurface backing. It checks the format, both sets of dimensions, surface ID, row stride and capacity. Every successful lock has a matching unlock, including fill errors.

Each session requires hardware encoding and independently reads back the hardware-use property after preparation. The typed `VTCompressionOutputCallback` accepts nullable context, source and sample pointers, signed 32-bit status and unsigned 32-bit flags. A worker or the submitting thread may deliver output. Only the first successful, undropped callback retains the borrowed sample. The lock never spans an encode or a wait.

A valid output has one ready H.264 sample and matching nonzero sample and block-buffer lengths. `CMTimeCompare` checks presentation at 7007/30000 seconds and duration of 1001/30000 seconds. The host checks a negative time spanning two words before submission. The 24-byte time record has four-byte alignment. The signed value and epoch begin at offsets 0 and 16.

The second session requests cancellation after submission, even if output already arrived inline. Both sessions complete all frames using invalid time, invalidate the session, then release it. Rejected and discarded samples still release their retained references after a proven drain.

## Failure and device evidence

Exit the process immediately on `WorkerUnproven` or `DrainUnproven`. The worker retains its command and encoded resources until it returns. A failed video drain preserves the source and callback context. Neither case permits reusing the pending allocation. Other failures unwind owned resources. Use a supervisor for hangs outside the group wait, including synchronous framework calls.

Physical verification remains open. On an authorized Mac, verify SDK declarations, framework linkage, return layouts, retention and callback lifetimes with Metal API Validation enabled. Record the OS, model, SDK, compiler and executable identity with the exit status, validation diagnostics and complete report. Require a second independent run. A trap, hang, missing sample, unproven drain or validation error fails qualification. Dual-session operation, full-stream packet timing, decoded color and pixel parity need separate evidence.
