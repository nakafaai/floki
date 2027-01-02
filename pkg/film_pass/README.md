# Shared film passes

The [Metal recorder](../film_metal/README.md) and [Direct3D recorder](../film_gpu/README.md) share the [scene scissors, turbulence tables and stitch frequencies](scene.blood), [entry names](kernels.blood) and [contact shading program](contact.blood). These pure operations depend on ink and visibility. They have no device bindings.

[Vis3dTiming](evidence.blood) reports visibility and ink GPU time in nanoseconds, ray-query activation and triangle count. To inspect sample evidence, use the recorder's `visibility_counts` call with the original surface table. It returns `VisibilityCounts` for all four lanes of every pixel. The shared strip reader verifies the plane sizes and table digest before counting paint, misses, ambiguities and inconsistent witnesses. It processes at most 64 rows at a time in each recorder.

## Render one independent ink frame

Use [`render_ink_frame`](frame.blood) in a recorder that owns a session and a fixed extent. Pass an `InkFrameTarget` (width, height, and optional `floki_visibility.Probe`), a compiled scene, optional geometry, exactly four writable RGBA8 bytes per pixel, and a slice of camera feeds. Use `[]` for a frame without secondary cameras. The empty probe skips the per-path read. The [Windows session](../film_gpu/frame.blood) supplies six synchronous callbacks.

| Callback | Contract |
| --- | --- |
| `clear()` | Reset local visibility and retained tile history without failing. |
| `bind(vis, packet)` | Upload the borrowed coverage words for this geometry before returning. |
| `submit(scene)` | Execute the validated operations in order, including any plate saves. |
| `read_color(mut dst)` | Copy the receiver's RGBA8 result into the supplied buffer once. |
| `timing()` | Read GPU timestamps for the completed exposure. |
| `read(area, include_paths)` | Return owned [samples](../visibility/README.md#read-four-samples-per-pixel) from the resident exposure. Only the exact probe requests path masks. |

Plain ink rejects bound paths and nonempty probes. It clears the gate before drawing and returns `.None`. With geometry, the pass compiles coverage once and reads timing, the optional probe and [counts](evidence.blood) in that order. The returned `InkEvidence` survives the next draw. Counts cover every sample, including misses and inconsistent witnesses. Each strip spans at most 64 rows.

[`validate_ink_scene`](frame.blood) checks each paint against the compiled pixel buffer before any coverage upload or draw. A [patterned receiver](../ink/README.md#light-a-repeating-pattern-across-a-planar-receiver) needs separate ranges for its pigment tile and linear field. A missing, overlapping or truncated range fails with `.Scene` in both plain and covered frames.

The pass clears the gate on every return or failure, including rejection before upload. `InkError` distinguishes extent, scene, camera feed, coverage and evidence failures. Callback failures propagate. Discard the destination on failure because the color read can finish before an evidence read fails.

A Git consumer can pin `pkg/film_pass`, `pkg/ink` and `pkg/visibility` at one Floki revision with `caps: []`. The [recording tests](frame_tests.blood) exercise the callbacks without FFI. The Direct3D implementation still requires a local host with `std.Unsafe` and `FilmGpuHost`. This package cannot open a device.

## Retain GPU plates

[`RetainedPlateIndex`](retained.blood) owns a parameterized retained plate index for RGBA8 surfaces with `caps: []` and zero FFI. Construct it with `RetainedPlateIndex.new(width, height, first_slot, slot_count, budget_mb)`. The index uses Blood's first-party `gpu` package for `LruIndex`, `CacheKey`, `FrameRing` and `CacheHeader`. It carries no show slot names, fixed offsets or show magic values. Slots are returned as `first_slot + lru_slot`, so callers can reserve fixed slots before or after the dynamic range.

`acquire` returns `(slot, was_hit)` and evicts the least-recently-used entry when the slot cap or byte budget is full. `acquire_unpinned_sized` and `acquire_unpinned` accept a pinned slot set and append every evicted slot to `evicted_out`; they never evict or alias a pinned slot. `touch`, `touch_slot`, `set_slot_bytes` and `evict_over_budget_unpinned` maintain recency and byte accounting after sub-plate tight sizing. `live_cap` reports the simultaneous full-frame capacity allowed by both the slot count and byte budget. `slot_cap` reports the configured LRU capacity. The budget floor reserves up to `RETAINED_MIN_LIVE_PLATES` full-frame plates when the requested MiB cap is smaller, unless `slot_count` itself is smaller. `slot_vram_bytes` reports the tracked bytes for a live slot.

`retained_plate_key(domain, label)` derives a domain-separated `gpu.CacheKey`. `encode_cache_blob` and `decode_cache_blob` frame arbitrary binary payloads with the 48-byte `gpu.CacheHeader`, taking magic, version, device hash and source hash as explicit arguments; `decode_cache_blob` checks every header field, the payload length and the payload digest.

Run `blood --frozen test pkg/film_pass/retained_tests.blood` for the CPU checks. They cover zero-size slots, reuse, eviction, pinned protection, multi-victim eviction, byte-budget trimming, explicit slot ranges, clamping, the parameterized frame ring and cache envelope verification. These checks use private memory and open no graphics device. The device-side plate texture pool and Metal or D3D12 backends are separate work.

## Render a mirror or camera insert

Supply one [`CameraFeed`](camera.blood) per distinct camera slot read by the receiver. Each feed has a full-size source canvas and its own nonempty `Vis3dScene`. The receiver retains its aperture, projection and blend. Several blits or plate mattes can sample one view in the same frame.

- Slots below `VISIBILITY_PLATE_BASE` belong to ordinary persistent plates. `INLINE_PICTURE_SLOT` requires an earlier save in the receiver. The intervening slots 240 through 254 require fresh camera feeds.
- Missing, extra or duplicate producers and receiver writes to camera slots fail with `.CameraFeed`. A camera source must draw ink without saving or reading other plates.
- The pass compiles the source at identity, appends the full-size save before planning coverage and submits the covered view. It reads the requested probe and clears that camera's visibility and tile history before binding the next view. Only a successful sequence reaches the receiver.

Recorder authors call [`validate_ink_scene(width, height, scene, feeds)`](frame.blood) once per exposure. Omitting the slice disallows external reads. Both direct blits and alpha or luminance plate mattes count as reads. For each admitted source, use [`feed.compile(width, height)`](camera.blood) before building coverage with the feed's own geometry. Its final save is legal only inside that producer.

With a covered receiver and a nonempty probe, `InkEvidence.feeds` contains one [`CameraEvidence`](camera.blood) per supplied feed in input order. Each records the slot, source camera and owned samples at the same rectangle in source pixels. The receiver's timing, counts and probe stay separate. With an empty probe, the feeds still render and the evidence list is empty. A plain receiver can use feeds without a probe.

Each call consumes the views for one exposure. A resident texture never satisfies another call, including after a failed save, probe or receiver read. Resupplying the source renders it again. The [camera tests](camera_tests.blood) exercise this contract without a device.

Run `blood --frozen test pkg/film_pass pkg/film_gpu/film_gpu_tests.blood pkg/film_gpu/frame_tests.blood pkg/film_gpu/camera_tests.blood --engine native --skip-tag hardware` to check the lifecycle, scene math, camera rays, evidence and shader entries without a device.

## Zero-FFI film device, custom passes and roofline telemetry

[`ink_device.blood`](ink_device.blood) defines the capability-free (`caps: []`, `ffi: .None`) `FilmInkDevice`, `FilmRooflineDevice`, and `FilmPassDevice` service contracts so show repositories can drive F1/F2 scene rendering, zero-readback covered 3D-visibility submission (`submit_vis_scene`), retained multi-probe and strip visibility readbacks (`InkFrameTarget.retain_visibility`, `readback_visibility_samples`, `clear_visibility`), F3 retained plates, F4 async H.264/HEVC video encoding (`InkVideoCodec`, `qp`, `gop`, and `custom_finish_fallback` for drivers lacking direct NV12 UAVs), audio playback, and F5 show-authored custom compute passes without raw FFI or `std.Unsafe`.

[`custom_pass.blood`](custom_pass.blood) validates F5 custom compute pass requests (`CustomKernelSpec`, `CustomDispatchStep`, `CustomDispatchRequest`, `Nv12Layout` with 256-byte row pitch and 512-byte UV plane alignment, slot ranges `t0..t11` and `u0..u5`, optional explicit Metal `[[buffer(slot)]]` bindings via `metal_slot` / `metal_params_slot` / `metal_params_words` over `0..15`, strict IEEE math flags and deterministic SHA-256 kernel digests for zero-recompile pipeline caching).

[`roofline.blood`](roofline.blood) provides pure hardware roofline accounting (`HardwareProfile`, `StageTraffic`, `StageRoofline`, `FrameRooflineReport`) comparing measured per-stage GPU time, PCIe transfer bytes and VRAM traffic against RTX 4070 Ti and Apple M3 Pro bandwidth floors. Run `blood --frozen test pkg/film_pass --engine native` to verify all contracts offline without a device.
