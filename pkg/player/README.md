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
every declared binding before constructing the state. The same slice is
available to the factory without a second file read. For a procedural title
with no bindings, return an empty list from `rules.resources()`.

```blood
pub fn main() -> u8 needs { std.sys.Fs, std.sys.Stdio, std.sys.Env } {
    floki_player.play(rules.title(), rules.resources(), create)
}
```

- `step` receives the zero-based tick and its borrowed actions in ascending ID
  order. It runs once even on ticks with no actions.
- `digest` returns the 32-byte BLAKE3 of all gameplay-relevant state in a stable
  encoding. The player records one digest immediately after each step.
- `present` receives the current state and a read-only [frame interval](playback.blood).
  Return a [Frame](presentation.blood) with the picture and just that interval's audio.
- `describe` returns the text to show initially and after each live step.
  Agent observations encode the same UTF-8 bytes as lowercase hex.

The [tests](session_tests.blood) exercise two different state types. The
[title package](../title/README.md) owns the plan, action and trace formats.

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
may contain up to 256 bytes before LF.

Pass `--record live.actions` to save a live session. Add `--trace live.trace`
to save the post-tick digests. The last displayed turn number is the tick count
to use for replay, including any trailing turns without input.

## Control a running game

Start the game executable directly with `--agent`. To save this example,
add `--record session.actions --trace session.trace`. Select a level and seed
with `--level ID` and `--seed N` at launch. The [protocol](agent.blood) uses
stdin and stdout. It accepts no file paths or code. Scripted options
(`--ticks`, `--action`, `--input`) are incompatible with `--agent`.

Wait for `ready protocol=1 level_index=I seed=S tick_limit=T plan_sha256=HASH`.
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
The limit is 256 bytes before LF, including any CR. A session allows 4,096
queries across all ticks and 1,048,576 action events. Agent mode accepts up to
4,096 levels, 123 bytes per ID, 1,024 bytes per world key and 4,096 bytes per
description before hex encoding. Unknown commands, unknown level IDs,
invalid arguments and over-limit requests abort the session without saving.
The title defines the meaning of each action ID.

The [frame reply](agent_frame.blood) is one line, in this order.

```text
frame tick=N state_blake3=HASH first_sample=S samples=C clear=U32 rects_le_hex=HEX hud_hex=HEX pcm16le_hex=HEX
```

Colors are packed as 0xRRGGBBAA. The clear value uses unsigned decimal.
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
Send the same [agent commands](#control-a-running-game) over stdin and read
the same replies on stdout. Keep transcripts on the host if needed.
Launch arguments, file recording and native devices belong to other hosts.

## Embed a native session

The [starter bridge](../cli/game/native/bridge.blood) exposes four functions
from the same title that serves the stream agent. Keep calls on the thread
that created the session. Follow the generated Blood header's thread and
trap rules. The caller owns every input and output buffer.

1. Call `floki_game_open` with the level index and seed. A nonzero token
   identifies the session. Read the initial frame before advancing.
2. Call `floki_game_advance` with the token and a slice of signed 64-bit
   action ID and value pairs. The length counts words. An empty slice moves
   one tick with no actions. A return value of 1 accepts one tick.
3. Call `floki_game_frame` with the token and a writable byte slice. The
   result is the required byte count, including LF, with no trailing NUL.
   A shorter buffer stays unchanged. Retry with enough room before the next
   tick. Decode the [same frame record](#drive-a-host) as the stream agent.
4. Call `floki_game_close` once. It returns 1 when it releases the session.

Zero signals failure for every call. Do not retain tokens across threads or
library unloads. The app maps platform events to actions, schedules ticks,
presents the rectangles and HUD, and sends stereo samples to its device.

Pass one complete reply including LF to `floki_player.decode_frame`.
The [decoder](observation.blood) checks the frame clock, field lengths,
UTF-8, geometry and stereo layout. It returns an `Observation` with the
title's digest. Verify that digest through replay when comparing runs.

For the starter, feed [keyboard and mouse transitions](starter_keys.blood)
to `StarterKeys.windows_key`. Use the arrows, A and D or the left and right
mouse buttons. Pass the pad buttons and signed left stick X to `windows_pad`.
The D-pad and stick generate one step per press. The stick engages at a
magnitude of 16,384 and releases at 8,192. Call `disconnect_pad()` on a
missing pad and `reset()` on focus loss. The first sample after reconnection
establishes a new baseline. Pass `take_input()` to the next tick. Repeated
keys are ignored and simultaneous opposite presses cancel.

Use the [CLI viewer](../cli/README.md#inspect-or-display-a-verified-player)
to exercise these bindings against a verified desktop executable. The host
decodes the agent's frames and submits samples from each completed tick.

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
  The [title path rules](../title/assets/asset.blood) apply. The player rejects
  `.json`, `.json5`, `.jsonl`, `.glb` and `.gltf` suffixes in any letter case
  for input, recording and trace paths. Output files must be new and their
  parent directories must already exist.

On scripted success the player writes `ticks`, `plan_sha256`, `state_blake3`,
`level_index`, `seed`, `actions` and `samples` to stdout in that order, one
`key=value` per line. The state is the final post-tick digest. The exit code is
0 for success, 2 for invalid arguments or commands and 1 for title, recording
or I/O errors.
