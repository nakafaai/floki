# Cinema

`floki_cinema` evaluates physical camera optics, dual native projections (43:30 master and 9:16 portrait), speaker-driven framing, multi-sample shutter windows, editorial timelines/conform, plate tracking, and animated text layouts from a single performance.

- **Capabilities (`package.blood`):** `caps: []` (zero display, device, or filesystem requirements).
- **Dependencies:** `floki_core`, `floki_math`, `floki_graph`, `floki_physics`, `floki_rig`.
- **Coordinate convention:** right-handed metres, camera looking along local `-Z`, normalized depth `[0, 1]`, top-left image origin.
- **Canonical guides:** [After Rain](../../docs/after-rain.md), [Rainlight](../../docs/rainlight.md), [compositing](../../docs/compositing.md), [sharding](../../docs/shards.md).

## Module map

| Area | Modules | Purpose |
| --- | --- | --- |
| Cameras, optics, shutter | [`camera_pair.blood`](camera_pair.blood), [`optical_camera.blood`](optical_camera.blood), [`optics.blood`](optics.blood), [`moves.blood`](moves.blood), [`reframe.blood`](reframe.blood), [`shutter.blood`](shutter.blood), [`speakers.blood`](speakers.blood) | ABI 1 `camera_pair_for_shot`, `OpticalCamera` (`new`/`from_rig`), thin-lens `Optics`, `CameraRig3D` moves/whips, `VerticalReframeTrack`, `Shutter.window`, `SpeakerTrack` |
| Edit, conform, track, text | [`edit/timeline.blood`](edit/timeline.blood), [`edit/media.blood`](edit/media.blood), [`edit/ops.blood`](edit/ops.blood), [`edit/conform.blood`](edit/conform.blood), [`edit/export.blood`](edit/export.blood), [`edit/damage.blood`](edit/damage.blood), [`edit/tracking.blood`](edit/tracking.blood), [`edit/plane.blood`](edit/plane.blood), [`edit/pose.blood`](edit/pose.blood), [`edit/fit.blood`](edit/fit.blood), [`edit/text.blood`](edit/text.blood), [`edit/entrance.blood`](edit/entrance.blood) | `EditTimeline`, `EditReel`/`EditIndex`, trim/lift/ripple ops, AP1+PCM master assembly, dirty-range `damage`, patch/plane/camera pose tracking, text layout and animation |
| Study timelines | [`studies/after_rain/timeline.blood`](studies/after_rain/timeline.blood), [`studies/after_rain/clock.blood`](studies/after_rain/clock.blood), [`studies/after_rain/optics.blood`](studies/after_rain/optics.blood), [`studies/after_rain/performance.blood`](studies/after_rain/performance.blood), [`studies/after_rain/contacts.blood`](studies/after_rain/contacts.blood), [`studies/after_rain/fire.blood`](studies/after_rain/fire.blood), [`studies/after_rain/water.blood`](studies/after_rain/water.blood), [`studies/after_rain/textiles.blood`](studies/after_rain/textiles.blood), [`studies/after_rain/skin.blood`](studies/after_rain/skin.blood), [`studies/after_rain/pod.blood`](studies/after_rain/pod.blood), [`studies/rainlight/study.blood`](studies/rainlight/study.blood) | After Rain shared-boundary take orchestration and Rainlight physical-clock retiming (`rainlight_exposure`, `rainlight_cue`) |

## Optical cameras, speakers, and shutter windows

Compile once per shot with [`OpticalCamera.new`](optical_camera.blood) (or `from_rig` for an independent [`CameraRig3D`](moves.blood) + [`VerticalReframeTrack`](reframe.blood)), evaluate the world once per sample time via `floki_graph.evaluate`, and sample both gates together. A shot owns `[start_ns, end_ns)`.

```blood
let camera = floki_cinema.OpticalCamera.new(shot, floki_cinema.Optics {
    aperture_fstop: 2.0, portrait_focal_mm: .Some(32.0),
})?
let frame = camera.sample(floki_graph.evaluate(world, part, time)?, .None)?
```

- **Optics ([`optics.blood`](optics.blood)):** Defaults to 24 mm sensor height, f/2.8, 0 EV, `0.07..10,000 m` clip range. Focused image distance `f * s / (s - f)` models focus breathing; `frame.ray(view, uv, pupil)` converges pupil samples on the focus plane; `blur_diameter_px` computes geometric CoC; `frame_point` enforces edge insets. Whips require a nonempty aim ID, nonzero sweep, and duration `180..=380 ms` (narrower than ABI 1's 500 ms limit; compile during preflight).
- **Speakers ([`speakers.blood`](speakers.blood)):** `SpeakerTrack` takes ordered, non-overlapping half-open 48 kHz cues sharing IDs with [`../audio/dialogue.blood`](../audio/dialogue.blood) and [`../rig/speech_track.blood`](../rig/speech_track.blood). Resolve [`ActorTarget`](speakers.blood) (default head joint `5` in [`../rig/pose.blood`](../rig/pose.blood)) with explicit `PoseTiming` for held poses (nonzero velocity on held poses is rejected). Modes: `.Focus` (axial focus pull only), `.Reframe` (plus portrait steering), `.Aim` (rotate both views). Live targets override authored focus pulls.
- **Shutter ([`shutter.blood`](shutter.blood)):** `Shutter.window` takes display frame boundaries and the owning shot (first nanosecond owns the frame), supports `1..=360000` millidegrees and `1..=16` midpoint samples, trims at shot end, and exposes instantaneous NDC/s `CameraPair` velocities for short exposures.
- **Optical limits:** CPU library only (no ABI 1 JSON optical/speaker fields). Thin circular pupil and flat focus plane; no lens distortion, diffraction, aperture blades, rolling shutter, or occlusion checks.

## Edit, conform, plate tracking, and text animation

- **Timeline and conform ([`edit/timeline.blood`](edit/timeline.blood), [`edit/media.blood`](edit/media.blood), [`edit/ops.blood`](edit/ops.blood), [`edit/export.blood`](edit/export.blood), [`edit/damage.blood`](edit/damage.blood)):** Keeps video frames and 48 kHz samples in separate half-open intervals keyed by BLAKE3 `EditContent` digests (`EditReel.new` / `offline` / relink). `trim` preserves record positions, `lift` leaves gaps, `ripple` shifts one track suffix. Check `cut.missing(reels, range, .Master)` before passing matching scene-linear AP1 premultiplied plates and interleaved float PCM to [`frame.master`](edit/export.blood); use [`edit/damage.blood`](edit/damage.blood) to compute dirty picture/sound ranges with filter support. Decoding and encoding belong to the caller. See [`edit/media_tests.blood`](edit/media_tests.blood) and [`edit/ops_tests.blood`](edit/ops_tests.blood).
- **Plate tracking and camera fit ([`edit/tracking.blood`](edit/tracking.blood), [`edit/plane.blood`](edit/plane.blood), [`edit/pose.blood`](edit/pose.blood), [`edit/fit.blood`](edit/fit.blood)):** Patch tracking (`EditTracker`), planar homography (`edit_fit_plane`), and 3D landmark PnP (`edit_fit_camera`: `6..=4,096` observations, strict-majority full-rank inliers, top-left `(0, 0)` pixel center, radial `1 + k * r^2` for `r <= 2`, `k in [-0.07, 1.0]`). `reference.source_pixel(moving, lens, target, depth_m)?` stabilizes at reference axial depth.
- **Text animation ([`edit/text.blood`](edit/text.blood), [`edit/entrance.blood`](edit/entrance.blood)):** [`edit_layout`](edit/text.blood) handles single-direction printable ASCII, `U+00C0..U+00FF`, and unpointed Hebrew from caller-supplied font metrics (or externally shaped clusters sharing UTF-8 byte ranges). `EditLayout.animate` outputs visual-order staggered transforms and flags safe-box violations by source byte; the caller rasterizes glyphs.

## Verification

Run from the workspace root with Blood 0.0.30 and locked dependencies:

```sh
blood --frozen check pkg/cinema
blood --frozen test pkg/cinema --engine native --dev
blood --frozen lint pkg/cinema
```
