# Declarative branching narrative director and internationalization

`floki_narrative` is a Layer 4 zero-capability (`caps: []`) Pure Blood library for Ink/Yarn-style branching dialogue scripts, deterministic episode direction, typewriter cadence, and multi-locale internationalization.

## Declarative script compiler

[script.blood](script.blood) parses and compiles declarative `.blood`-friendly story text into validated `StoryProgram` bytecode:

- `=== knot_name ===` knots with link-time validation of every `-> target` and `-> END` divert.
- Typed variables (`bool`, `i64`, `str`) declared with `VAR` and mutated with `~ var = expr`, `+=`, and `-=`.
- Full-precedence conditional expressions (`{has_key}`, `{suspicion >= 50}`, `&&`, `||`, `!`, comparisons, and `visits(knot)`), supporting both single-line guards and structured `{cond}: / else: / endif` blocks.
- One-shot (`* [Label] -> target`) and sticky (`+ [Label] -> target`) choices with optional condition guards.
- World/audio/light/camera/fade event emissions (`<<command arg1 arg2>>`).

## Deterministic story VM and typewriter cadence

[director.blood](director.blood) executes `StoryProgram` inside `StoryDirector`:

- Tracks variable state, knot visit counts, and choice visit counts so one-shot choices disappear after selection while sticky choices remain available.
- Advances `TypewriterState` in milliseconds or exact 240 Hz rational ticks with comma and sentence punctuation pauses, character or word reveal mode, and `skip_to_end`.
- Queues interpolated `<<command>>` events in deterministic emission order via `drain_commands`.
- [Typed checkpoints](checkpoint.blood) use `StoryDirector.checkpoint()` and `StoryDirector.restore_checkpoint(program, checkpoint)?`. They preserve sorted variable and visit tables, pending commands, the active typewriter and already presented choices. Restore matches choices to the compiled instructions without replaying commands. The [game host](../host/checkpoint.blood) encodes this state directly in binary.
- The separate `StorySaveV1` API used by narrative JSON consumers keeps its BLAKE3 digest and requires explicit current versions on both the envelope and payload.

## Internationalization and bidi run tagging

[i18n.blood](i18n.blood) provides `I18nCatalog` and `LocaleTable`:

- BCP-47 locale normalization with RFC 5646 display casing (`zh-Hant-TW`), case-insensitive lookup keys, and fallback chain resolution (for example `zh-hant-TW` -> `zh-Hant` -> `zh` -> `en`).
- CLDR/ICU integer cardinal plural rules (`Zero`, `One`, `Two`, `Few`, `Many`, `Other`) with trap-free unsigned magnitude handling across `i64.MIN`, French million multiples (`Many`), and distinct Russian/Ukrainian (`Many`) vs Serbian/Croatian/Bosnian (`Other`) rules.
- Named `{var}` placeholder interpolation with `{{` and `}}` escaping.
- Unicode UAX #9 bidirectional (`LeftToRight` / `RightToLeft`) paragraph detection (treating Arabic-Indic digits `U+0660..U+0669` as weak `AN`), W/N/I embedding-level resolution, L2 visual run ordering, and combining-mark cluster preservation.

## Verification

Run `blood --frozen --read-only-store test pkg/narrative --release --engine native` and `blood --frozen --read-only-store lint --json` after syncing the workspace with `blood --frozen check`.
