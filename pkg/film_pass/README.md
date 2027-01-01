# Shared film passes

The [Metal recorder](../film_metal/README.md) and [Direct3D recorder](../film_gpu/README.md) share the [scene scissors, turbulence tables and stitch frequencies](scene.blood), [entry names](kernels.blood) and [contact shading program](contact.blood). These pure operations depend on ink and visibility. They have no device bindings.

[Vis3dTiming](evidence.blood) reports visibility and ink GPU time in nanoseconds, ray-query activation and triangle count. To inspect sample evidence, use the recorder's `visibility_counts` call with the original surface table. It returns `VisibilityCounts` for all four lanes of every pixel. The shared strip reader verifies the plane sizes and table digest before counting paint, misses, ambiguities and inconsistent witnesses. It processes at most 64 rows at a time in each recorder.

## Render one independent ink frame

Use [`render_ink_frame`](frame.blood) in a recorder that owns a session and a fixed extent. Pass the width and height, a compiled scene, optional geometry, exactly four writable RGBA8 bytes per pixel and a `floki_visibility.Probe`. The empty probe skips the per-path read. The [Windows session](../film_gpu/frame.blood) supplies five synchronous callbacks.

| Callback | Contract |
| --- | --- |
| `clear()` | Reset local visibility and retained tile history without failing. |
| `bind(vis, packet)` | Upload the borrowed coverage words for this geometry before returning. |
| `draw(scene, mut dst)` | Submit the validated scene and read its color into the supplied buffer. |
| `timing()` | Read GPU timestamps for the completed exposure. |
| `read(area, include_paths)` | Return owned [samples](../visibility/README.md#read-four-samples-per-pixel) from the resident exposure. Only the exact probe requests path masks. |

Plain ink rejects bound paths and nonempty probes. It clears the gate before drawing and returns `.None`. With geometry, the pass compiles coverage once and reads timing, the optional probe and [counts](evidence.blood) in that order. The returned `InkEvidence` survives the next draw. Counts cover every sample, including misses and inconsistent witnesses. Each strip spans at most 64 rows.

[`validate_ink_scene`](frame.blood) checks each paint against the compiled pixel buffer before any coverage upload or draw. A [patterned receiver](../ink/README.md#light-a-repeating-pattern-across-a-planar-receiver) needs separate ranges for its pigment tile and linear field. A missing, overlapping or truncated range fails with `.Scene` in both plain and covered frames.

The pass clears the gate on every return or failure, including rejection before upload. `InkError` distinguishes extent, scene, camera feed, coverage and evidence failures. Callback failures propagate. Discard the destination on failure because the color read can finish before an evidence read fails.

A Git consumer can pin `pkg/film_pass`, `pkg/ink` and `pkg/visibility` at one Floki revision with `caps: []`. The [recording tests](frame_tests.blood) exercise the callbacks without FFI. The Direct3D implementation still requires a local host with `std.Unsafe` and `FilmGpuHost`. This package cannot open a device.

Run `blood --frozen test pkg/film_pass pkg/film_gpu/film_gpu_tests.blood pkg/film_gpu/frame_tests.blood --engine native --skip-tag hardware` to check the lifecycle, scene math, evidence and shader entries without a device.
