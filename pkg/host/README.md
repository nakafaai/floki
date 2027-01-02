# Generic title host and cross-OS FPS controls

`floki_host` is the Layer 5 host library for generic Floki game titles. It declares host capabilities `[.Fs, .Stdio, .Env]`, no FFI symbols of its own, and consumes `floki_title`, `floki_game`, `floki_narrative`, `floki_hud`, `floki_scripting`, `floki_cache`, `floki_audio`, and `floki_gpu` contracts. It opens no window and presents no GPU frame; rendering and presentation stay with the backend that consumes `DesktopFrame` / `DesktopScene`.

## Title runtime (`runtime.blood`)

`TitleRuntime.boot` validates a `floki_title.TitleSpec` and a `RuntimeLevel` adapter and builds a deterministic 240 Hz `floki_game.GameSession` with camera-relative controller input, interaction props, `Area3D` triggers, optional `StalkerAgent`, narrative lines/choices/subtitles, optional interpreted mod tick export, procedural 48 kHz audio, verified saves, and telemetry.

- `TitleRuntime.step` advances gameplay, narrative typewriter/choices, script `tick` export, subtitle timing, and the audio ring in fixed order using typed Pure Blood `RuntimeInput` and `RuntimeTick` records without JSON serialization. Unmeasured `Option<u64>` fields on `RuntimeProfile` default to `.None` and are never recorded as synthetic `0 ns` zone samples. `TitleRuntime.step_measured` brackets Simulation, Narrative, and Audio with `std.perf.now_ns()` whenever a zone is not explicitly supplied.
- `TitleRuntime.set_authored_audio` / `clear_authored_audio` (and `RuntimeBoot.authored_audio_pcm`) switch playback between the host procedural placeholder bed (`HostAudioSourceKind.ProceduralBed`) and validated 48 kHz stereo PCM clips (`HostAudioSourceKind.AuthoredClip`) streamed bit-for-bit at unit volume.
- `TitleRuntime.save()?` captures a typed [title save](save.blood). `TitleRuntime.restore` checks the title, plan, level, wall geometry, narrative source and mod identity before publishing the restored runtime. `state_digest()?` hashes the complete checkpoint, including the script VM, visible menu and subtitle clock.
- `TitleRuntime.attach_pak` checks every declared `ContentBinding` SHA-256 pin against a verified `TitlePak`.
- `TitleRuntime.telemetry_receipt` exports per-zone metrics and capture markers only when telemetry and log consent are both enabled.

## Host driver (`driver.blood`)

`TitleDesktopHost.open` combines `floki_gpu.PlatformHostState`, `MicCapture`, `FpsControls`, persistent settings, and `TitleRuntime`. `pump_frame` applies window events, maps keyboard/raw-mouse/gamepad/mic input, queues pending interact/flashlight/choice edges and accumulates mouse look deltas across sub-tick frames until consumed by a due 240 Hz tick (clearing pending edges on pause, unfocus, minimize, close, and `load_slot`), preserves excess simulation time in a bounded catch-up backlog (`HOST_MAX_ACCUMULATED_TICKS`, reporting remaining `backlog_ticks` and any overflow `dropped_elapsed_ns` on `DesktopFrame`), routes live story choice selection (`1..9`, Up/Down or D-Pad, Enter or Gamepad A confirm, Backspace or Gamepad B cancel), measures Simulation, Narrative, Audio, and Scene elapsed nanoseconds via `std.perf.now_ns()`, builds the scene/HUD packet, and returns a `DesktopFrame`. Save slots are written under the host root with `save_slot` / `load_slot`; settings and rebinding persist with `save_settings` / `rebind`.

### Binary settings and slots

The host atomically replaces `settings.bin` and `slot-N.save` under its configured root. Missing settings select defaults. An existing malformed file fails closed. The file reader checks the open file's size and bounds the read before decoding. A failed slot load leaves the current runtime intact.

| Record | Identifier | Maximum size | Payload |
| --- | --- | --- | --- |
| [Settings](settings.blood) | `FLKHCFG1` | 106 bytes | Volume, sensitivity, text scale, six flags and up to twelve key overrides in ascending action order |
| [Title save](save.blood) | `FLKHSAV1` | 40 MiB | Payload schema, title and level identity, plan digest, tick, seed, [game save](../game/save/record.blood) (`floki_game.GameSave` via `GameSession.save` and `GameSession.restore`), optional story, emitted events, subtitles and optional VM snapshot |

Both records start with their eight-byte identifier and a little-endian `u32` schema of 1. SHA-256 covers the entire record before the final 32 digest bytes. Lengths and counts are little-endian `u64`. Flags and enum tags are single bytes. UTF-8 fields are limited to 65,536 bytes and collections to 65,536 elements, with tighter limits of 1,024 visible subtitles and 17 MiB per VM snapshot. The host rejects invalid tags, unrecognized schemas, trailing bytes, malformed text, nonfinite floats and negative-zero encodings. It accepts only the binary format.

The [story checkpoint](checkpoint.blood) starts with `FLKSTOR1` and the narrative version. It retains sorted variables and visits, the instruction pointer, active line and typewriter timing, pending commands and the exact options presented to the player. Subtitle state carries remaining durations, direction, the next entry ID and the 240 Hz clock remainder. Restoring a choice does not advance the director or reissue a command. The audio ring starts empty with its synthesis cursor rebased to the saved tick.

## Scene and HUD (`scene.blood`)

`TitleRuntime.scene` builds `DesktopScene` with the camera rig, mesh instances, lights linked to `LightSwitch` props, flashlight cone, HUD command stream and BLAKE3 digest, live presented story choice labels (`runtime_choice_labels` reads active `.Choices` state directly without advancing past a `.Line`), and audio counters. `build_host_hud` renders real `floki_hud` subtitles, interaction prompt, and settings menu into a `HudDrawList`, applies accessibility filters, and returns the command stream and digest.

`build_hud_render_packet` converts the finalized command stream plus a viewport and `floki_hud.MsdfAtlas` descriptor into a renderer-neutral `HudRenderPacket`: GPU-ready `HudVertex` positions/UVs/colors/texture IDs/modes, 32-bit indices, clipped scissor rectangles, contiguous draw runs, an `HudAtlasUpload` descriptor (`msdf-rgba8`), culling counts, and a deterministic SHA-256 digest. `HudRenderPacket.validate` checks bounds, index ranges, scissor references, draw-run monotonicity, and digest integrity. GPU pass submission and atlas texture upload remain the renderer backend's responsibility; the CPU packet makes no GPU presentation claim.

`HostWorldBridge` ([world_bridge.blood](world_bridge.blood)) lowers `DesktopScene` (Reverse-Z camera, `SceneMeshInstance` with previous-frame transform tracking for motion vectors, enabled `SceneLight` records, and active player flashlights lowered to shadow-casting Spot lights) and optional `HudRenderPacket` into resident `HostWorldCatalogDelta` and `HostWorldFrame` records. Steady-state frames emit `.None` for the catalog delta (zero redundant static asset work), and `encode_host_catalog_delta` / `encode_host_world_frame` produce deterministic `S3DC`/`S3DF`-compatible binary packets with BLAKE3 digests.

## Audio (`audio.blood`)

`AudioRing48k` is a bounded stereo float ring sized for WASAPI queueing (19,200 frames), accepting 200 frames per 240 Hz tick and draining packets up to 4,800 frames with drop, underflow, and `HostAudioSourceKind` (`ProceduralBed` vs `AuthoredClip`) accounting. `AudioSynth` defaults to a deterministic non-silent placeholder bed (ambience, heartbeat tension, stride clicks) and switches explicitly to `AuthoredClip` when a validated 48 kHz interleaved stereo PCM clip is loaded via `set_authored_clip`. Device submission remains in the entry that owns `DesktopAudioCalls`.

## Pak loader (`pak.blood`)

`TitlePak.open` wraps a `.fpak` image through the verified `FpakIndex` container, table, and metadata checks, then verifies chunk payloads and full-asset BLAKE3 digests on demand during `read_asset` or `verify_all`. `check_content` checks per-asset SHA-256 pins, and `reload` reports added, changed, and removed paths without mutating the old archive on decode failure.

`TitlePakLoader.begin` copies the immutable image and validates the fixed superblock header in O(1). `hash_step(max_bytes)` streams the file BLAKE3 digest under an explicit byte budget, then verifies the metadata table digest and builds the index. Once the index is ready, each `step(max_chunks)` verifies at most `max_chunks` logical chunks and full-asset digests under the caller's budget, `progress_bp` reports 0 through 10000, and `finish` yields the verified `TitlePak` only after the file digest, table digest, every chunk, and every asset digest pass. A corrupt chunk, wrong chunk length, or digest mismatch fails closed immediately. The loader performs no file I/O, clock reads, GPU work, or host fallback.

## Settings and telemetry (`settings.blood`, `types.blood`)

`HostSettings` persists validated volume, sensitivity, subtitle/accessibility, video, and key overrides; `rebind` reports `Bound`, `Unchanged`, `Conflict`, or `Swapped` and applies atomic swap semantics. `HostMetrics` records per-zone timings and budget violations, capture markers, and opt-in present statistics; telemetry receipts require both `enabled` and `log_consent`.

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
| `1..9` | Direct story choice selection during `.Choices` |
| `Up` / `Down` or D-Pad Up / Down | Move highlighted story choice during `.Choices` |
| `Enter` or A | Confirm highlighted story choice during `.Choices` |
| `Backspace` or B | Cancel highlighted or pending story choice during `.Choices` |
| Raw mouse lock or right stick | First-person look (`DesktopEvent.RawLook`) |

Inside `pkg/host`, `fps_controls_rebind` overrides key bindings and `fps_host_pump_frame` steps window resize/DPI events, pointer lock safety, gamepad inputs, and offline or live microphone amplitude alerts together.

## Verification

```text
blood --frozen test pkg/host --engine native
```

The suite covers settings persistence and conflict swap, audio ring bounds and synthesis, `.fpak` loader readback/pins/reload, runtime gameplay/story/mod/save/restore/telemetry, driver input/pause/slots/capture, and cross-OS FPS controls. It opens no window and makes no GPU or device-proof claim.
