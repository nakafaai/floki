# Encode two views with NVENC on Windows

[`floki_gpu.encode_windows`](../pkg/gpu/dx/encode/windows.blood) takes one [request and pixel source](../pkg/gpu/dx/encode/request.blood) and returns two elementary streams in camera order. Both sessions share a selected Windows x64 NVIDIA adapter and a frame clock. Each has its own extent, codec, four input slots, four output buffers and completion fence. The [existing renderer](../pkg/gpu/driver.blood) and the [capability probe](windows-probe.md) remain separate entry points.

The default request returns `Disabled` before any DLL lookup. Run the enabled entry only in an isolated process with permission to use that device. The native CPU tests exercise injected calls. Use the [CLI diagnostic](../pkg/cli/README.md#encode-a-windows-test-pair) to check a real device.

## Check a movie pair

Use the [Windows probe](windows-probe.md) to choose the DXGI adapter. Run the [CLI](../README.md#get-started) in a new process and use a new directory. This example selects adapter zero.

```powershell
.\floki.exe device-encode nvenc pair --enable-hardware 0
```

The [diagnostic](../pkg/cli/device/encode.blood) feeds two moving patterns through separate four-slot rings. It passes both drained streams to the [MOV writer](mux.md), rereads the files and verifies every byte before printing the receipt. Keep the two SHA-256 values in stream order. Compare them with the stored files, then use an independent software decoder through the end of each track.

| Stream | File | Picture | Counter |
| --- | --- | --- | --- |
| 0 | `wide.mov` | 640 × 360 H.264, red field | The white bar starts at column 0 and moves eight pixels per picture. |
| 1 | `portrait.mov` | 360 × 640 HEVC, blue field | Both views encode the picture index in twenty cells along the bottom, low bit on the left. |

- Expect twelve progressive pictures in display order at 30 fps. Both tracks use limited-range BT.709. Check each decoded picture for interlacing even if the stream summary omits field order. The first and seventh pictures are keyframes. Seek to 0.2 seconds and compare the last six decoded pictures against the sequential decode.
- Each 48 kHz float stereo track contains 19,200 pairs. For zero-based picture `i` and stream `s`, the first left sample is `(1 + i + 12 * s) / 128` and the last right sample is its negative. Every other sample in the 1,600-pair block is zero. Compare both channels before any playback or resampling.
- Check the reported encoder adapter, ordered offsets, fence values 1 through 12 and EOS for each view. These diagnostic patterns exercise the upload path. They do not measure throughput, shared texture import or the appearance of a rendered scene.

## Call the encoder

A local FFI root needs an FFI-enabled dependency on `floki_gpu` and the providers below. The following control exits zero only on the disabled path. It uses no driver or display device.

```blood
namespace dx_entry

pub fn main() -> u8 {
    provide { std.Unsafe } {
        provide { floki_gpu.DxProbeWindows, floki_gpu.DxComCalls, floki_gpu.DxNvCalls, floki_gpu.DxEncodeCalls } {
            let source = floki_gpu.DxEncodePattern {}
            let result = try floki_gpu.encode_windows(floki_gpu.DxEncodeRequest {}, mut source)
            if result is .Err(error) {
                if error.cause is .Disabled { return 0 }
            }
            1
        }
    }
}
```

For an authorized job set `allow_hardware` explicitly, choose `adapter_index` and check the returned LUID against your selection. Setting `expected_luid` enforces both halves before encoding. The device's own LUID must match the DXGI descriptor. There is no automatic switch to another adapter or input path.

| Request field | Contract |
| --- | --- |
| `codecs` | Two [codec IDs](../pkg/gpu/driver.blood). The default is two `H264` streams. Use `[floki_gpu.H264, floki_gpu.HEVC]` for mixed output. |
| `extents` | Width and height each even, 128 through 4096. Defaults are 3870 × 2700 and 1080 × 1920. The device must support the requested codec and dimensions. |
| `frames`, `fps_num`, `fps_den` | 1 through 1,000,000 frames at 1 through 240 frames per second. The denominator is 1 through 100,000. Defaults are 240 frames at 30/1. |
| `gop`, `qp` | IDR interval 1 through 10,000 and constant quantizer 0 through 51. Defaults are 30 and 18. |
| `timeout_ms` | 1 through 60,000 per fence wait, default 5,000. A driver call itself can still block. |
| `budget` | The default 512 MiB covers estimated committed D3D12 buffers and textures. The caller supplies current use and reserve. Imported textures, driver internals, command objects and host allocations are outside this estimate. |
| `output_limit_bytes` | Combined payload cap for both streams, 1 through 4,294,967,296 bytes. Default 1 GiB. Allow additional host memory for vector capacity, packet records and incoming pixels. |

The [codec setup](../pkg/gpu/dx/encode/config.blood) enumerates GUIDs on each session and requests P4 with high-quality tuning, H.264 High or HEVC Main, progressive 8-bit 4:2:0 and constant QP. B pictures, lookahead and multipass are disabled. The host requests an IDR with parameter sets on frame zero and each GOP boundary.

## Supply pixels

For a checked input that needs host services, use [`encode_windows_from`](../pkg/gpu/dx/encode/windows.blood) with `shared: .None`. Its callback receives the stream index, zero-based frame number, extent and a mutable RGBA8 vector. The encoder admits the session and slot first. Stream 0 receives an empty vector. Stream 1 receives the same vector and can retain the picture for an identical view or replace it for a different camera. Return `true` to upload or `false` to cancel and drain. Each callback finishes before its upload is mapped. The vector lives for one frame. Shared NV12 input skips the callback.

For an owned source with `shared: .None`, implement `DxEncodeSource.rgba`. The host calls stream 0 then stream 1 at each zero-based frame. Return tightly packed, top-down RGBA8 already encoded with the BT.709 transfer function. Every alpha value must be 255. Return `.None` to cancel. [`DxEncodePattern`](../pkg/gpu/dx/encode/color.blood) is a diagnostic source with two different backgrounds, a moving white bar and a 20-bit frame counter along the bottom.

The [shared converter](../pkg/gpu/encode/nv12.blood) computes limited-range BT.709 luma per pixel, averages chroma over each centered 2 × 2 block before rounding, and returns interleaved Cb, Cr values to the [mapped D3D12 writer](../pkg/gpu/dx/encode/color.blood). The [allocation plan](../pkg/gpu/dx/encode/resources.blood) validates each row size, pitch, offset and plane boundary. The [upload path](../pkg/gpu/dx/encode/stage.blood) maps only the upload buffer and records two plane copies per view. Each NV12 texture transitions from COMMON to COPY_DEST and back. The queue signals one ready fence for the pair. NVENC waits on that value before reading either texture.

## Share NV12 textures

For direct input set `expected_luid` and `shared: .Some(DxEncodeShared { producer, views })`. The producer must supply the same LUID and valid NT handles in the consumer process. The host opens these handles on the selected device. The caller retains handle ownership. The RGBA callback is unused. Failed imports abort the pair.

1. Supply four distinct single-mip, single-sample, one-layer 2D NV12 textures per view at its exact extent, with default layout and no cross-adapter flag. Supply separate ready and released D3D12 fences per view. Use distinct underlying objects and handles throughout. Duplicate handle values and duplicate returned interface pointers are rejected. The caller must prevent alternate handles to the same underlying resource.
2. Start each channel at a positive `first_value` above its released fence. Reserve the entire sequence without reaching `UINT64_MAX`. For frame `n`, use texture `n % 4`. After the first four frames, wait for the consumer's release of frame `n - 4` before overwriting that slot.
3. Produce limited-range BT.709 NV12 with centered chroma, transition to COMMON and signal ready at `first_value + n`. The producer can run concurrently. It must keep all objects live and stop on consumer failure. Do not rely on a release signal for a rejected or abandoned frame.
4. The host checks [fence progress](../pkg/gpu/dx/encode/fence.blood), passes the ready fence to NVENC and waits on a private completion fence for that view. It signals the producer's release fence only after the picture retires and both mappings have been released. A producer one full ring ahead of the requested value is an error.

## Consume the two streams

Use `report.streams[i].bytes` and `report.streams[i].metadata` together. Serialize the metadata with `std.json.encode` if a separate process handles muxing. The encoder writes no file, audio or container. A successful report has `eos == true` and `frames` packets for **each** stream. This flag records a successful API flush and drain. It does not require an EOS NAL unit in the byte stream.

| Metadata | Meaning |
| --- | --- |
| `codec`, `framing` | `h264` or `hevc`, in `annex-b` format |
| `pixel_format`, `color`, `range` | Decoded `yuv420p`, `bt709`, `limited`. The encoder input is NV12. |
| `packets[n].offset`, `length` | One complete access unit in this stream's byte vector, starting at `offset` and ending before `offset + length` |
| `frame`, `pts`, `dts`, `duration` | Zero-based frame index. Both timestamps equal `frame * fps_den`, duration equals `fps_den`, all in units of 1/`fps_num` seconds. |
| `hw_encode_status` | Raw `hwEncodeStatus` returned for this picture. Keep it alongside the driver version for diagnosis. Lock success uses the return code from the API call. |
| `idr`, `fence_value` | Observed IDR and that stream's private completion value, `frame + 1` |

At 30000/1001 fps, three pictures have PTS and DTS 0, 1001 and 2002 in a 30000 Hz time base. Check adjacent byte ranges, duration and timestamps independently before muxing. The [packet reader](../pkg/gpu/dx/encode/packet.blood) checks lock metadata, size, Annex B start codes, parameter sets at IDRs and slice boundaries. It copies bytes before unlock. It does not decode parameter sets or validate the complete compressed syntax.

## Ownership and failure

The [Windows loader](../pkg/gpu/dx/encode/windows.blood) resolves fixed system DLLs. The [call table](../pkg/gpu/dx/encode/calls.blood) uses the [probe's NVENC 12.2 handshake](windows-probe.md#nvenc-handshake-and-teardown). Required additional function slots after the table header are 4, 11, 16, 17, 18, 25, 26, 30, 31 and 39. The [flat Win64 layouts](../pkg/gpu/dx/encode/abi.blood) match the NVENC 12.2 ABI subset (originally verified against the retired `floki_nvenc_abi.h` header). The input and output heap choices and copy transitions follow the Pure Blood [D3D12 frame renderer](../pkg/gpu/dx/frame/renderer.blood) (replacing the retired `floki_d3d12.c` adapter). No native adapter or external C package is required.

The Win64 C interface for `GetResourceAllocationInfo` (device slot 25), `GetAdapterLuid` (device slot 43) and `GetDesc` (resource slot 10) places a result pointer immediately after `this`. The [COM records](../pkg/gpu/dx/encode/d3d.blood) use the base graphics command list interface. Slot 32 on the device opens shared handles. Slot 38 returns the plane footprints. On a fence, slots 8, 9 and 10 read completion, register the waiting event and signal release.

| NVENC 12.2 record | Bytes | Selected byte offsets |
| --- | --- | --- |
| Preset and config | 5128 and 3584 | Config starts at 8 in the preset. Rate control starts at 40 in the config, codec data at 168, HEVC VUI at 232 and H.264 VUI at 240. |
| Codec input and output depth | Within config | HEVC output 368 and input 372. H.264 output 380 and input 384. Set all active fields to 8, independently of the preset. |
| Initialization | 1800 | Config pointer 88, tuning 136, input format 140 |
| Registration and mapping | 1536 and 1544 | Registration output 32. In the mapping record the registration is at 16 and the mapped handle at 24. |
| D3D12 input or output wrapper | 272 | Mapped handle 8, 64-byte fence point 16, wait value 32, signal value 40, flags 48 |
| Picture | 3360 | PTS 24, duration 32, input wrapper 40, output wrapper 48 |
| Bitstream lock | 1544 | Size 36, PTS 40, duration 48, data pointer 56 |

[Registration](../pkg/gpu/dx/encode/session.blood) covers each NV12 texture and readback buffer. The [picture loop](../pkg/gpu/dx/encode/picture.blood) maps both and keeps fixed wrapper addresses until unlock. Both views are submitted before either lock. `NEED_MORE_INPUT` (17) retains an accepted picture. A later successful send retires the oldest pending output. Four pending pictures block slot reuse. The host then fails the pair and attempts to flush and drain both sessions. It never publishes one view alone.

Inspect `DxEncodeFailure.cause` first, then `cleanup`, `event_close_error` and `unload_failures`. Bits 0 through 3 identify DXGI, D3D12, NVENC and kernel32 unload errors. If `retained_in_flight` is true, **exit the isolated process**. A pending fence or uncertain native lifetime can prevent safe teardown. Do not reuse the submitted textures, event, wrappers or DLL references. Normal cleanup unlocks, unmaps output then input, unregisters in reverse order, destroys the two sessions, drops COM references and releases host storage and modules.

## Verify the path

The [NVENC 13.0 programming guide](https://docs.nvidia.com/video-technologies/video-codec-sdk/13.0/nvenc-video-encoder-api-prog-guide/index.html) describes the DirectX 12 resource lifecycle. The host still negotiates version 12.2. The [12.2 API header](https://raw.githubusercontent.com/FFmpeg/nv-codec-headers/n12.2.72.0/include/ffnvcodec/nvEncodeAPI.h) defines the codec fields and version words.

Use Blood 0.0.30 and the matching lock. Select the CPU tests explicitly. The complete GPU package contains hardware tests.

```sh
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store test pkg/gpu/dx/encode/encode_tests.blood pkg/gpu/dx/encode/guard_tests.blood pkg/gpu/dx/encode/pair_tests.blood pkg/gpu/dx/encode/failure_tests.blood --engine native --dev
```

The tests use CPU-owned vtables, registration handles and synthetic packet fragments. A live acceptance run still needs permission. Capture adapter identity, versions and both sidecars. Test both codecs with unequal dimensions and a fractional clock over multiple GOPs. Decode both outputs to EOF and verify the last frame, frame counts, parameter sets, IDR positions, chroma and color metadata, counter cells and independent camera contents. Repeat with a real same-adapter shared producer and verify slot ownership and release ordering in a trace. Record device and driver errors separately from CPU results.
