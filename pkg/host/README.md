# Generic title host and cross-OS FPS controls

`floki_host` is the Layer 5 host library for generic Floki titles. It wires 240 Hz gameplay, narrative, HUD batching, resident 3D world lowering (`S3DC`/`S3DF`), 48 kHz audio queueing, progressive `.fpak` verification, binary persistence, telemetry and cross-OS FPS controls without opening a window or presenting a GPU frame.

- **Capabilities ([`package.blood`](package.blood)):** `caps: [.Fs, .Stdio, .Env]`; empty FFI export list (`symbols: []`); links `floki_gpu` with `allow_ffi: true`.
- **Dependencies:** `floki_core`, `floki_math`, `floki_cache`, `floki_graph`, `floki_audio`, `floki_title`, `floki_game`, `floki_narrative`, `floki_hud`, `floki_scripting`, `floki_gpu`.

## Module map

| Module | Key symbols | Purpose |
| --- | --- | --- |
| [`runtime.blood`](runtime.blood) | `TitleRuntime` (`boot`, `step`, `step_measured`, `save`, `restore`, `attach_pak`, `state_digest`, `telemetry_receipt`) | 240 Hz gameplay, narrative, optional mod tick, audio and saves |
| [`driver.blood`](driver.blood) | `TitleDesktopHost` (`open`, `pump_frame`, `save_slot`, `load_slot`, `save_settings`, `rebind`), `DesktopFrame` | Window/input integration, bounded catch-up backlog, slot I/O |
| [`scene.blood`](scene.blood) | `TitleRuntime.scene`, `build_host_hud`, `runtime_choice_labels` | `DesktopScene` camera, lights, flashlight, HUD draw list and choices |
| [`hud_batch.blood`](hud_batch.blood) | `build_hud_render_packet`, `HudRenderPacket.validate` | Renderer-neutral HUD vertices, indices, scissors, draw runs, MSDF atlas metadata |
| [`world_bridge.blood`](world_bridge.blood) | `HostWorldBridge`, `HostWorldCatalogDelta`, `HostWorldFrame`, `encode_host_catalog_delta`, `encode_host_world_frame` | Resident `S3DC`/`S3DF` lowering with motion vectors, shadow spots, 0 B steady-state static work |
| [`audio.blood`](audio.blood) | `AudioRing48k`, `AudioSynth`, `HostAudioSourceKind` | 19,200-frame stereo float ring (`ProceduralBed` vs bit-exact `AuthoredClip`) |
| [`pak.blood`](pak.blood) | `TitlePak`, `TitlePakLoader` (`begin`, `hash_step`, `step`, `finish`) | On-demand and budget-bounded progressive `.fpak` verification, pins and reload |
| [`settings.blood`](settings.blood), [`save.blood`](save.blood), [`checkpoint.blood`](checkpoint.blood) | `HostSettings`, `TitleSave`, `encode_title_save`, `decode_title_save` | Fail-closed atomic binary settings (`FLKHCFG1`), saves (`FLKHSAV1`) and story checkpoints (`FLKSTOR1`) |
| [`fps_host.blood`](fps_host.blood), [`types.blood`](types.blood) | `FpsHost`, `FpsControls`, `FpsAction`, `HostMetrics` | Cross-OS FPS/stealth controls (`Win32Dxgi`, `MacOsMetal`, `LinuxWaylandX11`) and zone metrics |

## Runtime, driver and world bridge

- **`TitleRuntime` ([`runtime.blood`](runtime.blood)):** `boot` validates `TitleSpec` and `RuntimeLevel` to construct a 240 Hz `floki_game.GameSession` with `Area3D` triggers, interactables, optional `StalkerAgent`, narrative director and optional mod `tick`. `step` advances all stages in fixed order using typed Blood records (zero JSON); `step_measured` times unmeasured zones with `std.perf.now_ns()` without fabricating `0 ns` samples. `set_authored_audio` / `clear_authored_audio` switch `AudioSynth` between `ProceduralBed` and bit-exact 48 kHz stereo `AuthoredClip` playback. `telemetry_receipt` emits only when both `enabled` and `log_consent` are true.
- **`TitleDesktopHost` ([`driver.blood`](driver.blood)):** `pump_frame` processes window, keyboard, raw-mouse, gamepad and mic events; latches edges and mouse look across sub-tick frames (clearing edges on pause, unfocus, minimize, close and `load_slot`); bounds catch-up at `HOST_MAX_ACCUMULATED_TICKS` (reporting `backlog_ticks` and `dropped_elapsed_ns`); routes story choice selection; and emits `DesktopFrame`.
- **Scene, HUD and [`HostWorldBridge`](world_bridge.blood):** `scene` builds `DesktopScene` and `build_host_hud` renders `floki_hud` subtitles/menus; `build_hud_render_packet` produces a SHA-256-verified `HudRenderPacket` (`msdf-rgba8`) for any GPU backend. `HostWorldBridge` lowers Reverse-Z cameras, mesh instances with previous-frame transforms, enabled lights and active shadow-casting flashlights into `HostWorldCatalogDelta` (`.None` on steady-state frames) and `HostWorldFrame`, encoded as deterministic `S3DC`/`S3DF` binary packets with BLAKE3 digests.

## Persistence and pak verification

`settings.bin` and `slot-N.save` use atomic writes and strict binary codecs (zero JSON). Missing settings select defaults; malformed files fail closed without mutating live state.

| Record | Magic | Ceiling | Payload |
| --- | --- | --- | --- |
| [`HostSettings`](settings.blood) | `FLKHCFG1` | 106 B | Schema 1, volume/sensitivity/text scale, 6 flags, <= 12 ascending key overrides (`rebind`: `Bound`/`Unchanged`/`Conflict`/`Swapped`), SHA-256 |
| [`TitleSave`](save.blood) | `FLKHSAV1` | 40 MiB | Schema 1, title/plan/level/wall/mod pins, tick, seed, [`GameSave`](../game/save/record.blood), optional `FLKSTOR1` [checkpoint](checkpoint.blood), optional VM snapshot (<= 17 MiB), SHA-256 |

`TitleRuntime.restore` verifies every identity pin before swapping state and rebasing the audio cursor. [`TitlePak`](pak.blood) verifies `.fpak` chunks/assets on demand (`read_asset`, `verify_all`, `check_content`, non-mutating `reload`); [`TitlePakLoader`](pak.blood) streams bounded-budget `hash_step` and `step` checks (`progress_bp` `0..10000`) and yields `TitlePak` from `finish` only after every digest passes.

## Cross-OS FPS controls

[`fps_host.blood`](fps_host.blood) models `FpsHost` / `FpsControls` across `Win32Dxgi`, `MacOsMetal` and `LinuxWaylandX11` (Steam Deck native):

| Default binding | Action |
| --- | --- |
| `W`/`A`/`S`/`D` or left stick | Unit-normalized planar movement |
| `Shift`/L3, `Ctrl`/`C`/B, `Q`/`X` or LB/RB | Sprint, crouch, peek left / right |
| `E`/A, `F`/Y, `Esc`/Start, `M`/Back | Interact, flashlight, pause (unlocks pointer), mic mute |
| `1..9`, Up/Down or D-Pad, Enter/A, Backspace/B | Story choice select, move highlight, confirm, cancel |
| Raw mouse lock or right stick | First-person look (`DesktopEvent.RawLook`) |

`fps_controls_step` ignores UI-only `DesktopEvent` variants (`MousePos`, `MouseWheel`, `MouseButton`, `TextChar`) cleanly while preserving FPS key and look handling.

## Verification

```sh
blood --frozen test pkg/host --engine native
```

Covers settings/rebind, audio ring, `.fpak` progressive verification, runtime/save/restore/telemetry, driver catch-up/slots, `HostWorldBridge`, `HudRenderPacket` and FPS controls on CPU.

## Unified gameplay loop coordinator

[`gameplay/coordinator.blood`](gameplay/coordinator.blood) provides `GameWorldCoordinator` and `GameFrameExtract`, orchestrating the cohesive `Input -> FixedUpdate@240Hz -> Extract -> RenderPacket` loop across `floki_game.FixedTimestepClock`, `floki_game.TransformHistory`, `floki_game.CameraRigController`, `floki_gpu.GpuVfxBatch`, `floki_gpu.Sprite2dBatch`, `floki_gpu.Tilemap2dBatch`, `floki_gpu.Light2dBatch`, `floki_gpu.PixelPerfectViewport`, `floki_audio.RealtimeAudioMixer`, and `floki_hud.StandardGameMenus`. Each extracted frame produces a deterministic BLAKE3-digested `GameFrameExtract` carrying a ready-to-present `floki_gpu.GpuWorldFrame` (with interpolated 3D draw transforms, `prev_transform` motion vectors, and lowered HUD vertices). Run `blood --frozen --read-only-store test pkg/host/gameplay --release --engine native` to verify the full end-to-end integration test ([`gameplay/coordinator_tests.blood`](gameplay/coordinator_tests.blood)).

## Debug gizmos, live inspector and asset hot-reload (`debug/`)

Internal debug tooling lives under `debug/` without altering `floki_host` capabilities (`[.Fs, .Stdio, .Env]`):

- [`debug/gizmos.blood`](debug/gizmos.blood): Immediate-mode zero-allocation `DebugGizmoBatch` emitting 24-byte GPU `DebugLineVertex` records (`draw_line`, `draw_aabb`, `draw_obb`, `draw_sphere`, `draw_capsule`, `draw_frustum`, `draw_skeleton_bones`, `draw_navmesh_poly`, `draw_vision_cone`, `draw_contact_normal`) split across `DepthTested` and always-on-top `Overlay` layers, packed into one contiguous draw-call buffer (`pack_draw_call`) with a deterministic BLAKE3 vertex digest (`vertex_digest`) and zero-cost `enabled: false` shipping gate.
- [`debug/inspector.blood`](debug/inspector.blood): Zero-allocation rolling `FrameProfiler` (frame time, 240 Hz sim tick time, GPU VisBuf/Resolve/PostFx/UI timestamps, min/median/p95/p99/max, average and 1% low FPS), detached noclip `FreeFlyCamera` (never mutates gameplay `SceneCamera`), and exact rational `DebugClockControl` (pause, `step_once`, and `0.25x`/`0.5x`/`1.0x`/`2.0x` deterministic 240 Hz fixed-tick stepping).
- [`debug/hot_reload.blood`](debug/hot_reload.blood): `AssetHotReloader` polling watched `.fmesh`, `.ktx2`, `.qoa`, `.ffont`, `.fanim`, and `.fpak` directories via `std.sys.Fs` (size, mtime, BLAKE3 manifest diffs), incrementally verifying updated `.fpak` archives through `TitlePakLoader` and computing `TitlePak.reload` diffs to emit typed `HotReloadEvent` (`AssetUpdated`, `AssetRemoved`, `CatalogUpsertRequired`, `ReloadFailed`).
- [`debug/benchmarks.blood`](debug/benchmarks.blood): Native `--release` benchmarks (`bench_debug_gizmos_10000_lines`, `bench_frame_profiler_summarize_240`).

## Physics acoustic occlusion and contact Foley routing (`audio_physics/`)

Zero-allocation physics-to-audio modules under `audio_physics/` couple world geometry, room reverb volumes, and fluid/surface contacts directly into `floki_audio.AudioCommandQueue` and `floki_audio.RealtimeAudioMixer`:

- [`audio_physics/barriers.blood`](audio_physics/barriers.blood): `AcousticMaterial` (`SteelBulkhead`, `ReinforcedGlass`, `ConcreteWall`, `WoodDoor`, `OpenPortal`), axis-aligned and oriented `AcousticBarrier` panels with continuous `open_fraction` and precomputed orthonormal axes/world AABBs, priority-ordered `AcousticRoomZone` mapping to `floki_audio.ReverbPreset` (`SmallHallway`, `WoodenRoom`, `Cavern`, `Outdoor`), and multi-ray direct plus doorway-diffraction occlusion solver (`solve_emitter_occlusion`).
- [`audio_physics/foley.blood`](audio_physics/foley.blood): `ContactSurfaceKind` (`DryMetal`, `WetFloor`, `BloodPool`, `WallSmear`, `Splash`), compact `ContactEvent`, deterministic anti-machine-gun `FoleyAssetBank` with impulse-to-gain, velocity-to-pitch, contact-area, and fluid-depth shaping, and fixed-capacity per-body `FoleyCooldownTable`.
- [`audio_physics/router.blood`](audio_physics/router.blood): Pre-allocated `AudioPhysicsRouter` whose zero-allocation `step_frame` updates listener room reverb presets, raycasts tracked emitters into canonical `floki_audio.AudioCommand.SetAcousticOcclusion` commands, and routes `ContactEvent` slices into spatial `PlayVoice` commands with immediate snapped occlusion for impacts behind closed bulkheads.

```sh
blood --frozen --read-only-store test pkg/host/audio_physics --release --engine native
```
