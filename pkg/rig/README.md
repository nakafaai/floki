# Character rig

The rig builds body geometry, expression controls and speech poses for the renderer. The [morphology rules](morphology.blood) use body dimensions, posture and garment descriptions. [Facial actions](face_facs.blood) determine the pose of the eyes, mouth and accessories.

The [pose solver](ik.blood) constructs X, Y and Z rotations from paired sine and cosine values in double precision. Rotations compose with the [Hamilton product](../math/README.md). A rotation about one axis stores the sine of the half angle in that component and the cosine in the scalar component.

## Keep a wrist planted through a turn

Pass an [ElbowArc](elbow.blood) to `solve_elbow_arc` with the union of
admissible swivel intervals and a callback returning the smallest signed
gap among all forbidden pairs. Use metres and radians. The previous limb
transports the pole. With no history, the requested pole defines zero.
An interval crossing the seam starts above its end. Equal bounds lock
the elbow. The wrist stays fixed even below world zero.

The callback must bound gap changes by elbow displacement plus
`deformation` times angular travel. Include garment ease in the gap.
For successive samples, pass the bound on relative travel per normalized
tick to `sweep_clearance`. Treat a blocked or unresolved result as a
failed solve. Use the [GPU sweep](rig_clearance.blood) for device
batches. Run `blood --frozen test pkg/rig -k elbow` for the
[scalar fixtures](elbow_tests.blood).

## Sweep fitted limbs against moving solids

Dispatch [rig_clearance](rig_clearance.blood) in groups of 64. Use one
`RigSweep` per forbidden pair, in metres relative to the obstacle. Each
endpoint stores xyz and radius. Each box stores its half extents and an
upper bound on nonlinear displacement during the tick. Supply the job
count in b0, jobs in t0 and results in u0. Metal uses buffers 2, 0 and 1
respectively. The two backends share one kernel.

Accept only `RigSweepResult.clear()`. Status 1 reports a penetrating time
and bone station, 2 an unresolved interval and 3 invalid input. For a
unit box and radius 0.1, a stationary vertical segment at x=1.2 clears.
Moving that segment to x=-1.2 in one tick crosses the box at t=0.5.
At x=1.1 the numerical guard requires refinement. A negative radius is
invalid. Check the [host layout](rig_clearance_tests.blood) with
`blood --frozen test pkg/rig -k "rig clearance"` and compare those four
cases on the target device before accepting dispatch evidence.

## Material calibration

Garments, hair, eye surfaces and facial details use the [shared calibration chart](../core/calibration.blood). The rig returns normalized sRGB components. Shaders and scene assembly convert them to linear light once. Neutral steps provide repeatable contrast. Explicit fabric and accessory colors select named chromatic controls.

Run `blood --frozen test pkg/rig` from the workspace root with Blood 0.0.26 and the locked dependencies to check the rig with the bundled scene.

## Import a tagged viseme pose

The scene ABI and mouth dictionary are separate versions. ABI 1 scenes still use the current 18 channels. Use [`migrate_visemes`](viseme_schema.blood) on explicitly tagged imports. Set `visemeSchema` to 1 for the historical dictionary or 2 for the current one. Keep the speaker, language, reading mode and timing source with each pose.

| Historical IDs | Current channels |
| --- | --- |
| V00 through V02 | V00 through V02 |
| V03 through V07 | V09 through V13 |
| V08 | V15 |
| V09 | V14 for a velar such as /k/ or /ŋ/, V17 for /h/. Missing IPA fails with `legacy_V09_requires_ipa`. |
| V10, V11 | V17 for /ʔ/, V16 for /w/ |
| V12 through V17 | V03 through V08 |

Use the [current dictionary](viseme_ipa.blood) for the full phone list. `VisemeMigration` keeps every original weight and confidence value. Its `frame()` method checks the mapping again and normalizes after combining contributions. `Rig.sample_migrated` checks the speaker ID and evaluates the pose at the requested time. Existing scenes are never guessed to be legacy data.

Run `blood --frozen test pkg/rig/viseme_schema_tests.blood` for all 18 IDs, the 26 Indonesian letter names, explicit vowel distinctions and invalid imports.

## Sample speech and facial actions

Prepare one [SpeechClip](speech_track.blood) per speaker and one [FacsClip](facs_track.blood) per actor. Keep the original annotations. The prepared tracks support seeking in any order. Sample both from the same absolute part time across camera cuts.

```blood
let speech = clip.prepare()?
let actions = face.prepare()?
let actor = actions.at(base, time)?
let rig = floki_rig.Rig {}
let pose = rig.speak_track(actor, time, speech)?
let detail = floki_rig.face_detail(actor, pose)?
let parts = floki_rig.primitives(actor, pose)?
```

Each phone spans `[start_sample, end_sample)` on the [48 kHz dialogue clock](../audio/README.md). Provide IPA and, if known, a consistent dictionary ID. Use `sil` or leave a gap for silence. Use `SpeechClip.estimate` with `.CharacterEstimate` for Indonesian character timings. Only tag actual phone alignments with `.PhonemeAlignment`. Confidence describes the annotation and leaves the lip motion unchanged.

A solver tick spans 200 samples. The [speaker camera](../cinema/README.md) can switch at sample 49,649. The next eligible pose is tick 249 at sample 49,800. A voiced interval must include at least one tick. For `phones[2].off_grid`, adjust the third interval to include a tick. For `phones[2].start_sample`, check the previous end for overlap.

Use `facsSchema` 1 and absolute 240 Hz ticks for actions. Order onset, peak, release and exclusive end, with peak before end. Overlapping copies take the strongest value. Supply the original actor to each `at` call and keep the returned actor with the pose. The two sides of the face carry detail beyond the packed channels.

## Transfer motion and plant contacts

1. Bind [Retargeter.biped](retarget.blood) once using both actors in the same rest posture. For explicit joint pairs use `Retargeter.bind` in parent-first order. Supply unit quaternions and local twist limits in radians. Use `transfer` for joints alone or `pose` with a body performance and the target face at the same tick.
2. Apply optional [BreathCycle.apply](performance.blood) before [solve_contacts](contacts.blood). Capture each heel or palm with `ContactTarget.capture` at planting and reuse that world target in metres. Budget pelvis movement with `max_root_shift`. Inspect each `reach` and `error_m`, including for unreachable goals. The optional `support_error_m` measures horizontal balance.
3. Use `aim_eyes` after the solve for a world point ahead of the head. Eye rotation is limited to 30 degrees of yaw and 20 degrees of pitch. Prepare [SkinBinding.bind](skinning.blood) once with rigid bind frames and weighted vertices. Pass the final joints in bind order to `deform`. Share the resulting pose and geometry between views.

The [motion tests](retarget_tests.blood), [contact tests](contacts_tests.blood) and [skin tests](skinning_tests.blood) exercise two body sizes and invalid bindings. The [speech tests](speech_track_tests.blood) cover all 200 sample offsets. These APIs consume supplied timing and geometry. They do not infer phonemes from PCM or add fields to ABI 1 scenes.

## Motion matching, blend spaces, FABRIK IK and foot locking

[Motion matching and IK](motion_matching.blood) adds four zero-capability locomotion subsystems:

- **Motion matching (`MotionDatabase`):** stores 29-dimensional normalized pose and future trajectory features (root velocity, future 0.2s/0.4s/0.6s positions and facing directions, foot positions, foot velocities and contact flags) with weighted Euclidean scoring, continuation bias against frame thrashing, two-level AABB accelerated nearest-neighbor search (`search_best_frame`), and canonical BLAKE3 pose hashing (`pose_blake3`).
- **Inertialization (`Inertializer`):** critically damped spring-damper pose transitions guaranteeing C1 continuity (matching both pose and velocity at `dt = 0`) across cuts without double-evaluating outgoing clips.
- **1D and 2D blend spaces (`BlendSpace1D`, `BlendSpace2D`):** sorted 1D parameter interpolation and Bowyer-Watson Delaunay-triangulated 2D barycentric interpolation with convex-hull boundary edge projection and exact unit weight sums, blending bone transforms with `Quat.slerp` or `DualQuat.blend`.
- **FABRIK multi-bone IK and foot locking (`solve_fabrik`, `FootLockState`):** iterative multi-bone inverse kinematics with pole-vector swivel, hinge plane and cone bend constraints, paired with terrain-aware hysteresis foot locking and smoothstep contact blending.

Run `blood --frozen test pkg/rig/motion_matching_tests.blood` to verify AABB search equivalence against the linear oracle, C1 inertialization continuity, 2D blend-space vertex reproduction, FABRIK convergence and zero-slide stance locking.
