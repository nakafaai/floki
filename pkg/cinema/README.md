# Cinema

`floki_cinema` evaluates camera motion and two native projections from one performance. The master is 43:30 and the portrait gate is 9:16. Both use a right-handed world in metres, a camera looking along local -Z, and normalized depth from 0 to 1. Image coordinates start at the top left. The package has no display, device or filesystem requirements.

Bake a single [After Rain](../../docs/after-rain.md) take to share contact, simulation and sound boundaries across the two lenses. Each shutter sample uses the solver state at the corresponding tick.

## Retime a physical contact

The [Rainlight edit](studies/rainlight/study.blood) maps eight seconds of screen time into a continuous physical clock. `rainlight_exposure` samples the falling drops, airborne bead and wet flame at one exposure time. `rainlight_cue` inverts the clock for a 48 kHz track. Changing the shutter must leave the time of the audio contact untouched. Study-specific scenes live under `studies/after_rain/` and `studies/rainlight/`, while editorial timeline and conform modules live under `edit/`.

## Choose a camera

- [`camera_pair_for_shot`](camera_pair.blood) uses the ABI 1 shot, a nominal 24 mm vertical gate and the existing editorial reframe. It returns a `CameraPair` for the renderer.
- [`OpticalCamera.new`](optical_camera.blood) compiles the shot with a finite-focus lens. It returns an `OpticalFrame` when sampled. This contains the same `CameraPair` type, the actual eye, both film gates, exposure compensation, time and solver tick.
- `OpticalCamera.from_rig` accepts a prepared [`CameraRig3D`](moves.blood), a [`VerticalReframeTrack`](reframe.blood), the shot start and optics. Use it for an independent camera angle, a pivot or a timed focus pull. Sample it with the same snapshot and poses as the first camera.

Compile once per shot. Evaluate the world once per sample time and pass that snapshot to the camera. The shot owns `[start_ns, end_ns)`. The optical API checks the shot origin, local time and absolute 240 Hz tick. The caller must select the matching part and shot from the same world revision.

```blood
let camera = floki_cinema.OpticalCamera.new(shot, floki_cinema.Optics {
    aperture_fstop: 2.0, portrait_focal_mm: .Some(32.0),
})?
let state = floki_graph.evaluate(world, part, time)?
let frame = camera.sample(state, .None)?
let wide = frame.cameras.imax
let tall = frame.cameras.vertical
```

The primary camera follows the graph pose. A rack focus keeps the initial sightline parallel as the eye moves. A whip uses the rig's symmetric quintic curve to keep its final approach monotone. An independent rig supplies its own path.

Whips require a nonempty aim ID, an end target, a nonzero sweep and a duration from 180 through 380 ms. The ABI 1 graph accepts positive durations up to 500 ms. Compile the camera during preflight to catch incompatible shots. Whips crossing vertical carry the initial horizon through the sweep to avoid an up-axis flip. A live aim replaces the authored sweep and uses the ordinary world-up convention.

## Focus and framing

[Optics](optics.blood) defaults to a 24 mm sensor height, f/2.8, zero EV compensation and a 0.07 to 10,000 m depth range. The master uses the shot focal length. The portrait lens can have a separate focal length while sharing the eye, sensor height, f-stop and focus plane. Its FOV boost is applied after focusing. The reframe rectangle describes the nominal master window. The actual portrait matrix is authoritative.

For focal length `f` and axial focus distance `s` in the same units, the focused image distance is `f * s / (s - f)`. The vertical field of view is twice the arctangent of half the sensor height divided by that distance. This model includes focus breathing. Both lenses require focus beyond their focal length and inside the clipping range.

- `frame.ray(view, uv, pupil)` takes two normalized pairs. The pupil coordinates are area and azimuth fractions on a circular aperture. Set the area to zero for a centre ray. Independent pupil draws for the same pixel meet on the focus plane.
- `frame.blur_diameter_px(view, depth_m, height)` gives the geometric diameter in pixels at the chosen output height. Supply axial depth within the clipping range, including for off-axis points.
- `frame.frame_point(view, point, margin)` returns normalized image coordinates and depth. It rejects clipped points and points outside the requested inset. A margin of 0.05 reserves five percent along each edge. Check both views where both must contain a subject.

## Actors and speakers

Resolve an [`ActorTarget`](speakers.blood) against the actual rig poses. The default joint is the head, index 5. Joint indices are defined by the [rig](../rig/pose.blood). The lookup checks the actor ID, joint index, finite translation and pose tick. A missing or duplicate target is an error.

Pass empty timing only when all poses are current. A pose stores its tick, so the camera needs explicit times to distinguish samples within a tick. For held animation, supply one `PoseTiming` per pose in the order of the pose array, with its absolute sample time. A hold cannot cross a cut or come from the future. Leave the default zero velocity on held poses. The camera rejects nonzero velocity on any pose sampled before the exposure. For continuous motion at the exposure time, supply the selected joint's world velocity in metres per second.

```blood
let speakers = floki_cinema.SpeakerTrack.new([
    floki_cinema.SpeakerCue {
        target: floki_cinema.ActorTarget { actor_id: "left" },
        start_sample: 48000, end_sample: 60000,
    },
    floki_cinema.SpeakerCue {
        target: floki_cinema.ActorTarget { actor_id: "right" },
        start_sample: 60000, end_sample: 81600, blend_samples: 4800,
    },
])?
let (frame, selection) = camera.dialogue(state, poses, [], speakers, .Reframe)?
```

Cues are ordered, nonoverlapping, half-open intervals on the absolute 48 kHz part clock. These cues select the second actor at 1.25 seconds and take 100 ms to move the target. A blend requires an adjacent predecessor and must fit inside the incoming cue. It interpolates the two current world points with a cubic ease and includes both actor velocities. A cut discards the outgoing donor. A gap restores the authored camera and returns no selection. Seeking in either direction performs a fresh lookup without firing events.

Use the sample range from [RationalRate.frame](../core/clock.blood) or the [dialogue window](../audio/dialogue.blood). Keep the same speaker ID as the [rig track](../rig/speech_track.blood). At 30000/1001 fps, frame 31 starts at sample 49,649 on the audio grid. The camera can select the speaker then, while a new lip closure first appears on solver tick 249. For `speakers[1].blend_samples`, check the second cue's duration and the preceding end. For `camera.pose_time`, verify the pose tick, absolute sample time and current shot start.

| Target mode | Effect |
| --- | --- |
| `.Focus` | Pull focus to axial depth and keep the authored view direction and editorial framing. |
| `.Reframe` | Also steer portrait framing. `focal_shift` centres the horizontal ray immediately. `track_subject` eases from the authored start. Both require a visible master point. |
| `.Aim` | Rotate both views to centre the target, retaining the moving eye and roll. |

A live target takes precedence over an authored focus pull. For a single actor, call `ActorTarget.resolve` and pass its anchor in `FramingTarget` to `camera.sample`. The selection uses explicit editorial IDs. It does not infer a speaker from viseme weights, mix audio or advance physics. If a blend needs two joints on the same actor, the one velocity supplied for that pose applies to both joints.

## Shutter and motion

[`Shutter.window`](shutter.blood) accepts the absolute start and end of a display frame and its owning shot. Use successive clock boundaries, including for fractional frame rates. The default is one midpoint sample at 180 degrees. The angle is in millidegrees from 1 through 360000. Request 1 through 16 samples.

The shot containing the first nanosecond owns the frame. The window centres the open interval inside the frame, trims it at the shot end and distributes equally weighted midpoints over the remaining nanoseconds. An empty interval or insufficient distinct times fails. For each `window.sample(i)`, evaluate the graph and performance at its `time`, generate both projections and accumulate with its `weight`. Keep one set of poses for both views.

The two `CameraPair` velocities are instantaneous NDC per second for a stationary point on the axis at focus depth. Positive Y points up. For a short exposure, multiply by duration in seconds and half the image dimensions, negating Y for screen coordinates. For curved motion, evaluate individual shutter samples. Hard edits have no interpolated motion across the cut.

## Verification and limits

Run from the workspace root with Blood 0.0.30 and the locked dependencies available.

```sh
blood --frozen check pkg/cinema
blood --frozen test pkg/cinema --engine native --dev
blood --frozen lint pkg/cinema
```

The [optical tests](optics_tests.blood) compare circle diameters with pupil rays. [Motion tests](motion_tests.blood) compare velocities with projected differences. [Shot tests](optical_camera_tests.blood) exercise whip boundaries, shutter motion and a reverse angle. [Speaker tests](speakers_tests.blood) use parsed manifests and articulated poses.

The optical path is a CPU library API. ABI 1 JSON has no optical or speaker track fields. The existing renderer uses its own single-sample blur and exposure policy. A renderer must consume these gates, rays, times and EV values to produce physical blur and exposure. The lens models a circular pupil and a flat focus plane. It does not model distortion, diffraction, blade shapes or rolling shutter. Framing checks cover points and clipping only. Occlusion, whole-body coverage and image quality need separate checks.

## Edit and conform

[EditTimeline](edit/timeline.blood) keeps record frames and 48 kHz samples in separate half-open intervals. Supply an [EditIndex](edit/media.blood) from the decoder, including signed presentation timestamps, durations in container ticks, original extent and per-channel sample count. Audio starts at `origin_pts` after removing priming and padding. Use decoded presentation order. Here `bytes` holds the original data. Its `index` must cover at least five output frames and 8,008 stereo sample pairs. The [VFR fixture](edit/media_tests.blood) shows a suitable index.

```blood
let content = floki_cinema.EditContent.of(bytes)
let rate = floki_core.RationalRate.new(30000, 1001)?
let reels: Vec<floki_cinema.EditReel> = [
    floki_cinema.EditReel.new(7, index, floki_cinema.EditLocation { uri: "take-7" }, content)?,
]
let picture = floki_cinema.EditClip { id: 11, reel: reels[0].reference(), start: 0, end: 5 }
let audio = picture.sound(21, rate)?
let cut = floki_cinema.EditTimeline.new(floki_cinema.EditList {
    fps_num: 30000, fps_den: 1001, frames: 5,
    tracks: [
        floki_cinema.EditTrack { id: 1, kind: .Video, clips: [picture] },
        floki_cinema.EditTrack { id: 2, kind: .Audio, clips: [audio] },
    ],
}, reels.view_of())?
let keep = floki_core.IndexRange { start: 1, end: 4 }
let trimmed = cut.trim_pair(reels.view_of(), 11, 21, keep)?
let frame = trimmed.frame(reels.view_of(), 1, .Master)?
frame.require_master()?
```

- [Revise](edit/ops.blood) applies a batch to a new list. Trim keeps record positions. Lift leaves a gap. Ripple shifts the suffix of one track in its own units. Set the sequence length explicitly. Keep the prior list for undo.
- For large files, stream blocks through `std.hash.Blake3.new()` and `hash.update(block)`, then call `EditContent.finish(move hash)`. Save `cut.encode()` and each `reel.record()`. Reopen the index with `EditReel.offline`, then use `EditTimeline.restore`. Relink with the probed index, location and actual content hash. A new take needs a new reel identity. Proxies require matching parent and timing metadata.
- Inspect `cut.missing(reels, range, .Master)` before export. Read `frame.pictures()` and `frame.sound()` in order. Verify each opened input against its digest with `input.verify(content)`. Decode the requested original ranges, preserving channel order. [frame.master](edit/export.blood) accepts matching scene-linear AP1 premultiplied plates and interleaved float PCM. It returns pixels, samples and exact record times for the encoder. All plates must match the requested extent. Constant positive varispeed uses sample hold.
- [changes and affected](edit/damage.blood) return picture and sound ranges separately. Include filter support with `EditContext`. Use `impact.frames(cut.rate())` to schedule complete display intervals.

The [linked trim tests](edit/ops_tests.blood) check audio phase across successive cuts. The [master tests](edit/export_tests.blood) cover original input and format errors. Media decoding and output encoding belong to the caller. The saved decisions use Floki's own versioned list.

## Track a plate

Seed [EditTracker](edit/tracking.blood) on a textured patch, check the correlation margin and reseed after a loss. Use [edit_fit_plane](edit/plane.blood) for a card or wall. Inspect the inlier indices before projecting the corners. The [planar tests](edit/plane_tests.blood) include rotation, occlusion and independent points.

For surveyed 3D landmarks, start with a nearby [EditPose](edit/pose.blood). Use the same camera calibration throughout. Supply focal lengths in pixels and a principal point, or use `EditLens.from_gate` with the sampled film gate, image extent and first radial coefficient. The local camera faces negative Z. The center of the top-left pixel is (0, 0). The radial model multiplies each normalized coordinate by `1 + radial * radius^2` for radii up to two, with coefficients from -0.07 to 1.0.

[edit_fit_camera](edit/fit.blood) accepts 6 to 4,096 observations and a tolerance in pixels. All surveyed points must project in front of the camera in its supported domain. The fit needs a full-rank system and at least six inliers forming a strict majority. It returns camera pose, inlier indices and RMS pixel error. On loss, reacquire the markers. Calibration and world geometry are inputs. For stabilization, `reference.source_pixel(moving, lens, target, depth_m)?` returns the moving plate coordinate at the target's **axial depth in the reference camera**. Check coverage and visibility at the returned location. See the [parallax and recovery tests](edit/pose_tests.blood).

## Animate text

Supply glyph IDs, ink rectangles, kerning and metrics from a licensed font to [edit_layout](edit/text.blood). Its single-direction profile covers printable ASCII, U+00C0 through U+00FF and unpointed Hebrew letters with spaces. Inspect [layout errors](edit/text_tests.blood) for direction changes, complex clusters, missing glyphs and overflow.

[EditLayout.animate](edit/entrance.blood) returns indices into the layout, opacity, origins and transformed ink corners at an integer record tick. Stagger follows visual order. For complex text, supply an externally shaped layout with adjacent glyphs of a cluster sharing their UTF-8 byte range. Marks then share the base's pivot and timing. A visible corner outside the safe box reports its source byte. The caller rasterizes the glyphs. See [rotation and right-to-left examples](edit/entrance_tests.blood).
