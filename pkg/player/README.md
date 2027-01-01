# Floki player

`floki_player` runs a title's [Rules](rules.blood) from terminal input, scripted
actions or a binary recording. Every mode uses the [same loop](session.blood).
One step advances the simulation by 1/240 second and covers 200 logical sample
frames at 48 kHz. The loop waits for input in live mode and runs without pacing
in scripted mode. It opens no display or audio device.

## Connect a title

Implement `floki_player.Rules` for the title's owned state. Blood 0.0.30
requires `std.Storable` on the state so the player can mutate the factory result.
The factory receives a zero-based level index and the effective `u64` seed.
Call the player from the executable entry point with the title spec and factory.

```blood
pub fn main() -> u8 needs { std.sys.Fs, std.sys.Stdio, std.sys.Env } {
    floki_player.play(rules.title(), create)
}
```

- `step` receives the zero-based tick and its borrowed actions in ascending ID
  order. It runs once even on ticks with no actions.
- `digest` returns the 32-byte BLAKE3 of all gameplay-relevant state in a stable
  encoding. The player records one digest immediately after each step.
- `describe` returns the text to show initially and after each live step.

The [tests](session_tests.blood) exercise two different state types. The
[title package](../title/README.md) owns the plan, action and trace formats.

## Play and record

Launch the title executable with no arguments. Type an action ID and value
such as `1 -1` or `1 1` to take one turn. The title decides what each action
means. An empty line advances one tick without an action. Type `quit` or close
stdin to finish. A final unterminated command is accepted at EOF. Each line
may contain up to 256 bytes before LF.

Pass `--record live.actions` to save a live session. Add `--trace live.trace`
to save the post-tick digests. The last displayed turn number is the tick count
to use for replay, including any trailing turns without input.

## Automate and replay

Pass these argument lists to the title executable from the project directory.
The first invocation records two actions across three ticks. The second
replays the file and produces the same trace for deterministic rules.

```text
--ticks 3 --action 0 1 -1 --action 2 1 1 --trace first.trace --record first.actions
--ticks 3 --input first.actions --trace replay.trace
```

- `--level ID` selects an exact level ID. The default is the first level.
  `--seed N` overrides that level's seed in either mode.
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
  The [title path rules](../title/asset.blood) apply. Output files must be new
  and their parent directories must already exist.

On automated success the player writes `ticks`, `plan_sha256`, `state_blake3`,
`level_index`, `seed`, `actions` and `samples` to stdout in that order, one
`key=value` per line. The state is the final post-tick digest. The exit code is
0 for success, 2 for invalid arguments or commands and 1 for title, recording
or I/O errors.
