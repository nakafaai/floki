# Floki player

`floki_player` runs a title's [`Rules`](rules.blood) from terminal input, line-oriented agent streams, `FLKW` binary stdio, scripted actions, binary recordings, or the 6-export native C-ABI. Every mode shares one deterministic 240 Hz [session loop](session.blood) (200 stereo frames/tick at 48 kHz) and opens no display or audio device.

- **Capabilities ([`package.blood`](package.blood)):** `caps: [.Fs, .Stdio, .Env]`; zero `std.Unsafe`, zero FFI, zero JSON.
- **Dependencies:** `floki_core`, `floki_title`.
- **CLI workflows:** See [game CLI commands](../cli/README.md#plan-run-replay-and-package-a-game-scaffold) for scaffolding, building, inspecting, recording and packaging.

## Module map

| Area | Modules | Purpose |
| --- | --- | --- |
| Rules and sessions | [`rules.blood`](rules.blood), [`session.blood`](session.blood), [`playback.blood`](playback.blood), [`presentation.blood`](presentation.blood) | `Rules`, `play`, `start`, `Playback`, `FrameSpan`, `Frame`, `Rect`, `NativeSession` |
| Resident 3D and wire | [`scene3d/contract.blood`](scene3d/contract.blood), [`scene3d/codec.blood`](scene3d/codec.blood), [`scene3d/wire.blood`](scene3d/wire.blood), [`scene3d/world_builder.blood`](scene3d/world_builder.blood) | `WorldCatalogDelta` (`S3DC`), `SceneFrame` (`S3DF`), `FLKW` CRC32C wire, builders |
| Agent and decoding | [`agent.blood`](agent.blood), [`agent_frame.blood`](agent_frame.blood), [`observation.blood`](observation.blood), [`terminal.blood`](terminal.blood), [`arguments.blood`](arguments.blood) | Line agent loop, `serve` (`FLKW` stdio), `decode_frame`, `decode_wire_observation` |
| Controls and assets | [`input_map.blood`](input_map.blood), [`bindings.blood`](bindings.blood), [`desktop_assets.blood`](desktop_assets.blood) | `InputSource`/`InputMap` (tags `1..9`), 14-byte LE bindings, verified desktop loader |

## Connect a title

Implement `floki_player.Rules` for a `std.Storable` state built by `(u64, u64, [floki_title.Resource]) -> S` (level index, effective `u64` seed, verified [resources](../title/README.md#supply-resources-before-play)):

```blood
pub fn main() -> u8 needs { std.sys.Fs, std.sys.Stdio, std.sys.Env } {
    floki_player.play(rules.title(), rules.resources(), create)
}
```

- `bindings`: up to 64 [`InputBinding`](input_map.blood) entries (empty for logical-action-only titles).
- `step(mut state, tick, actions)`: runs once per tick (including idle ticks) with borrowed events in ascending ID order.
- `digest`: stable 32-byte BLAKE3 of all gameplay state (mix in `SceneFrame.digest()` to pin visuals, as in [`room_tests.blood`](../cli/game/presentation/room_tests.blood)).
- `catalog_delta(state, since_rev)`: optional resident 3D asset delta on load/revision bump (defaults to `.None` for 2D or steady-state frames).
- `present(state, span)`: read-only [`Frame`](presentation.blood) with clear color, <= 4,096 normalized rects, <= 4,096 B UTF-8 HUD, optional `SceneFrame`, and stereo `PCM16` for `span.samples()` (empty = silence).
- `describe`: UTF-8 text (<= 4,096 B) for live output and agent `observe`.

**Zero-JSON desktop assets ([`desktop_assets.blood`](desktop_assets.blood)):** Place desktop file bindings under `assets/` beside the executable (launch via an explicit path like `./game`), pin SHA-256 digests, and check via `load_desktop_resources(spec, rules.resources(), "out")` before emitting `game.plan`. Links, traversal, JSON/glTF path segments, disguised JSON/XML/GLB/ZIP/executable bytes, and malformed typed files fail closed via [`../title/documents.blood`](../title/documents.blood) (limits: 16 MiB world, 64 MiB/file, 256 MiB total). WASI and mobile require embedded resources.

## Resident 3D worlds and FLKW binary framing

Set `Frame.scene` to `.Some(scene)` in `Rules.present` and emit resident assets only when `since_rev` lags in `Rules.catalog_delta`.

- [`scene3d/contract.blood`](scene3d/contract.blood): nonzero resident handles (`MeshHandle`, `TextureHandle`, `MaterialHandle`, `AudioHandle`), 60 B `Vertex3d` (position, normal, MikkTSpace tangent + handedness, UV0, 4-bone `u8` skinning), OpenPBR `Material3d` with 5 `LookBin`s (`OpenPbr`, `RetroVhs`, `SootCel`, `Hair`, `Water`), `Environment`, 60 B `PostFxProfile`, `WorldCatalogDelta`, and `SceneFrame` (Reverse-Z camera, <= 64 lights / <= 8 shadow casters across Directional/Spot/Point, previous-frame transforms for motion vectors).
- [`scene3d/codec.blood`](scene3d/codec.blood) & [`world_builder.blood`](scene3d/world_builder.blood): deterministic little-endian `S3DC` (`0x43443353`) and `S3DF` (`0x46443353`) codecs with BLAKE3 digests and preset builders.
- [`scene3d/wire.blood`](scene3d/wire.blood): 16-byte `FLKW` (`0x574B4C46`) CRC32C-checked binary envelopes (`CMD_CATALOG_SYNC`, `CMD_STEP_AND_PRESENT`, `CMD_PRESENT`, `CMD_QUIT`, `MSG_READY`, `MSG_CATALOG_DELTA`, `MSG_FRAME`, `MSG_DONE`, `MSG_ERROR`) carrying raw `S3DC`/`S3DF`, 20 B rects, UTF-8 HUD, and `PCM16LE` with zero hex encoding.

## Map physical controls

[`InputMap.new`](input_map.blood) accepts <= 64 sources across <= 16 nonzero `u32` action IDs (shared actions require matching `.Press`/`.Held` modes). [`bindings.blood`](bindings.blood) packs each binding in 14 little-endian bytes: `u8` source tag (`1` `.Key`, `2` `.Button`, `3` `.StickLeft`, `4` `.StickRight`, `5` `.MouseLook`, `6` `.StickLeft2D`, `7` `.StickRight2D`, `8` `.TriggerLeft`, `9` `.TriggerRight`), `u8` mode (`1` press, `2` held), `u32` code/mask (`0` for stick/analog), `u32` action ID, `i32` value.

Push events with `windows_key` (VK `1..254`, excluding Esc `0x1b`), `windows_pad` (stick engages at 16,384, releases at 8,192), `windows_pad_axes`, and `add_mouse_look`. Drain once per tick with `take_input()` and `take_mouse_look()`: identical values coalesce, opposing values cancel, `.Press` latches taps, `.Held` emits one `0` on release. Call `disconnect_pad()` on pad loss and `reset()` on focus loss. Feed logical pairs to `NativeSession.step` or convert to `ActionEvent` for `Playback.advance`.

## Drive a host

Call `floki_player.start(spec, resources, level, seed, create)?` to create a [`Playback`](playback.blood) session after verifying plan and resources. Call `session.frame()?` for tick 0 (no audio), then `session.advance(ticks, actions)?` (ascending absolute ticks and IDs within `session.remaining()`) and `session.frame()?` per display step (e.g. 4 ticks = 800 stereo frames at 60 Hz). Submit `span.samples()` once per span regardless of repaints. Export binary `FACT`/`FTRC` bytes via `session.recording()` and `session.trace_bytes()`.

## Play and record

Invoke the desktop executable directly for live terminal play (`ID VALUE`, empty line for idle tick, `quit`/EOF), scripted runs (`--ticks N --trace FILE`, `--input FILE` or `--action TICK ID VALUE`, optional `--record FILE`), or line-oriented `--agent` mode:

- Unversioned ready line: `ready level_index=I seed=S tick_limit=T plan_sha256=HASH bindings_hex=HEX`.
- Commands: `observe`, `frame`, `step [ID VALUE ...]`, `step_frame [ID VALUE ...]`, `list [OFFSET]`, `find ID`, `find_hex HEX`, `quit`, `cancel`.
- Frame reply ([`agent_frame.blood`](agent_frame.blood), decoded via [`decode_frame`](observation.blood)): `frame tick=N state_blake3=HASH first_sample=S samples=C clear=U32 [scene3d_blake3=HASH scene3d_le_hex=HEX] rects_le_hex=HEX hud_hex=HEX pcm16le_hex=HEX`.

Exit codes: `0` ok, `2` bad args/commands, `1` title/recording/I/O error. See [record and replay](../cli/README.md#record-and-replay-actions).

## Run a portable agent

`portable.main` calls [`floki_player.serve`](agent.blood) using `std.sys.Stdio` only (level 0 with declared seed; zero directory grants on WASI Preview 1). `serve` speaks canonical `FLKW` binary framing: emits `MSG_READY`, handles `CMD_CATALOG_SYNC`, `CMD_PRESENT`, `CMD_STEP_AND_PRESENT` (`1..=16` ticks per `MSG_FRAME`), and `CMD_QUIT` (`MSG_DONE`). Repeated `CMD_PRESENT` calls reuse the last `PCM16LE` span; queue audio once.

## Embed a native session

Wrap a `Playback` in `floki_player.NativeSession.new(move playback)?`, or call the **6-export C-ABI** in [`bridge.blood`](../cli/game/native/bridge.blood) on the creating thread with caller-owned buffers:

1. `floki_game_open(level, seed)` -> nonzero thread-local handle after validating controls and initial `FLKW` frame.
2. `floki_game_bindings(token, out)` (`copy_bindings`) -> raw 14-byte LE bindings (`0` if empty); optional.
3. `floki_game_catalog(token, since_rev, out)` (`copy_catalog`) -> `FLKW` `MSG_CATALOG_DELTA` (`S3DC`) if changed since `since_rev`; `0` untouched on steady state.
4. `floki_game_frame(token, out)` (`copy_frame`) -> zero-alloc `FLKW` `MSG_FRAME`; short buffers return required bytes untouched. Complete copy unlocks stepping.
5. `floki_game_step(token, ticks, actions, look_dx, look_dy)` (`step`) -> batches `1..=16` ticks (<= 16 ascending ID/value `i64` pairs + mouse look) with ONE `present` call over `ticks * 200` stereo frames. When the title binds `.MouseLook`, nonzero `(look_dx, look_dy)` routes through `InputMap` into one deterministic `ActionEvent` on tick 0 (`pack_look_delta` / `unpack_look_delta`, mirrored identically by `serve`); `(0, 0)` emits no look event. Returns `1` on commit; if frame delivery then returns `0`, close without retrying.
6. `floki_game_close(token)` -> releases handle (`1` once; `0` if busy/closed).

Decode frames with [`decode_wire_observation`](observation.blood).

## Verification

```sh
blood --frozen test pkg/player --engine native
```
