# Character rig

`floki_rig` builds character body poses, analytical and GPU limb-clearance solves, data-driven wardrobes, FACS facial tracks, schema-2 viseme speech animation, retargeting/contact planting, skinning, scalp/groom sockets, and locomotion (motion matching, inertialization, 1D/2D blend spaces, FABRIK IK, and foot locking).

- **Capabilities (`package.blood`):** `caps: []` (`test_caps: [.Fs, .Env]`).
- **Dependencies:** `math` (`.Blood`), `floki_core`, `floki_math`, `floki_ink`, `floki_graph`.
- **Rotation convention:** double-precision paired `sin`/`cos` half-angle quaternions composed via the [Hamilton product](../math/README.md).

## Module map

| Area | Modules | Purpose |
| --- | --- | --- |
| Pose, skeleton, IK, clearance | [`pose.blood`](pose.blood), [`skeleton.blood`](skeleton.blood), [`ik.blood`](ik.blood), [`elbow.blood`](elbow.blood), [`rig_clearance.blood`](rig_clearance.blood), [`skinning.blood`](skinning.blood) | Joint definitions, pose solver, `solve_elbow_arc`, GPU `rig_clearance` limb sweep, `SkinBinding.bind`/`deform` |
| Morphology, wardrobe, scalp | [`morphology.blood`](morphology.blood), [`wardrobe.blood`](wardrobe.blood), [`scalp/chain.blood`](scalp/chain.blood), [`scalp/groom.blood`](scalp/groom.blood), [`scalp/sockets.blood`](scalp/sockets.blood), [`scalp/view.blood`](scalp/view.blood) | Show-neutral `WardrobeSpec`, `Appearance`, [calibration chart](../core/calibration.blood) sRGB pigments, scalp guide chains and sockets |
| Face, speech, visemes | [`face_facs.blood`](face_facs.blood), [`facs_track.blood`](facs_track.blood), [`speech_track.blood`](speech_track.blood), [`viseme_ipa.blood`](viseme_ipa.blood), [`viseme_schema.blood`](viseme_schema.blood) | `FacsClip` (`facsSchema` 1), `SpeechClip` on 48 kHz clock, 18-channel IPA dictionary, offline `migrate_visemes` |
| Retargeting and contacts | [`retarget.blood`](retarget.blood), [`contacts.blood`](contacts.blood), [`performance.blood`](performance.blood) | `Retargeter.biped`/`bind`, `BreathCycle`, `ContactTarget.capture` / `solve_contacts`, `aim_eyes` |
| Auto-skinning | [`auto_skin/voxel_grid.blood`](auto_skin/voxel_grid.blood), [`auto_skin/geodesic.blood`](auto_skin/geodesic.blood), [`auto_skin/weights.blood`](auto_skin/weights.blood) | Exact SAT interior voxelization, Dionne & de Lasa geodesic voxel distances + Baran & Popovic bone-heat diffusion, top-4 GPU `[u8; 4]` (sum 255) & `SkinBinding` bridge |
| Locomotion and FABRIK | [`motion_matching/database.blood`](motion_matching/database.blood), [`motion_matching/inertializer.blood`](motion_matching/inertializer.blood), [`motion_matching/blend_space.blood`](motion_matching/blend_space.blood), [`motion_matching/delaunay.blood`](motion_matching/delaunay.blood), [`motion_matching/fabrik.blood`](motion_matching/fabrik.blood) | 29-D `MotionDatabase` AABB search, SO(3) `Inertializer`, `BlendSpace1D`/`2D`, constrained `solve_fabrik`, `FootLockState` |

## Elbow swivel, GPU limb sweep, and wardrobe

- **Planted wrist swivel ([`elbow.blood`](elbow.blood)):** `solve_elbow_arc` searches admissible swivel intervals in metres/radians while keeping the wrist fixed (even below `y = 0`). The gap callback must bound changes by elbow displacement plus `deformation` times angular travel; treat blocked or unresolved intervals from `sweep_clearance` as failed solves.
- **GPU limb clearance ([`rig_clearance.blood`](rig_clearance.blood)):** Dispatches groups of 64 over one `RigSweep` per forbidden pair (`b0` count, `t0` jobs, `u0` results; Metal buffers `2`, `0`, `1`). Accept only `RigSweepResult.clear()` (status `1` penetration, `2` unresolved, `3` invalid input). Verify the four reference cases in [`rig_clearance_tests.blood`](rig_clearance_tests.blood) before accepting device output.
- **Data-driven wardrobe ([`wardrobe.blood`](wardrobe.blood)):** Construct `WardrobeSpec` (`GarmentSpec`, `HeadwearSpec`, `AccessorySpec`, `FacialFeatures`) using [`../core/calibration.blood`](../core/calibration.blood) or `PigmentSpec.Rgb` (normalized sRGB; shaders linearize once) and call `build_wardrobe`. For ABI 1 `ActorInstance` manifests, `WardrobeSpec.from_actor` parses structured `key=value` entries (including `#RRGGBB`) and show-neutral descriptors without show-specific hardcoding.

## Import a tagged viseme pose

Runtime speech accepts only `visemeSchema` 2 (18 channels in [`viseme_ipa.blood`](viseme_ipa.blood)). Never guess historical mappings on existing scenes; convert explicitly tagged schema 1 sources offline via [`migrate_visemes`](viseme_schema.blood) or `floki migrate-visemes`:

| Historical IDs (schema 1) | Current channels (schema 2) |
| --- | --- |
| `V00..V02` | `V00..V02` |
| `V03..V07` | `V09..V13` |
| `V08` | `V15` |
| `V09` | `V14` for velars (`/k/`, `/ŋ/`), `V17` for `/h/` (missing IPA fails `migration_V09_requires_ipa`) |
| `V10`, `V11` | `V17` (`/ʔ/`), `V16` (`/w/`) |
| `V12..V17` | `V03..V08` |

`VisemeMigration` preserves weights/confidence and normalizes on `frame()`; `Rig.sample_migrated` verifies speaker ID before evaluation.

## Speech, facial actions, retargeting, and locomotion

- **Speech and FACS tracks ([`speech_track.blood`](speech_track.blood), [`facs_track.blood`](facs_track.blood)):** `SpeechClip.prepare()` and `FacsClip.prepare()` support random-access seeking across cuts on the [48 kHz dialogue clock](../audio/README.md) (`[start_sample, end_sample)`). Tag real alignments `.PhonemeAlignment` and Indonesian character timings `.CharacterEstimate`. Every voiced phone must span at least one 240 Hz solver tick (200 samples; watch fractional cut offsets against the [speaker camera](../cinema/README.md)). `FacsClip` uses `facsSchema` 1 and 240 Hz ticks (strongest overlapping value wins). Neither infers phonemes from PCM.
- **Retargeting, contacts, and skinning ([`retarget.blood`](retarget.blood), [`contacts.blood`](contacts.blood), [`skinning.blood`](skinning.blood)):** Bind `Retargeter.biped` or parent-first `Retargeter.bind` in matching rest posture, apply optional [`BreathCycle`](performance.blood), solve world-space heel/palm `ContactTarget`s with `max_root_shift`, clamp `aim_eyes` (`30 deg` yaw / `20 deg` pitch), and deform meshes via `SkinBinding.bind`/`deform`.
- **Motion matching and FABRIK (`motion_matching/`):** `MotionDatabase` indexes 29-D pose/trajectory features with two-level AABB search and `pose_blake3` digests. `Inertializer` preserves C1 continuity via SO(3) left-Jacobian springs without re-evaluating outgoing clips. `BlendSpace1D`/`2D` interpolate with `Quat.slerp` or `DualQuat.blend` over exact-predicate Delaunay triangles with stable half-turn tie-breaking. `solve_fabrik` enforces hard hinge planes before pole guidance (returning `fabrik.infeasible_chain` when none exist; `reached = false` if valid but out of reach); `FootLockState` finishes fading released anchors before replanting. Keep joint IDs unique and ordered across all database frames and blend samples.

## Verification

Run from the workspace root (when `FLOKI_RIG_WORLDS` is unset, [`rig_tests.blood`](rig_tests.blood) uses `floki_graph.calibration_studio()` in memory):

```sh
blood --frozen test pkg/rig
blood --frozen test pkg/rig/viseme_schema_tests.blood pkg/rig/speech_track_tests.blood
blood --frozen test pkg/rig/wardrobe_tests.blood
blood --frozen test pkg/rig/motion_matching
blood --frozen test pkg/rig -k elbow
blood --frozen test pkg/rig -k "rig clearance"
```

## Real-time skeletal runtime, `.fanim` codec, `AnimGraph`, and 240 Hz notifies

The real-time animation runtime (`realtime/`) adds zero-capability single-precision (`f32`) skeletal playback, GPU skinning palette export, state-machine evaluation, and analytical IK across [`fanim.blood`](realtime/fanim.blood), [`skeleton.blood`](realtime/skeleton.blood), [`pose_eval.blood`](realtime/pose_eval.blood), [`inertial_blend.blood`](realtime/inertial_blend.blood), [`layers.blood`](realtime/layers.blood), [`ik2bone.blood`](realtime/ik2bone.blood), and [`graph.blood`](realtime/graph.blood):

- **Compact binary `.fanim` codec (`encode_fanim`, `decode_fanim`, `PackedQuat48`):** canonical little-endian `FANM` clip format using 48-bit smallest-3 quaternion packing (2-bit dropped-largest index plus three 15-bit signed normalized components with 8-corner geodesic rounding, `< 0.0001 rad` error), compact `f32` translation/scale tracks, root-motion delta tracks, and tick-aligned 240 Hz `AnimNotify` records (`FootstepLeft`, `FootstepRight`, `HitboxOpen`, `HitboxClose`, `ReloadDone`, `VfxBurst`, `AudioCue`, `Custom`) with strict validation on both encode and decode.
- **Breadth-first `f32` skeleton and GPU skinning (`RealtimeSkeleton`, `AnimPoseBuffer`, `SkinJoint32`):** validates parent-before-child ordering (`parent < index`, roots `.None` / `NONE_PARENT`) at construction, bridges directly from `floki_rig`'s 65-joint biped via `RealtimeSkeleton.from_floki_biped` and `JointTransform32.from_joint_pose`, computes single-pass zero-allocation `local_to_model` / `local_to_model_trs`, and exports exact 28-byte `SkinJoint32` (`Joint3d`-compatible `rot` + `trans`) and 64-byte `math.Mat4` skinning palettes.
- **O(1)-amortized sampling and 240 Hz notifies (`ClipSamplingCache`, `sample_clip_into`, `dispatch_notifies_into`):** caches per-track keyframe cursors for sequential playback, extracts wrap-safe `RootMotionDelta`, and dispatches exact tick-aligned notifies across normal and loop-wrapped windows into caller-owned buffers.
- **Bollo `f32` inertialization, blend spaces, layered masks, analytical 2-bone IK, and `AnimGraph` (`InertialBlendState`, `BoneMask`, `BlendSpace1Df`, `BlendSpace2Df`, `solve_two_bone_ik`, `solve_look_at_ik`, `AnimGraphInstance`, `MotionMatchNode`):** provides monotonic quintic-polynomial inertialization cuts with ping-pong history for rapid interrupts, subtree-derived `BoneMask` (`mask_from_subtree`) and additive pose layering, phase-synced 1D/2D Gradient Band locomotion blend spaces, analytical law-of-cosines 2-bone IK with pole alignment and soft extension clamping, clamped head/torso look-at IK, and `MotionMatchNode` bridging directly to `MotionDatabase` without duplicating nearest-neighbor search or Delaunay triangulation.

Run `blood --frozen test pkg/rig/realtime --release --engine native` to verify smallest-3 quaternion accuracy, `.fanim` round-trip and corruption rejection, breadth-first hierarchy parity, Bollo C0/C1 continuity, phase-synced blend spaces, layered masks, analytical IK, `MotionMatchNode` transitions, 240 Hz notifies, and strict `@budget(max_heap_allocs: 0)` hot-path evaluation.

## Automatic geodesic voxel and bone-heat skinning (`auto_skin/`)

The automatic character rigging pipeline (`auto_skin/`) computes smooth top-4 skeletal skin weights directly from raw mesh positions/indices and `JointPose` hierarchies with zero extra package dependencies (`caps: []`):

- **Interior voxel domain ([`auto_skin/voxel_grid.blood`](auto_skin/voxel_grid.blood)):** rasterizes surface triangles using exact 13-axis Akenine-Moller SAT triangle-cube overlap (`voxelize_mesh_domain`) and 6-connected exterior air flood-fill, compacting interior and surface voxels into `VoxelDomain` so air gaps between splayed fingers, arms, and torso form exact zero-flux barriers. `bones_from_hierarchy` derives `AutoSkinBone` segments directly from `JointPose` arrays and parent indices.
- **Geodesic voxel binding and bone-heat diffusion ([`auto_skin/geodesic.blood`](auto_skin/geodesic.blood)):** runs air-gap-safe multi-source Dijkstra (`solve_geodesic_bone_heat`, Dionne & de Lasa 2013) to warm-start a hoisted zero-allocation matrix-free Jacobi-PCG solver for Baran & Popovic (2007) bone-heat equilibrium `(-L + H) w_j = H p_j` over the compact active voxel graph.
- **Vertex interpolation and `SkinBinding` bridge ([`auto_skin/weights.blood`](auto_skin/weights.blood)):** trilinearly interpolates active voxel weights to mesh vertices (`auto_skin_mesh`, `auto_skin_from_hierarchy`), selects top-4 normalized influences, quantizes GPU weights via largest-remainder rounding (`quantize_skin_weights_u8`, exact `[u8; 4]` sum `255`), and emits `Vec<WeightedVertex>` ready for `SkinBinding.bind` and `SkinBinding.deform`.
- **Verification ([`auto_skin/weights_tests.blood`](auto_skin/weights_tests.blood)):** rigs a 28-joint hunched 5-fingered creature (`~246 ms` in `-O3` native on Apple M3 Pro), binds via `SkinBinding.bind`, solves a 2-bone IK wall-reach pose, and proves exact `255` GPU weight sums, smooth elbow blending, zero left/right hand bleed, zero torso-to-finger bleed, and individual finger isolation.

Run `blood --frozen test pkg/rig/auto_skin --release --engine native` to verify the automatic rigging suite.
