# Floki player

`floki_player` runs a title's [Rules](rules.blood) from terminal input,
[agent commands](#control-a-running-game), scripted actions or a binary
recording. Every mode uses the [same loop](session.blood).
One step advances the simulation by 1/240 second and covers 200 logical sample
frames at 48 kHz. The loop waits for input in live mode and runs without pacing
in scripted mode. It opens no display or audio device.

## Connect a title

Implement `floki_player.Rules` for the title's owned state. Blood 0.0.30
requires `std.Storable` on the state so the player can mutate the factory result.
The factory receives a zero-based level index, the effective `u64` seed and
the verified slice of [resources](../title/README.md#supply-resources-before-play).
Its signature is `(u64, u64, [floki_title.Resource]) -> S`. The player checks
every declared resource before constructing the state. The same slice is
available to the factory without a second file read. For a procedural title
with no external resources, return an empty list from `rules.resources()`.

A desktop [file binding](desktop_assets.blood) uses a key such as
`assets/ui/palette.r8` with the exact SHA-256 of the file. Put it beside
the executable under that path. The desktop player reads it before calling
the factory. Supply only embedded resources in `rules.resources()`.
For plan emission, call `floki_player.load_desktop_resources(spec, rules.resources(), "out")`
and check the result before writing the plan. Use an explicit executable
path such as `./game` when launching from a shell. A bare program name
cannot identify the asset directory.

Use portable relative names under the lowercase `assets/` directory.
Aliases, links, traversal and JSON or glTF path segments are rejected.
Opaque desktop files are also checked against [content signatures and format invariants](../title/documents.blood)
before verification so disguised JSON, XML/HTML, GLB, ZIP, native executable
headers and malformed typed containers fail closed even with a matching digest.
World documents have a 16 MiB limit, other files 64 MiB each and all
resources together 256 MiB. The loader reads these files in full.
WASI and mobile library targets require embedded resources. `floki_player`
declares only `[.Fs, .Stdio, .Env]` with zero `std.Unsafe` or JSON usage.

When a resource changes, update its content binding and rebuild the plan.
The [player](session.blood) rejects changed bytes under an old binding before
the first turn. Even a same-size edit changes the simulation identity once
the binding is updated. Record new actions for the rebuilt plan.

```blood
pub fn main() -> u8 needs { std.sys.Fs, std.sys.Stdio, std.sys.Env } {
    floki_player.play(rules.title(), rules.resources(), create)
}
```

- `bindings` returns the session's [physical controls](#map-physical-controls)
  as a `Vec<floki_player.InputBinding>`. Return `[]` for a title controlled
  entirely through logical actions.
- `step` receives the zero-based tick and its borrowed actions in ascending ID
  order. It runs once even on ticks with no actions.
- `digest` returns the 32-byte BLAKE3 of all gameplay-relevant state in a stable
  encoding. The player records one digest immediately after each step.
- `catalog_delta` returns optional resident 3D asset updates since `since_rev`,
  defaulting to `.None` for 2D titles or steady-state frames with unchanged
  resident assets.
- `present` receives the current state and a read-only [frame interval](playback.blood).
  Return a [Frame](presentation.blood) with the picture and just that interval's audio.
- `describe` returns the text to show initially and after each live step.
  Agent observations encode the same UTF-8 bytes as lowercase hex.

The [tests](session_tests.blood) exercise two different state types. The
[title package](../title/README.md) owns the plan, action and trace formats.

The [starter](../cli/game/scaffold.blood) uses one grid cell each for the
player and wall. In `rules/src/level.blood`, change the wall in `LOBBY`
from cell 11 to cell 4 and rebuild. With seed 0, three right steps now put
the player flush against the wall. A fourth leaves the player at cell 3.
The same wall sets the collision boundary, screen position and level identity.
Run `blood --frozen test rules playable bridge` in the generated workspace
to check movement, frame commands, replay and native frame delivery.

## Resident 3D worlds and FLKW binary framing

Set `Frame.scene` to `.Some(scene)` in `Rules.present` and emit resident
meshes, textures, materials, environment, and post-FX profiles only on load or
revision bump through `Rules.catalog_delta(state, since_rev)`. Leaving
`Frame.scene` as `.None` preserves compact 2D overlay frames.

- [contract.blood](scene3d/contract.blood) defines nonzero resident handles
  (`MeshHandle`, `TextureHandle`, `MaterialHandle`, `AudioHandle`), 60-byte `Vertex3d`
  (position, normal, MikkTSpace tangent + handedness, UV0, 4-bone normalized `u8` skinning),
  OpenPBR `Material3d` with `LookBin` routing (`OpenPbr`, `RetroVhs`, `SootCel`, `Hair`,
  `Water`), `Environment`, `PostFxProfile` (60 B `@derive(Copy)`), `WorldCatalogDelta`,
  and `SceneFrame` (Reverse-Z camera, up to 64 lights with up to 8 simultaneous shadow
  casters across Directional, Spot, and Point lights, and previous-frame transforms for
  motion vectors).
- [codec.blood](scene3d/codec.blood) provides deterministic little-endian
  `S3DC` (`0x43443353`) catalog delta and `S3DF` (`0x46443353`) per-frame scene delta
  codecs with BLAKE3 digests, and [world_builder.blood](scene3d/world_builder.blood)
  supplies ergonomic catalog, frame, flashlight, and post-FX preset builders.
- [wire.blood](scene3d/wire.blood) defines `FLKW` (`0x574B4C46`) 16-byte
  CRC32C-checked binary envelopes (`CMD_CATALOG_SYNC`, `CMD_STEP_AND_PRESENT`,
  `CMD_PRESENT`, `CMD_QUIT`, `MSG_READY`, `MSG_CATALOG_DELTA`, `MSG_FRAME`,
  `MSG_DONE`, `MSG_ERROR`) carrying raw `S3DC`/`S3DF` payloads, 20-byte overlay rects,
  UTF-8 HUD, and raw interleaved `PCM16LE` stereo audio with zero hex encoding.
- [playback.blood](playback.blood) provides `NativeSession` backing the single
  canonical 6-export binary C-ABI (`copy_bindings`, `copy_catalog`, batched `step` for
  `1..=16` ticks with ONE `present` call and full `ticks * 200` stereo PCM, and
  zero-allocation `copy_frame`), while [agent.blood](agent.blood) exposes `serve` for
  the `FLKW` binary stdio loop.
- [input_map.blood](input_map.blood) and [bindings.blood](bindings.blood) support
  `InputSource` variants `.Key`, `.Button`, `.StickLeft`, `.StickRight`, `.MouseLook`,
  `.StickLeft2D`, `.StickRight2D`, `.TriggerLeft`, and `.TriggerRight` (wire tags `1..9`,
  with zero source code for stick/analog sources) plus `add_mouse_look`, `take_mouse_look`,
  and `windows_pad_axes`.

Call `Frame.check` before delivery. To bind a simulation trace to the
picture, include the validated `SceneFrame.digest()` bytes alongside gameplay
state in `Rules.digest`. The [room title](../cli/game/presentation/room_tests.blood)
does this and compares both the replayed frames and the trace.

## Map physical controls

Declare each source once in `Rules.bindings`. The starter maps the left and
right arrows, A and D, mouse buttons, D-pad and left stick to action 1.
To move continuously while a key is down, use `.Held` for every source
of that action. For example, remove the starter's `press` helper and replace
its `bindings` method with the following two-key layout.

```blood
fn bindings(_session: Session) -> Vec<floki_player.InputBinding> {
    [
        floki_player.InputBinding { source: .Key(0x41), action: 1, value: -1, mode: .Held },
        floki_player.InputBinding { source: .Key(0x44), action: 1, value: 1, mode: .Held },
    ]
}
```

For a nonempty declaration, create one [InputMap](input_map.blood) per
session with `floki_player.InputMap.new(bindings.view_of())?`. A map accepts
up to 64 distinct physical sources and 16 distinct nonzero `u32` action IDs.
Multiple sources can drive the same action if their modes agree.

| Source | Host input |
| --- | --- |
| `.Key(code)` | Pass Win32 virtual key transitions, including mouse buttons, to `windows_key(code, down)`. Use codes 1 through 254 except Escape (`0x1b`), which exits the viewer. |
| `.Button(mask)` | Pass the XInput button word and signed left stick X to `windows_pad(buttons, x)`. Each binding selects one bit. Bits in `0x0c00` are reserved. |
| `.StickLeft` or `.StickRight` | Use the same `windows_pad` call. A direction engages at a magnitude of 16,384 and releases at 8,192. A reversal can engage the other direction immediately. |

Call `take_input()` once per simulation tick. It returns alternating `i64`
ID and value words in ascending ID order. Pass the slice to
`playback.input(pairs.view_of())?` to advance one tick. Identical values
for one action coalesce. Conflicting values neutralize that action.

- `.Press` delivers one event on a down transition, even if the user
  releases the control before the tick. Repeated key-down messages have no effect.
- `.Held` sends the declared nonzero `i32` value every active tick. When a
  previously active action becomes neutral, the map sends zero once.

Call `disconnect_pad()` on pad loss and `reset()` on focus loss. The first
pad sample after either call suppresses controls already down until released.
Keyboard state survives a pad disconnect. A previously active held action
still receives its release when it becomes neutral.

Use the [CLI viewer](../cli/README.md#inspect-or-display-a-verified-player)
to exercise the title's bindings. The interactive window needs a nonempty
map. Terminal commands, agent steps and recordings carry logical actions
directly, so replay needs no physical device.

## Drive a host

Call `floki_player.start(spec, resources, level, seed, create)?` with the same
factory as `play`. The player validates the plan and resource bindings before
constructing the state. Call `session.frame()?` for the initial picture, then
`session.advance(4, actions)?` and `session.frame()?` for each 60 Hz update.
A host with a different cadence supplies the number of whole ticks due.
Use absolute tick numbers in ascending order, with strictly increasing
action IDs within each tick. The entire batch must fit in the requested
interval and the level budget. Read `session.remaining()` before advancing.

The [span](playback.blood) covers ticks from `first_tick()` up to but excluding
`end_tick()`. Queue `samples()` stereo frames starting at `first_sample()` once,
even if the view repaints several times. Four ticks span 800 sample frames.
An empty PCM buffer means silence. Otherwise supply exactly two signed 16-bit
values per sample frame, left then right. The initial picture has no audio.

Paint the clear color, then up to 4,096 rectangles in order, then up to 4,096
bytes of UTF-8 HUD text. Coordinates are normalized from the top left. Clip
geometry before submitting it. The player rejects nonfinite coordinates,
nonpositive extents, bounds outside the viewport and invalid audio lengths.
A failed presentation leaves the simulation at the same tick.

Use `session.recording()` and `session.trace_bytes()` to retrieve the
same binary formats as `--record` and `--trace`. The [host tests](playback_tests.blood)
compare every replayed tick with the original session.

## Play and record

Launch the title executable with no arguments. Type an action ID and value
such as `1 -1` or `1 1` to take one turn. The title decides what each action
means. An empty line advances one tick without an action. Type `quit` or close
stdin to finish. A final unterminated command is accepted at EOF. Each line
may contain up to 384 bytes before LF, including any CR.

Pass `--record live.actions` to save a live session. Add `--trace live.trace`
to save the post-tick digests. The last displayed turn number is the tick count
to use for replay, including any trailing turns without input.

## Control a running game

Start the game executable directly with `--agent`. To save this example,
add `--record session.actions --trace session.trace`. Select a level and seed
with `--level ID` and `--seed N` at launch. The [protocol](agent.blood) uses
stdin and stdout. It accepts no file paths or code. Scripted options
(`--ticks`, `--action`, `--input`) are incompatible with `--agent`.

Wait for the complete ready line. The player validates the selected session's
control declarations before writing it.

```text
ready level_index=I seed=S tick_limit=T plan_sha256=HASH bindings_hex=HEX
```

Pass the value after `bindings_hex=` without the final LF to
[`floki_player.decode_bindings`](bindings.blood). An empty value means
the title declares no physical controls. Otherwise the field contains
up to 1,792 lowercase hex digits. Each 14-byte record uses 28 digits
and preserves declaration order. Multibyte fields are little-endian.

| Byte offset | Type | Field |
| --- | --- | --- |
| 0 | `u8` | Source tag: 1 key, 2 button, 3 stick left, 4 stick right, 5 mouse look, 6 stick left 2D, 7 stick right 2D, 8 trigger left, 9 trigger right |
| 1 | `u8` | Mode, 1 for press or 2 for held |
| 2 | `u32` | Key code, zero-extended button mask, or zero for stick and analog sources |
| 6 | `u32` | Action ID |
| 10 | `i32` | Action value |

For example, `01014100000001000000ffffffff` maps an A key press to
action 1 with value -1. The [codec tests](bindings_tests.blood) cover
signed limits, malformed records and conflicting controls.

Send one command per line. This session takes two steps, the second with no
actions. The queries leave the simulation unchanged.

```text
list
observe
step 1 -1 2 3
observe
step
quit
```

| Command | Response |
| --- | --- |
| `observe` | `state tick=N state_blake3=HASH description_hex=HEX` for the current state, including tick zero. |
| `frame` | Returns the current picture and the most recent tick's audio without consuming input or time. |
| `step_frame` or `step_frame ID VALUE ...` | Uses the same input rules as `step` and returns a frame, including on the last tick. |
| `step` or `step ID VALUE ...` | Advances one tick and returns the same state fields. Supply at most 16 pairs in strictly increasing ID order. |
| `list` or `list OFFSET` | `levels offset=I total=N ids_hex=HEX,...` with up to 16 declared level IDs in order, starting at zero by default. |
| `find ID` or `find_hex HEX` | `level index=I id_hex=HEX seed=S ticks=T world_key_hex=HEX world_sha256=HASH` for an exact match. These are the level defaults. Use lowercase UTF-8 hex from `list` for any ID. |
| `quit` | Saves requested files and replies `done ticks=N actions=A`. EOF has the same effect, including after a complete final command without LF. |
| `cancel` | Replies `cancelled ticks=N` and exits without writing either file, even after steps. |

Tick numbers count completed steps. Only post-step digests enter the trace.
At the tick limit the last `state` or `frame` is followed immediately by `done` and the
game exits without reading another command. To replay the example, use the
same level and seed with `--ticks 2 --input session.actions --trace replay.trace`.

Use printable ASCII with single spaces between fields and LF or CRLF endings.
Each command can use 384 bytes before LF, including any CR. This fits 16
full-width `u32` and `i32` pairs in a single `step_frame`. A session allows 4,096
queries across all ticks and 1,048,576 action events. Agent mode accepts up to
4,096 levels, 187 bytes per ID, 1,024 bytes per world key and 4,096 bytes per
description before hex encoding. Unknown commands, unknown level IDs,
invalid arguments and over-limit requests abort the session without saving.
The title defines the meaning of each action ID.

The [frame reply](agent_frame.blood) is one line, in this order.

```text
frame tick=N state_blake3=HASH first_sample=S samples=C clear=U32 rects_le_hex=HEX hud_hex=HEX pcm16le_hex=HEX
```

For 3D only, insert `scene3d_blake3=HASH scene3d_le_hex=HEX` between
`clear` and `rects_le_hex`. Both fields are required together.
The hash covers the decoded `S3DF` scene frame bytes (`0x46443353` magic,
catalog revision, frame index, camera, lights, instances, skin palette, and
optional overrides). Scalars are little-endian u32 or binary32.
The [decoder](observation.blood) checks the hash, sizes, tags, references
and geometry before handing the frame to the host. A separate state
digest still identifies the simulation.

Canvas colors are packed as 0xRRGGBBAA. The clear value uses unsigned decimal.
Each rectangle occupies 20 bytes in little-endian order, with four binary32
values for x, y, width and height followed by one packed u32. Decode the HUD
as UTF-8 and audio as interleaved little-endian signed PCM16. Empty fields
end at the equals sign. These commands return draw instructions and sample
data. They do not open a window or an audio device.

## Run a portable agent

The starter's `portable.main` calls [floki_player.serve](agent.blood) with
the same title, resources and state factory as the desktop entry. It starts
at level zero with that level's seed. The entry requires only standard
streams. A WASI Preview 1 host can run the command with no directory grants.
`serve` speaks canonical `FLKW` binary framing ([wire.blood](scene3d/wire.blood)):
it emits `MSG_READY`, then handles `CMD_CATALOG_SYNC`, `CMD_PRESENT`,
`CMD_STEP_AND_PRESENT` (batching `1..=16` simulation ticks into one `MSG_FRAME`),
and `CMD_QUIT` (replying `MSG_DONE`). Launch arguments, file recording and
native devices belong to other hosts.

Queue each audio interval once. A `CMD_PRESENT` query after
`CMD_STEP_AND_PRESENT` returns the same raw `PCM16LE` bytes until the next step.
At 48 kHz, each completed tick covers 200 stereo pairs (four ticks span 800
stereo pairs). An empty payload means silence for that interval. The
[agent tests](agent_tests.blood) verify signed samples across desktop and
binary wire entry points and check that an unpaired channel stops the session
before the invalid frame reaches stdout.

## Embed a native session

In Blood, pass a fresh [Playback](playback.blood) to
`floki_player.NativeSession.new(move playback)?`. Construction validates the
physical bindings and stores them alongside the checked initial `FLKW` frame.
Call `session.copy_frame(mut output)` to copy it. Only a complete copy permits
`session.step(ticks, actions, look_dx, look_dy)` to commit a batch of `1..=16`
ticks with ONE `present` call. Repeat `copy_frame` after every successful step,
including the last tick.

The [starter bridge](../cli/game/native/bridge.blood) exposes the same
sequence through six functions. Follow the generated header's thread and
trap rules. Keep the token on the creating thread and supply your own buffers.

1. Call `floki_game_open(level, seed)`. A nonzero token identifies the
   session. Invalid levels, controls or initial frames fail before delivery.
2. Optionally call `floki_game_bindings(token, out_ptr, out_len)` to copy
   validated raw 14-byte little-endian binary binding records (`0` when empty).
   Size queries and short copies leave the buffer untouched and never gate stepping.
   In Blood use `session.copy_bindings(mut output)`.
3. Call `floki_game_catalog(token, since_rev, out_ptr, out_len)` to fetch a
   binary `FLKW` `MSG_CATALOG_DELTA` (`S3DC`) envelope whenever resident assets
   changed since `since_rev`. Steady-state frames return `0` without modifying
   the buffer. In Blood use `session.copy_catalog(since_rev, mut output)`.
4. Call `floki_game_frame(token, out_ptr, out_len)` to copy one binary `FLKW`
   `MSG_FRAME` packet (optional `S3DF` scene, rects, UTF-8 HUD, raw `PCM16LE`).
   Query with zero capacity or retry a short buffer; both leave the buffer
   unchanged. A successful copy writes the exact byte count and releases stepping.
5. Call `floki_game_step(token, ticks, actions_ptr, actions_len, look_dx, look_dy)`
   with `1..=16` simulation ticks, up to 16 ordered ID/value pairs as signed
   64-bit words, and raw mouse look deltas. A result of 1 commits the tick batch
   and generates one presentation covering `ticks * 200` stereo audio frames.
   Return to step 3/4 before sending more input.
6. Call `floki_game_close(token)` once before unloading the library. It returns
   1 on release. Calls on a released or busy token return zero.

Pass the copied frame bytes to [`floki_player.decode_wire_observation`](observation.blood).
The decoder checks the `FLKW` CRC32C envelope, clock, `S3DF` geometry, rects,
UTF-8 HUD, and stereo PCM layout, returning an `Observation` with the title's
state digest. Repeated copies for redraws return the same packet with zero
heap allocations. Submit its audio only once.

A rejected step returns `false` in Blood or 0 through the bridge and consumes
no tick. Check that the preceding frame copy completed and that the tick batch,
input, and budget are valid. A zero frame length means delivery failed. If
presentation fails after an accepted step, the ticks remain committed. Close
the session without resending that input. The [delivery tests](playback_tests.blood)
cover batched stepping, steady-state catalog skips, short buffers, redraws, the
final tick, and failed presentation.

## Automate and replay

Pass these argument lists to the title executable from the project directory.
The first invocation records two actions across three ticks. The second
replays the file and produces the same trace for deterministic rules.

```text
--ticks 3 --action 0 1 -1 --action 2 1 1 --trace first.trace --record first.actions
--ticks 3 --input first.actions --trace replay.trace
```

- `--level ID` selects an exact level ID. The default is the first level.
  `--seed N` overrides that level's seed in all modes.
- `--ticks N` requires `--trace FILE`. The player rejects counts outside 1 through
  the smaller of the level budget and 1,048,576 ticks. Live play ends at this
  limit. A piped session must finish with EOF or `quit` at or before the limit.
- Choose either `--input FILE` or repeated `--action TICK ID VALUE`, or omit both
  for empty input. Both input sources require `--ticks`. Supply events in
  strictly increasing `(tick, ID)` order with ticks in `0..N` excluding `N`.
  The player rejects a recording with any later event. IDs are nonzero `u32`,
  values are `i32` and numbers use canonical decimal spelling.
- `--record FILE` saves the action log. Recordings and traces bind the validated
  plan, level index and seed through `floki_title.simulation_identity`. Match
  all three and use the same title build for replay. An action log stores
  events, so the caller supplies the total duration separately.
- Use distinct, portable project-relative paths such as `out/test.trace`.
  The [title path rules](../title/assets/asset.blood) apply. The player checks
  every component for [JSON and glTF names](../title/documents.blood),
  including nested archive suffixes. Output files must be new and their
  parent directories must already exist.

On scripted success the player writes `ticks`, `plan_sha256`, `state_blake3`,
`level_index`, `seed`, `actions` and `samples` to stdout in that order, one
`key=value` per line. The state is the final post-tick digest. The exit code is
0 for success, 2 for invalid arguments or commands and 1 for title, recording
or I/O errors.
