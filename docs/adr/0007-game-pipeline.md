# ADR 0007: Game pipeline: title contract, host CLI, and staged game delivery

Status: Accepted 2026-12-31 for Wave G1.

Related: [ADR 0002](0002-unified-game-cinema-companion.md) (unified game and cinema
architecture), [ADR 0004](0004-gpu-unified-physics.md) (device-resident simulation), and
ADR 0005 (film pipeline, in review with the film pull request).

## Context

- Floki main has 36 workspace packages listed in [workspace.blood](../../workspace.blood)
  with `only_blood_sources: true`. Layers 0 through 4 stay `caps: []`, and host I/O stays
  at the Layer 5 edge.
- Game runtime libraries already exist: [pkg/game](../../pkg/game/README.md) is the
  `caps: []` gameplay library (controller, interaction, triggers, AI sight and hearing,
  stealth, save and replay), backed by `pkg/graph`, `pkg/audio`, and the coupled 240 Hz
  physics and renderer packages.
- Those libraries have no title contract, no starter workspace, no game host command, and
  no generic host. A title author has no supported way to declare a game, validate it,
  preview deterministic ticks, or receive a machine-generated receipt.
- The film pipeline establishes the pattern this ADR adopts: a `caps: []` contract package,
  a dedicated host CLI folder under `pkg/cli/`, generated canonical JSON plans and receipts
  with SHA-256 digests, and a docs gate.
- A game title must live in a separate consumer repository that pins Floki through its own
  `package.lock`. Title names, assets, levels, script hooks, and save formats never enter
  the engine workspace.
- Tide Tower is a legacy proof of the player, input, and renderer path. It is not the
  foundation for the game contract, and keeping title-specific code on the engine critical
  path blocks clean reuse by other titles.

## Decision

1. **A title is a Blood program in a separate consumer workspace.** A game repository
   depends on Floki via `package.lock`, owns `game/main.blood` and its entry point
   `game.main`, and generates `game.plan.json` as the canonical JSON form of `TitleSpec`.
   The starter also writes `game/package.blood` pinned to an explicit Floki revision
   (never a placeholder), `game/main.blood`, `inputs/smoke.json`, and README and AGENTS
   guides. The dependency boundary is one-way: `Game -> Title -> Engine`. A game or title
   imports Floki contracts and libraries; Floki never imports a title.

2. **Add `pkg/title` (`floki_title`) as a pure contract package.** It declares `caps: []`
   and depends only on `floki_core`. `pkg/game` already names the gameplay library and
   stays untouched. `pkg/title` exports:
   - Title model: `TitleSpec`, `LevelSpec`, `TargetSpec`, `ContentBinding`, `ContentLedger`,
     `TitleIssue`, `TITLE_SCHEMA`.
   - Tick-native time: `TITLE_TICK_HZ = 240`, `AUDIO_HZ = 48000`, `SAMPLES_PER_TICK = 200`,
     and exact schedule helpers `tick_samples`, `sample_range`, `ticks_for_frames`.
   - Evidence: `RunReceipt`, `ReplayReceipt`, `BundleManifest`, `BundleDigestLedger`,
     `PackageReceipt`, `verify_bundle`.
   - Operations: `validate`, `plan_digest`, `level_at`, `check_title`.

   The package performs no host I/O, touches no devices, reads no wall clock, and holds no
   mutable global state. Digests are SHA-256 over canonical JSON. Receipts bind the input
   log, world geometry, and final state hash. A replay must converge to the same receipt or
   fail. Bundle verification reads back external content pins from the manifest rather
   than trusting embedded claims. Any title claim without a receipt stays in draft.

3. **Host commands live in a new folder `pkg/cli/game/`.** Wave G1 ships five commands;
   the rest arrive in later waves only when their underlying engine slice is proven.

   | Command | Wave | Behavior |
   | --- | --- | --- |
   | `floki game new DIR [--floki-rev REV]` | G1 | Writes the starter workspace, `game.plan.json`, `game/package.blood` pinned to the Floki revision (no placeholder), `game/main.blood`, `inputs/smoke.json`, README, and AGENTS. |
   | `floki game check DIR` | G1 | Validates the title spec, levels, targets, and content ledger. |
   | `floki game plan DIR` | G1 | Emits the canonical plan JSON and its digests. |
   | `floki game build DIR` | G1 | Emits the recipe `game.build.json` with `executed: false`; never runs it. |
   | `floki game preview DIR` | G1 | Runs deterministic CPU headless ticks through `floki_game.GameSession` on the starter room and emits a `RunReceipt`. |
   | `import`, `cook`, `run`, `replay`, `export`, `package`, `verify` | G2+ | Reserved for later waves; not exposed as working G1 commands. |

   Every command writes JSON to stdout and human diagnostics to stderr, exits `0` on
   success, `1` on findings or failure, and `2` on usage error, never prompts
   interactively, and never spawns a compiler or upload. The `preview` receipt carries
   `backend: "cpu-headless"`, state, world, and input digests, and the covered audio
   sample range. It makes no pixel or render claim and does not emit a `rendered: false`
   placeholder pipeline.

4. **Grant the dependency and update the workspace records.** `cli -> title` is added to
   [pkg/cli/dag.blood](../../pkg/cli/dag.blood),
   [pkg/cli/package.blood](../../pkg/cli/package.blood), and
   [workspace.blood](../../workspace.blood), and the workspace, DAG, source audit, docs
   gate, and CI counts move from 36 to 37 packages. Host code goes in the `pkg/cli/game/`
   subfolder because the top-level `pkg/cli` folder is under a shrink-only file ceiling
   and cannot grow.

5. **The title repository boundary is strict.** Floki never imports game names, assets,
   level data, or save formats. A title adapter resolves its own data files and converts
   them into engine inputs. Content bindings exchanged with Floki are a key plus a SHA-256
   digest only; the engine validates the pin and never owns the content.

6. **Delivery is staged and honest.** Export, package, and Steam integration belong to
   later waves. Preview and run receipts are machine-generated from executed commands, not
   hand-authored JSON. A task is not marked Done without its gates and tests. A
   `game.build.json` with `executed: false` is explicitly a staged recipe artifact. The
   Steam SDK 1.65 update and live private depot verification are gated separately. Store
   uploads, store page edits, and owner approvals stay outside the engine and are never
   automated by a Floki command.

7. **Tide Tower is frozen and scheduled for retirement.** No new feature goes into Tide
   Tower. Low-level Windows host primitives may be extracted into generic `DesktopHost`
   and `DesktopScene` modules when that simplifies the replacement. Tide title, render,
   audio, documentation, and tests are removed in a dedicated cleanup after the generic
   slice and package proofs replace them. No patch-on-top migration preserves Tide-specific
   code in the engine.

8. **Work is agent-native and conflict-free.** Each worker uses its own worktree and one
   writer per file. An integrator owns shared count and manifest files. Film, Nenek
   Sukahati, and other open pull requests stay untouched. Game work enters the merge queue
   alongside film PR #202, with film merged first or rebased as queued. Tests and Blood
   0.0.30 rewrite passes run locally before handoff, and generated receipts serve as the
   handoff record between workers.

## Consequences

### Positive

- One contract package defines title identity, time base, content pins, receipts, and
  bundle verification for every game title.
- A new title starts from a repeatable `floki game new` scaffold with an explicit Floki
  revision pin instead of copying an example.
- `floki game preview` produces a real deterministic headless receipt from executed ticks,
  giving objective evidence before any renderer or platform host exists.
- The consumer boundary keeps title data in its own repository and keeps Floki's package
  graph and source audit clean.
- Staged artifacts such as `executed: false` recipes and draft claims cannot be mistaken
  for shipped capability.

### Costs and risks

- Adding `pkg/title` changes the package count, DAG grants, source audit pins, docs gate,
  and CI expectations, which conflicts with parallel count edits from film PR #202 and
  requires integrator sequencing.
- G2 and G4 follow-up tasks depend on Astra and owner outputs that are not yet available;
  gameplay host, renderer, and platform export work remain pending.
- The Steam ABI baseline is stale against SDK 1.65, so package and live verification work
  stays blocked behind its own gate.
- The contract types and receipts are new public surface. Runtime readers accept only the
  explicit current schema and fail closed on missing, older, or newer versions; any future
  migration must ship as a separate explicit offline tool rather than a runtime fallback.

## Alternatives considered

- **Extend `TideGame` as the contract.** Rejected: Tide Tower is a legacy proof; extending
  it would keep title-specific input, rendering, and audio paths as the engine foundation.
- **Use `pkg/game` as the title contract.** Rejected: `pkg/game` is the gameplay runtime
  library and already serves a different role; folding the title model into it would force
  unrelated coupling and a misleading name.
- **Adopt Godot or Unreal as an external engine.** Rejected by owner decision: Floki stays
  100% Pure Blood with its own DAG and deterministic receipt model.
- **Build an editor first.** Rejected: an editor before the contract and a proven vertical
  slice would encode unproven assumptions; the slice and package proofs come first.
- **Generate placeholder render and package pipelines in G1.** Rejected: `rendered: false`
  and similar fake outputs hide missing capability; G1 ships only executed CPU headless
  evidence and explicitly staged recipes.

## Follow-up work

- Wave G1 (this decision): `pkg/title`, `pkg/cli/game/` commands `new`, `check`, `plan`,
  `build`, `preview`, starter scaffold, tests, and docs.
- Waves G2 through G5: remaining host commands, generic desktop host and slice proofs,
  renderer integration, packaging and verification, Steam SDK 1.65 update, and Tide Tower
  retirement cleanup as tracked in the G1 report and tracker.

## Implementation status (2026-12-31)

The CPU-side game pipeline now includes:

- `pkg/title` scene/prefab/transition format (`scene.blood`), asset receipt/ledger/SPDX
  contract (`asset.blood`), golden-frame approval and comparison contract (`frame.blood`),
  and the original spec/content/schedule/receipt/delivery modules.
- `pkg/host/` generic `TitleRuntime`, `DesktopHost` driver, `DesktopScene` packet, HUD
  command stream, 48 kHz audio ring, verified `.fpak` loader with cooperative incremental
  `TitlePakLoader`, settings/rebinding/save slots, consent-gated telemetry, and the
  package-internal cross-OS `FpsHost`/`FpsControls` model.
- `pkg/cli/game/` commands `cook`, `import`, `slice`, `deck-audit`, `job`, and
  `floki verify frame-diff`, alongside `new`, `check`, `plan`, `build`, `preview`, `run`,
  `replay`, and `package`. `cook`/`import` block-compress RGBA8 KTX2 levels on CPU to BC7,
  BC5, or BC3, preserve existing blocks, and record `bc.quantization` losses honestly.
- `pkg/steam` updated to the Steamworks SDK 1.65 flat ABI with callbacks, manual dispatch,
  and restart checks; `floki game package` emits generic bundles and preview-only SteamPipe
  VDF handoff.
- Current-schema policy: `TitleSpec`, scene/prefab/cooked documents, asset manifests and
  receipts, bundle artifacts, run/replay receipts, golden corpora, `HostSettings`, and
  `TitleSave` accept only an explicit current `schema` field. Missing, older, or newer
  schema values fail closed with no legacy reader or automatic fallback.

Still external or later-phase: GPU renderer visuals and HUD overlay presentation (Astra),
Companion native producer (PR #199 coordination), live Steam client validation and
store/upload (owner/Astra), Stage 2 D3D12/Vulkan/Metal backends, and Tide Tower retirement
cleanup. No CPU receipt claims a GPU frame, Steam Deck device proof, or Steam upload.
