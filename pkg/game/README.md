# Gameplay controller, interaction, stealth AI, and deterministic replay

`floki_game` is a Layer 4 zero-capability (`caps: []`) Pure Blood library providing deterministic first-person and third-person gameplay mechanics, raycast prop interaction, spatial triggers, AI stalker perception, and BLAKE3-verified binary save/replay snapshots with zero `std.json` codecs or text parsers (keeping only minimal `std.Json` derives on `StalkerState` and `InteractionWorld` types serialized in CLI `floki proof` reports).

## First-person and third-person controller

[controller/player.blood](controller/player.blood), [controller/camera_rig.blood](controller/camera_rig.blood), and [controller/sweep.blood](controller/sweep.blood) implement `PlayerController`, `CameraRig`, and analytical swept capsule collision on top of `floki_math`:

- Smooth FPS and TPS camera rig using `Quat`, `Mat4`, `perspective_reversed_z_infinite`, and Gribb-Hartmann `Frustum` extraction, with obstacle-clamped wall-peek lean and TPS spring-arm collision pull-in.
- Exponential crouch eye-height transition with a standing ceiling clearance check against world AABB colliders.
- Velocity-coupled procedural head-bob, stamina sprint with exhaustion hysteresis, battery-draining `FlashlightCone` (`Frustum.intersects_cone` ready), authoritative `max_interact_reach_m`, and analytical swept-capsule-vs-AABB collision with earliest time-of-impact resolution and slide planes (preventing thin-wall tunneling at arbitrary displacement speeds).

## Raycast interaction and stateful props

[interact.blood](interact.blood) implements exact ray intersections against `Aabb`, rotated `Obb`, and `Triangle` meshes (`floki_math.Triangle.ray_intersect`) while honoring solid wall occluders. `InteractionWorld` manages:

- Doors (open, close, smooth swing animation, lock, and unlock with inventory key tags).
- Hide spots (closet, under-bed, and locker enter/exit with concealment and clamped peek-slit view angles).
- Pickup and quaternion-turntable inspectable items.
- Power-gated light switches.
- Vehicle seat enter, deterministic bicycle-model driving, and transformed exit placement.

## Spatial trigger volumes and AI stalker perception

[stealth_ai.blood](stealth_ai.blood) provides:

- `Area3D` and `AreaTracker` for deterministic `Enter`, `Stay`, and `Exit` events over `Box`, `OrientedBox`, and `Sphere` volumes with channel masks, sorted simultaneous-entrant `OneShot` single-fire guarantees, and an `floki_graph.TriggerVolume` bridge.
- Spatial acoustic propagation using `floki_audio.SoundPoint`, inverse-square distance attenuation, and ray-cast per-wall dB occlusion loss.
- Capability-free microphone stealth integration (`Silent`, `Whisper`, `Audible`, `Loud`) driving acoustic perception and suspicion accumulation.
- `StalkerAgent` finite state machine (`Patrol`, `Investigate`, `Search`, `Chase`, `Retreat`) with wall-occluded sight cones modulated by crouch, hide-spot concealment, and flashlight visibility boost.

## Deterministic save and input replay

[replay.blood](replay.blood) ties controller, interaction world, triggers, and AI into `GameSession`:

- [Game saves](save/record.blood) use a typed `GameSave` and `GameSnapshotState`. Call `session.save()?`, `encode_save(save)?`, `decode_save(bytes)?` and `GameSession.restore(save, move walls)?`. Restore verifies the canonical static wall digest before returning a live session. Mutating a sealed snapshot invalidates its digest.
- `GameSession.step` validates all frame inputs up front (including authoritative interaction reach and vehicle kinematics), executes atomically via staged commit, and applies hide-spot concealment and peek clamps immediately on entry ticks before stalker vision.
- [Input tapes](save/tape.blood) record fixed-step `InputFrame` sequences including microphone, sound cues and vehicle input. `InputReplayLog.encode` and `InputReplayLog.decode` preserve the complete initial save, consecutive inputs and expected final hash. `execute_replay_log` checks integrity and wall identity before stepping and reports whether the final state matches.

### Binary records

Each record starts with an eight-byte identifier and little-endian schema 1 (`u32`). A final 32-byte BLAKE3 digest covers all preceding bytes. The game identifier is `FLKGSAV1` and the replay identifier is `FLKGRPL1`. The save header carries the 64 lowercase hexadecimal digits of the geometry hash, tick, seed state and tick rate. The tape carries a length-prefixed save, counted input frames and the 64 lowercase hexadecimal digits of the expected final hash.

Integers and finite binary64 values are little-endian. Zero has a single positive representation. Flags and tags occupy one byte. Text is UTF-8 prefixed by its byte count. Lengths and counts use `u64`. A save may occupy up to 16 MiB, a replay up to 64 MiB with at most 524,288 frames. Each text field and non-frame collection is limited to 65,536 bytes or elements respectively. Readers reject unsupported schemas, malformed tags, impossible counts, truncated records, trailing data and noncanonical numbers. There is no text reader or automatic migration.

## Verification

Run `blood --frozen --read-only-store test pkg/game --release --engine native` after syncing the workspace with `blood --frozen check`.

## Fiedler 240 Hz fixed-timestep loop, interpolation, and camera rig library

The `pkg/game/loop/` domain subfolder provides the zero-capability (`caps: []`) VRR simulation pacing, sub-tick transform interpolation, and multi-genre camera rig library:

- [loop/timestep.blood](loop/timestep.blood): `FixedTimestepClock` implements Glenn Fiedler's fixed-timestep accumulator at 240 Hz using exact integer sub-ticks (`99,000,000,000` sub-ticks/s) for drift-free pacing across 60, 75, 90, 120, 144, 165, and 240 Hz displays, spiral-of-death frame-dt clamping, and exact sub-tick `alpha` in `[0.0, 1.0)`.
- [loop/interpolation.blood](loop/interpolation.blood): `TransformHistory` stores `(prev, curr)` `TrsTransform` states per entity and emits both sub-tick interpolated `curr_transform` (`lerp` + shortest-arc `nlerp`) and `prev_frame_transform` row-major `4x4` `f32` matrices for TAA/TSR motion vectors with `@budget(max_heap_allocs: 0)` steady-state updates (`176.60 us` median, `17.66 ns/entity` for 10,000 entities on Ryzen 7 5800X `-O3`, [loop/bench_tests.blood](loop/bench_tests.blood)).
- [loop/camera_rigs.blood](loop/camera_rigs.blood) and [loop/camera_shake.blood](loop/camera_shake.blood): `CameraRigController` unifies `SpringArmCamera` (3rd-person orbit, sphere-inflated obstacle pullback, smooth lag recovery), `FirstPersonCamera` (sinusoidal stride head-bob, walk/look sway, damped spring recoil kick/recovery), `IsometricRtsCamera` (pan/zoom bounds, edge-scroll, smooth rotation snap), `DeadzoneCamera2d` (soft deadzone, velocity lookahead, level bounds, crisp pixel-grid snap), `CameraTraumaShake` (`trauma^2` C2 value-noise translation + roll shake), and `CameraTransition` (`Cut`, `Linear`, `Hermite`, `Dolly`).

Run `blood --frozen --read-only-store test pkg/game/loop --release --engine native` for colocated unit and zero-allocation checks ([loop/loop_tests.blood](loop/loop_tests.blood)).
