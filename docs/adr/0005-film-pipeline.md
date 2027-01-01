# 0005. Floki film pipeline

Status: Accepted for implementation (2026-12-31). Amended by [ADR 0008](0008-film-runtime-show-boundary.md) (2027-01-01) for the one-binary runtime, show boundary, F1-F5 and archive split.

Related: [ADR 0008](0008-film-runtime-show-boundary.md) (film runtime and show package boundary).

## Context

Floki has a 100% Pure Blood engine with 36 packages at the start of this decision. Film work is split across demo-specific paths: `pkg/cli/showcase_*` hardcodes four showcase films at 4K30 with DXR and NVENC, `pkg/cli/study_*` hardcodes three five-second DXR studies, `pkg/cli/jobs.blood` renders only PNG stills or storyboards from ABI 1 JSON worlds, and `pkg/cinema/edit*` plus `pkg/interop/mux*` provide a strong editorial and container core without a user-facing pipeline. `pkg/cli/planner*` already provides generic shard leases and checkpoints. Nenek Sukahati uses its own show runner and JSON episode data, so it does not exercise a generic Floki film command.

The owner wants Floki to be a film pipeline that is as simple as writing a film in Blood and building it, for short and long films, with its own original design and without leaving 100% Pure Blood. A film must be authored in Blood; JSON is only a generated artifact.

## Decision

1. **A film is a Blood program.** A film project is a Blood consumer workspace that pins Floki packages in its own `package.lock`, defines its scenes and film entry in Blood, and builds one film binary. Film content never enters the Floki engine workspace. A film binary can be run directly or through the `floki film` host commands.
2. **Add `pkg/film` (`floki_film`) as a `caps: []` library.** It owns the show-neutral contract: `FilmSpec`, `DeliverySpec`, `ShotSpec`, validation findings, exact frame to 240 Hz tick and 48 kHz sample partitions, plan digest, and later reel, receipt, delivery, and schedule modules. It depends only on pure library packages and never on GPU, render, show, or host packages.
3. **Host orchestration lives in a new `pkg/cli/film/` folder.** It provides argument parsing, project scaffolding, file I/O, explicit film compilation, GPU capture calls, delivery, and receipts. `pkg/cli`'s top-level folder and the engine libraries stay within their size ceilings.
4. **Target commands:** `floki film new DIR`, `check DIR`, `plan DIR`, `build DIR`, `preview DIR`, `render DIR`, and `deliver DIR`. Defaults are 30 fps, stereo 48 kHz, 180 degree shutter, and 32 samples; every default is overridable. [ADR 0008](0008-film-runtime-show-boundary.md) supersedes the original recipe model. The explicit `film build DIR` command invokes Blood. Daemon paths do not launch the compiler.
5. **The canonical artifact is generated, not authored.** A film's plan, receipts, manifests, and delivery reports are canonical JSON with SHA-256 or BLAKE3 pins. `FilmSpec` round-trips through JSON only to bind stages. Authors write Blood; the JSON files are outputs and validation inputs.
6. **Long-form support is structural.** The contract models a film as ordered shots with half-open frame ranges, later grouped into reels. Schedules use rational rates and exact integer projections; no float duration accumulation. Shots are independently renderable; serial shots consume a checkpoint. The existing `PlannerJob` lease and checkpoint layer maps film ranges to workers.
7. **Show boundary remains one-way.** A show such as Nenek Sukahati may implement scene providers and adapt its show data to `FilmSpec`. Floki never imports show names, cast, wardrobe, or episode data. `pkg/visibility` already tests that show names cannot enter its shaders.
8. **Demo pipelines stay as examples.** `showcase`, `study`, and `rainlight` remain byte-for-byte regression examples in the first migration. Wave 3 extracts their generic film camera, capture, and delivery functions into reusable modules, then they call those modules without changing their pinned pixels.

## Consequences

- `pkg/film` is added to `workspace.blood`, `pkg/cli/dag.blood`, `pkg/cli/dag_tests.blood`, `pkg/cli/source_audit.blood`, `pkg/cli/source_audit_tests.blood`, `pkg/cli/candidate_tests.blood`, `.github/workflows/ci.yml`, and the current package counts in the guides.
- Existing film demos continue to run unchanged until extraction. A later PR removes only duplicated code, with 0 LSB regression evidence.
- `floki film check` is CPU-only and deterministic. Rendering and delivery remain explicit device commands.
- A film cannot be selected through string paths from untrusted input; the film binary owns its scenes and the plan pins inputs.

## Follow-up work

- Wave 1: finish `pkg/film` schedule and receipt types; add `pkg/cli/film/` host commands and a generated starter film workspace.
- Wave 2: wire `EditTimeline` into `floki film edit` and keep EDL round-trip tests.
- Wave 3: extract the generic DXR film camera/development path, then add MetalRT and Vulkan parity.
- Wave 4: reels, per-shot cache, sharded render, delivery presets, and Nenek adapter.
