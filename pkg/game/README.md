# Gameplay controller, interaction, stealth AI, and deterministic replay

`floki_game` is a Layer 4 zero-capability (`caps: []`) Pure Blood library providing deterministic first-person and third-person gameplay mechanics, raycast prop interaction, spatial triggers, AI stalker perception, and BLAKE3-verified save/replay snapshots.

## First-person and third-person controller

[controller.blood](controller.blood) implements `PlayerController` and `CameraRig` on top of `floki_math`:

- Smooth FPS and TPS camera rig using `Quat`, `Mat4`, `perspective_reversed_z_infinite`, and Gribb-Hartmann `Frustum` extraction, with obstacle-clamped wall-peek lean and TPS spring-arm collision pull-in.
- Exponential crouch eye-height transition with a standing ceiling clearance check against world AABB colliders.
- Velocity-coupled procedural head-bob, stamina sprint with exhaustion hysteresis, battery-draining `FlashlightCone` (`Frustum.intersects_cone` ready), and deterministic sub-stepped capsule-vs-AABB collision sweep with ground sliding.

## Raycast interaction and stateful props

[interact.blood](interact.blood) implements exact ray intersections against `Aabb`, rotated `Obb`, and `Triangle` meshes (`floki_math.Triangle.ray_intersect`) while honoring solid wall occluders. `InteractionWorld` manages:

- Doors (open, close, smooth swing animation, lock, and unlock with inventory key tags).
- Hide spots (closet, under-bed, and locker enter/exit with concealment and clamped peek-slit view angles).
- Pickup and quaternion-turntable inspectable items.
- Power-gated light switches.
- Vehicle seat enter, deterministic bicycle-model driving, and transformed exit placement.

## Spatial trigger volumes and AI stalker perception

[stealth_ai.blood](stealth_ai.blood) provides:

- `Area3D` and `AreaTracker` for deterministic `Enter`, `Stay`, and `Exit` events over `Box`, `OrientedBox`, and `Sphere` volumes with channel masks, repeatable or one-shot modes, and an `floki_graph.TriggerVolume` bridge.
- Spatial acoustic propagation using `floki_audio.SoundPoint`, inverse-square distance attenuation, and ray-cast per-wall dB occlusion loss.
- Capability-free microphone stealth integration (`Silent`, `Whisper`, `Audible`, `Loud`) driving acoustic perception and suspicion accumulation.
- `StalkerAgent` finite state machine (`Patrol`, `Investigate`, `Search`, `Chase`, `Retreat`) with wall-occluded sight cones modulated by crouch, hide-spot concealment, and flashlight visibility boost.

## Deterministic save and input replay

[replay.blood](replay.blood) ties controller, interaction world, triggers, and AI into `GameSession`:

- `GameSaveV1` serializes canonical JSON state pinned by a 32-byte BLAKE3 digest and rejects single-byte tampering.
- `InputReplayLog` records fixed-step `InputFrame` sequences and verifies bit-exact state convergence (`final_hash_a == final_hash_b`) across independent runs and mid-run save/restore splits.

## Verification

Run `blood --frozen --read-only-store test pkg/game --release --engine native` after syncing the workspace with `blood --frozen check`.
