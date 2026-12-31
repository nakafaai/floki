# Generic title host and cross-OS FPS controls

`floki_host` is the Layer 5 host library for generic Floki game titles. It declares host capabilities `[.Fs, .Stdio, .Env]`, no FFI symbols of its own, and consumes `floki_title`, `floki_game`, `floki_narrative`, `floki_hud`, `floki_scripting`, `floki_cache`, `floki_audio`, and `floki_gpu` contracts. It opens no window and presents no GPU frame; rendering and presentation stay with the backend that consumes `DesktopFrame` / `DesktopScene`.

## Title runtime (`runtime.blood`)

`TitleRuntime.boot` validates a `floki_title.TitleSpec` and a `RuntimeLevel` adapter and builds a deterministic 240 Hz `floki_game.GameSession` with camera-relative controller input, interaction props, `Area3D` triggers, optional `StalkerAgent`, narrative lines/choices/subtitles, optional interpreted mod tick export, procedural 48 kHz audio, verified saves, and telemetry.

- `TitleRuntime.step` advances gameplay, narrative typewriter/choices, script `tick` export, subtitle timing, and the audio ring in fixed order.
- `TitleRuntime.save` emits a SHA-256-sealed `TitleSave` carrying `GameSaveV1`, story save JSON, subtitle queue state, and script VM snapshot. `TitleRuntime.restore` verifies identity, game geometry, story source, and mod digest before restoring. Saves, settings, and every other host contract accept only the explicit current schema; there is no legacy reader or automatic migration.
- `TitleRuntime.attach_pak` checks every declared `ContentBinding` SHA-256 pin against a verified `TitlePak`.
- `TitleRuntime.telemetry_receipt` exports per-zone metrics and capture markers only when telemetry and log consent are both enabled.

## Host driver (`driver.blood`)

`TitleDesktopHost.open` combines `floki_gpu.PlatformHostState`, `MicCapture`, `FpsControls`, persistent settings, and `TitleRuntime`. `pump_frame` applies window events, maps keyboard/raw-mouse/gamepad/mic input, advances a fixed 240 Hz accumulator, pauses with a settings menu, builds the scene/HUD packet, and returns a `DesktopFrame`. Save slots are written under the host root with `save_slot` / `load_slot`; settings and rebinding persist with `save_settings` / `rebind`.

## Scene and HUD (`scene.blood`)

`TitleRuntime.scene` builds `DesktopScene` with the camera rig, mesh instances, lights linked to `LightSwitch` props, flashlight cone, HUD command stream and BLAKE3 digest, story choice labels, and audio counters. `build_host_hud` renders real `floki_hud` subtitles, interaction prompt, and settings menu into a `HudDrawList`, applies accessibility filters, and returns the command stream and digest.

`build_hud_render_packet` converts the finalized command stream plus a viewport and `floki_hud.MsdfAtlas` descriptor into a renderer-neutral `HudRenderPacket`: GPU-ready `HudVertex` positions/UVs/colors/texture IDs/modes, 32-bit indices, clipped scissor rectangles, contiguous draw runs, an `HudAtlasUpload` descriptor (`msdf-rgba8`), culling counts, and a deterministic SHA-256 digest. `HudRenderPacket.validate` checks bounds, index ranges, scissor references, draw-run monotonicity, and digest integrity. GPU pass submission and atlas texture upload remain the renderer backend's responsibility; the CPU packet makes no GPU presentation claim.

## Audio (`audio.blood`)

`AudioRing48k` is a bounded stereo float ring sized for WASAPI queueing (19,200 frames), accepting 200 frames per 240 Hz tick and draining packets up to 4,800 frames with drop and underflow accounting. `AudioSynth` produces deterministic non-silent ambience, heartbeat tension, and stride clicks; it is a host-owned placeholder bed, not recorded soundtrack content. Device submission remains in the entry that owns `DesktopAudioCalls`.

## Pak loader (`pak.blood`)

`TitlePak.open` wraps a `.fpak` image through the verified `FpakIndex` container, table, and metadata checks, then verifies chunk payloads and full-asset BLAKE3 digests on demand during `read_asset` or `verify_all`. `check_content` checks per-asset SHA-256 pins, and `reload` reports added, changed, and removed paths without mutating the old archive on decode failure.

`TitlePakLoader.begin` copies the immutable image and validates the fixed superblock header in O(1). `hash_step(max_bytes)` streams the file BLAKE3 digest under an explicit byte budget, then verifies the metadata table digest and builds the index. Once the index is ready, each `step(max_chunks)` verifies at most `max_chunks` logical chunks and full-asset digests under the caller's budget, `progress_bp` reports 0 through 10000, and `finish` yields the verified `TitlePak` only after the file digest, table digest, every chunk, and every asset digest pass. A corrupt chunk, wrong chunk length, or digest mismatch fails closed immediately. The loader performs no file I/O, clock reads, GPU work, or host fallback.

## Settings and telemetry (`settings.blood`, `types.blood`)

`HostSettings` persists validated volume, sensitivity, subtitle/accessibility, video, and key overrides; `rebind` reports `Bound`, `Unchanged`, `Conflict`, or `Swapped` and applies atomic swap semantics. `HostMetrics` records per-zone timings and budget violations, capture markers, and opt-in present statistics; telemetry receipts require both `enabled` and `log_consent`. Settings files without an explicit current `schema` field are rejected, and `TitleSave` rejects missing, older, or newer outer and payload schemas.

## Cross-OS FPS host and stealth controls

`fps_host.blood` holds a package-internal `FpsHost` and `FpsControls` model over `floki_gpu.PlatformHostState` and `floki_gpu.MicCapture` covering `Win32Dxgi`, `MacOsMetal`, and `LinuxWaylandX11` (Steam Deck native) hosts. Its operations are package-private helpers for `pkg/host` tests and the desktop host driver.

| Default binding | Action |
| --- | --- |
| `W`, `A`, `S`, `D` or left stick | Unit-normalized planar movement |
| `Shift` or L3 | Sprint |
| `Ctrl`, `C` or B | Crouch |
| `Q` / `X` or LB / RB | Peek left / peek right |
| `E` or A | Interact |
| `F` or Y | Toggle flashlight |
| `Esc` or Start | Pause and release FPS pointer lock |
| `M` or Back | Toggle microphone stealth mute |
| Raw mouse lock or right stick | First-person look (`DesktopEvent.RawLook`) |

Inside `pkg/host`, `fps_controls_rebind` overrides key bindings and `fps_host_pump_frame` steps window resize/DPI events, pointer lock safety, gamepad inputs, and offline or live microphone amplitude alerts together.

## Verification

```text
blood --frozen test pkg/host --engine native
```

The suite covers settings persistence and conflict swap, audio ring bounds and synthesis, `.fpak` loader readback/pins/reload, runtime gameplay/story/mod/save/restore/telemetry, driver input/pause/slots/capture, and cross-OS FPS controls. It opens no window and makes no GPU or device-proof claim.
