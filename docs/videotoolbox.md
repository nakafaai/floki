# Encode two streams with VideoToolbox

Choose an [entry point](../pkg/gpu/apple/encode/host.blood) according to who owns the pixels. Both return two hardware-encoded elementary streams in slot order. Use an Apple silicon Mac running macOS 15 or later with a Metal 3 device and explicit permission.

| Input | Call | Output |
| --- | --- | --- |
| `.MetalPair` | `floki_gpu.encode_apple_metal(request)` | Two encodes of one renderer-owned GPU image. Both sessions share one BGRA IOSurface per frame. |
| `.Nv12Upload` (default) | `floki_gpu.encode_apple(request, mut source)` | Two independent camera views. The CPU packs RGBA8 into NV12 for Metal upload. |

The entry point must agree with `request.input`. A mismatch fails before device access. Neither path switches input formats on failure.

A default [request](../pkg/gpu/apple/encode/types.blood) fails at `Disabled` before opening a device or asking for pixels. A failed job returns no streams. Run one job on the main thread of a disposable process. The host should supervise the process because a synchronous framework call can block.

## Call from Blood

Use Blood 0.0.30, the [locked packages](../package.lock) and an executable with an FFI-enabled dependency on `floki_gpu`. This small caller checks the disabled path. It exits zero only when the encoder refuses the request at the consent check.

```blood
namespace host

pub fn main() -> u8 {
    provide { std.Unsafe } {
        provide { floki_gpu.apple_probe.Runtime, floki_gpu.apple_probe.Metal,
            floki_gpu.apple_probe.Video, floki_gpu.apple_probe.RayMetal, floki_gpu.apple_probe.Compression } {
            let source = floki_gpu.AppleEncodePattern {}
            let result = try floki_gpu.encode_apple(floki_gpu.AppleEncodeRequest {}, mut source)
            if result is .Err(error) && error.cause.step == .Disabled { return 0 }
            1
        }
    }
}
```

For an authorized job, set `allow_hardware` explicitly. Call `request.validate()?` before reading source data. It checks the request and returns an estimated working size in bytes without opening a device. Both entry points repeat validation before device admission.

| Request field | Contract |
| --- | --- |
| `views` | Two `AppleView` records. Width and height must each be even and between 128 and 4096 inclusive. Defaults are 3870 × 2700 and 1080 × 1920. |
| `codecs` | Two [codec IDs](../pkg/gpu/driver.blood). Both default to `H264`. Use `[floki_gpu.H264, floki_gpu.HEVC]` for mixed output. |
| `views[i].frames` | 1 through 1,000,000. The default pair has 240 frames per view. |
| `fps_num`, `fps_den` per view | 1 through 240 frames per second. Default 30/1. Metal pairs require denominator 1. Uploads accept denominators through 100,000, including 30000/1001. |
| `gop` per view | 1 through 10,000 frames. Default 30. Frame zero and every GOP boundary must be IDRs. |
| `expected_registry_id` | Nonzero Metal registry ID from the [Apple diagnostic](apple-probe.md). Required for a Metal pair, optional for uploads. The system default device must match. VideoToolbox reports hardware use separately. |
| `single_session` | Keep false for Metal pairs. Set true for serial uploads to finish camera 0 before opening camera 1. |
| `working_limit_bytes` | Default 512 MiB. The [preflight](../pkg/gpu/apple/encode/frame.blood) charges one BGRA image and two mailboxes for a Metal pair. For uploads it charges three padded NV12 images, the packed CPU image, Metal upload buffer, RGBA source and callback storage per active view. |
| `output_limit_bytes` | Combined payload limit for both elementary streams, 1 through 4,294,967,296 bytes. Default 1 GiB. |

For uploads, the estimate uses the sum for concurrent admission and the larger view for explicit serial operation. The host checks available Metal working space and maximum buffer size. Extra page alignment reported for live surfaces and upload buffers consumes the remaining allowance. Budget separately for renderer allocations, pipeline and encoder internals, pooled resources, temporary compressed samples, packet records and vector capacity.

## Send one GPU frame to both codecs

Set `input: .MetalPair`, `expected_registry_id: .Some(id)`, `views: [view, view]` and `codecs: [floki_gpu.H264, floki_gpu.HEVC]`. Both views must agree on extent, frame count, integer frame rate and GOP. A busy second session fails before the first frame request. This path requires both hardware sessions at once.

Provide a layer for [`floki_gpu.AppleMetalSource`](../pkg/gpu/apple/encode/types.blood) alongside the five Apple services shown above. The [device test](../pkg/gpu/apple/encode/surface_device_tests.blood) is a complete example using a separate producer queue. A v1 [renderer handle](../pkg/gpu/driver.blood) is an opaque token. Only a renderer that owns the Metal objects can supply this API directly.

1. In `frame(index, extent, registry_id)`, submit the producer command and return `.Some(AppleMetalFrame { buffer: .Some(buffer), producer: .Some(producer), extent, frame: index })`, or return `.None` to cancel. Use live, borrowed [Metal objects](../pkg/internal/mtl/device.blood). The encoder rejects a missing buffer or producer and rejects identical references. Keep both objects alive and the buffer immutable until the next frame request or return. The renderer owns its allocations, autorelease scope and outstanding producer work.
2. The buffer must use private storage and contain tightly packed, top-down display-referred BT.709 RGBA8 starting at offset zero. Supply the actual committed command buffer with retained references enabled. Both objects must belong to the selected device. The [consumer](../pkg/gpu/apple/encode/metal.blood) waits for successful producer completion even when the queues differ. Never alias the source heap region while it is being read.
3. The [typed transfer graph](../pkg/gpu/apple/encode/program.blood) normalizes the three byte codes and writes opaque alpha. Metal writes logical RGBA to a `BGRA8Unorm` texture backed by a checked, nonplanar `32BGRA` pixel buffer from session 0. No video frame is mapped, read back or uploaded by the encoder. The command and Core Video texture wrapper stay live through GPU completion.
4. The [session settings](../pkg/gpu/apple/encode/config.blood) match the v1 hardware path. Use H.264 High or HEVC Main, real time, no frame reordering, quality 0.90, integer expected rate and a two-second maximum key interval. Force frame zero and each requested GOP boundary independently. Primaries, transfer and matrix are BT.709 session properties. The encoder leaves the input image attachments alone.
5. The [pair scheduler](../pkg/gpu/apple/encode/shared.blood) retains the same completed image separately for each slot, submits both, then calls `cancelled(index)` before draining. Return true to discard the whole job. No subsequent frame is requested until both sessions have completed that pair. Each session has its own token, callback, sample and release.

Use `report.matches_metal(request)` when only a Metal source is acceptable. The common [stream checks](../pkg/gpu/dx/encode/receipt.blood) used by `report.matches(request)` and the [movie adapter](mux.md#consume-a-paired-encoder-report) require the requested input mode. For a Metal pair they also require simultaneous sessions, one pending packet per slot and matching IOSurface IDs. The receipt cannot prove the origin of the GPU bytes. Independently decode and inspect the streams.

## Supply independent camera pixels

Implement `AppleEncodeSource.rgba` and return a tightly packed, top-down RGBA8 vector in display-referred BT.709. Every alpha value must be 255. Return `.None` to cancel the pair. Both indices start at zero. [`AppleEncodePattern`](../pkg/gpu/apple/encode/types.blood) supplies distinct red and blue fields, a moving band and a 20-bit counter along the bottom for diagnostics.

The [scheduler](../pkg/gpu/apple/encode/pair.blood) visits camera 0 then camera 1 for each frame until a view ends. A longer view continues alone. With one session it visits all of camera 0 and then all of camera 1. Sources must support both schedules. No frame is requested twice.

If creating or preparing the second session returns encoder unavailable now (`-12915`), the host disposes of that partial session before requesting pixels. It finishes camera 0 and retries camera 1 once. `report.single_session` records the resulting schedule. `fallback_status` is zero for a requested schedule or `-12915` for this retry. Unsupported formats, configuration failures, failed hardware checks and failures after submission abort the job. No software encoder is selected. Two open sessions do not establish the number of physical encoder engines.

### Follow one upload

1. The [shared converter](../pkg/gpu/encode/nv12.blood) computes limited-range BT.709 luma per pixel, averages chroma over each centered 2 × 2 block before rounding, and interleaves Cb and Cr. It fills alignment padding with neutral values.
2. The [surface checks](../pkg/gpu/apple/encode/surface.blood) require a VideoToolbox pool with IOSurface-backed video-range NV12 (`420v`), two planes, matching dimensions and valid pitches. Active inputs must have distinct surface IDs and pixel references.
3. The [Metal upload](../pkg/gpu/apple/encode/upload.blood) copies a shared buffer into R8 and RG8 plane textures. It waits for successful command completion before submission. This path copies input pixels and does not require renderer-owned textures.
4. [Session setup](../pkg/gpu/apple/encode/config.blood) requires hardware acceleration, requests H.264 High or HEVC Main, disables frame reordering and sets the frame-rate hint, key interval, quality and BT.709 properties. Each prepared session must independently report hardware use.
5. The [typed callback](../pkg/gpu/apple/encode/mailbox.blood) can run inline or on a worker. It accepts a session-owned mailbox and a unique address token for each frame. It retains only the first successful, undropped sample for that token. No pointer into a caller's stack or pixel vector escapes.
6. Both active views submit before either drains a full three-frame window. [Retirement](../pkg/gpu/apple/encode/session.blood) uses `VTCompressionSessionCompleteFrames` with invalid time, then consumes retained samples in source order. The final window can be shorter. Invalidation precedes final release. A missing, duplicate, stale, dropped or failed callback aborts the pair.

## Read the streams

Use `report.streams[i].bytes` with its `metadata`. Serialize the latter with `std.json.encode` when handing it to a separate process. The [Core Media reader](../pkg/gpu/apple/encode/sample.blood) accepts one ready `avc1` or `hvc1` sample up to 64 MiB. It checks dimensions, timing, codec and block length, and copies noncontiguous block storage. It accepts up to 32 parameter sets of at most 64 KiB each.

[Framing](../pkg/gpu/apple/encode/packet.blood) accepts one-, two- or four-byte big-endian lengths. Each IDR carries SPS and PPS, plus VPS for HEVC, after any leading access unit delimiter. Sequence headers must signal limited-range BT.709. The encoder rejects parameter sets inside the sample payload and changes to the format description's parameter sets between IDRs.

| Field | Meaning |
| --- | --- |
| `stream`, `extent`, `frames` | Camera index, visible dimensions and expected packet count. |
| `codec`, `framing` | `h264` or `hevc`, with `annex-b` framing. Every emitted NAL has a four-byte start code. |
| `pixel_format`, `color`, `range` | Decoded `yuv420p`, `bt709`, `limited`. Pictures are progressive and not reordered. |
| `hardware`, `eos` | Successful hardware check and final API drain for this stream. No terminal EOS NAL is required. |
| `peak_in_flight`, `worker_callbacks` | Maximum unretired submissions for the view and accepted deliveries made off the submitting thread. |
| `packets[n].offset`, `length` | One complete access unit within this stream. Byte offsets start at zero and the adjacent ranges cover the entire vector. |
| `frame`, `pts`, `dts`, `duration` | Frame number `n`. PTS and DTS equal `n * fps_den`. Duration equals `fps_den` in the same 1/`fps_num` second units as [NVENC](nvenc.md). |
| `idr`, `surface_id`, `gpu_generation` | IDR observed in the NALs, source IOSurface ID and submission identifier `(stream << 32) + frame + 1`. A Metal pair shares the surface ID and has distinct submission identifiers. IDs can recur after retirement. |

For a 30000/1001 view the first three PTS values are 0, 1001 and 2002. Frame 30 starts at 30030 ticks. Core Media can reduce equivalent fractions. Invalid DTS means presentation order when reordering is disabled. A numeric DTS must equal PTS exactly. Reject rounded times and nonzero epochs.

Before muxing, require both complete sidecars. Check each range with `offset <= bytes.len()` and `length <= bytes.len() - offset` before adding, then verify adjacency, frame count, timestamps, access points and the final byte position. The [sequence reader](../pkg/gpu/apple/encode/sequence.blood) and [shared slice checks](../pkg/gpu/dx/encode/packet.blood) inspect a subset of compressed syntax. Decode both tracks to EOF to verify playability, color and content. This API writes no audio, container or files.

## Diagnose failure

Read `AppleEncodeFailure.cause` for the first step, camera, frame and signed status. `drain` holds the two completion statuses. `cleanup` preserves additional failures. If `retained_in_flight` is true, **exit the isolated process immediately**. An unproven video drain or nonterminal Metal command can leave owned storage in use. Never retry that job in the same process or publish an earlier successful view.

## Verify the path

Use the repository root and select the CPU files explicitly. The full GPU suite includes device tests.

```sh
blood pkg fetch --offline
blood --frozen check
blood --frozen --read-only-store test pkg/gpu/apple/encode/frame_tests.blood pkg/gpu/apple/encode/surface_tests.blood pkg/gpu/apple/encode/packet_tests.blood pkg/gpu/apple/encode/sequence_tests.blood pkg/gpu/apple/encode/mailbox_tests.blood pkg/gpu/apple/encode/pair_tests.blood pkg/gpu/apple/encode/failure_tests.blood pkg/gpu/apple/encode/parity_tests.blood --engine native --dev
blood --frozen --read-only-store test pkg/gpu/apple/encode/program_tests.blood pkg/gpu/apple/encode/metal_tests.blood --engine native --dev
```

The [admission and time tests](../pkg/gpu/apple/encode/frame_tests.blood), [surface tests](../pkg/gpu/apple/encode/surface_tests.blood) and [NVENC parity check](../pkg/gpu/apple/encode/parity_tests.blood) run on CPU data. The [packet](../pkg/gpu/apple/encode/packet_tests.blood) and [sequence tests](../pkg/gpu/apple/encode/sequence_tests.blood) use [synthetic header vectors](../pkg/gpu/apple/encode/vectors_tests.blood). The [callback tests](../pkg/gpu/apple/encode/mailbox_tests.blood) exercise typed C calls over local storage. The [pair](../pkg/gpu/apple/encode/pair_tests.blood) and [failure tests](../pkg/gpu/apple/encode/failure_tests.blood) use a [CPU layer](../pkg/gpu/apple/encode/fixture_tests.blood) in place of framework operations.

The [graph tests](../pkg/gpu/apple/encode/program_tests.blood) cover every byte code on each channel. [Metal pair controls](../pkg/gpu/apple/encode/metal_tests.blood) check admission, ownership, failure, cancellation and quarantine without opening a device.

On an authorized Apple silicon device, run this test in its own process with Metal API Validation enabled.

```sh
MTL_DEBUG_LAYER=1 blood --frozen --read-only-store test pkg/gpu/apple/encode/surface_device_tests.blood --engine native --dev --show-output
```

The test stages two 192-pixel scanlines once and assembles four private frames with Metal blits. It checks the public hardware path, both streams and two GOPs without a debugger. The staged rows are test inputs. A separate [adapter comparison](source-boundary.md#compare-a-replacement) needs independent executable identities, renderer provenance, raw traces, exact input and decoded pixels, and reviewer approval.

Record the OS, SDK, hardware properties, registry ID, schedule and both sidecars. Exercise wide and portrait jobs, both codecs, cancellation and repeated runs. Test serial mode separately with uploads. Decode each output through its last frame and verify its timing, visible crop, color and content. Measure throughput only on a complete live job.
