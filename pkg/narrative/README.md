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
- Serializes complete VM state with canonically sorted maps and a 32-byte BLAKE3 integrity digest (`StorySaveV1`).

## Internationalization and bidi run tagging

[i18n.blood](i18n.blood) provides `I18nCatalog` and `LocaleTable`:

- BCP-47 locale normalization and fallback chain resolution (for example `id-ID` -> `id` -> `en`).
- CLDR/ICU integer cardinal plural rules (`Zero`, `One`, `Two`, `Few`, `Many`, `Other`) across English, Indonesian/Malay/CJK, French, Russian/Ukrainian, Polish, Arabic, and Hebrew.
- Named `{var}` placeholder interpolation with `{{` and `}}` escaping.
- Unicode bidirectional (`LeftToRight` / `RightToLeft`) run segmentation and visual ordering for mixed Arabic, Hebrew, digit, and Latin strings.

## Verification

Run `blood --frozen --read-only-store test pkg/narrative --release --engine native` and `blood --frozen --read-only-store lint --json` after syncing the workspace with `blood --frozen check`.
