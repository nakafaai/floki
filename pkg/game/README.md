# Gameplay controller, interaction, stealth AI, and deterministic replay

`floki_game` is a Layer 4 zero-capability (`caps: []`) Pure Blood library providing deterministic first-person and third-person gameplay mechanics, raycast prop interaction, spatial triggers, AI stalker perception, and BLAKE3-verified save/replay snapshots.

## First-person and third-person controller

[controller.blood](controller.blood) implements `PlayerController` and `CameraRig` on top of `floki_math`:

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

- `GameSaveV1` serializes canonical JSON state pinned by a 32-byte BLAKE3 digest and canonical `world_geometry_hash`, rejecting single-byte tampering and mismatched collision geometry. `decode_save_json` requires an explicit current `version` field and rejects missing, older, or newer values without migration.
- `GameSession.step` validates all frame inputs up front (including authoritative interaction reach and vehicle kinematics), executes atomically via staged commit, and applies hide-spot concealment and peek clamps immediately on entry ticks before stalker vision.
- `InputReplayLog` records fixed-step `InputFrame` sequences bound to `world_geometry_hash` and verifies bit-exact state convergence (`final_hash_a == final_hash_b`) across independent runs and mid-run save/restore splits. Replay readers require explicit current `version` fields on the log and initial save.

## Verification

Run `blood --frozen --read-only-store test pkg/game --release --engine native` after syncing the workspace with `blood --frozen check`.
