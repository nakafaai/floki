# ADR 0007. Blood game titles, playback and staged delivery

Accepted on 2026-12-31. Updated on 2027-01-01 for compiled consumer titles and binary replay.

Related decisions include the [unified engine](0002-unified-game-cinema-companion.md), [device-resident physics](0004-gpu-unified-physics.md) and [film runtime boundary](0008-film-runtime-show-boundary.md).

## Context

A title author needs to test the same rules interactively and under recorded input. A generic engine demonstration can exercise host code, but it cannot establish that the consumer's title was compiled or that its rules produced a particular result. A game also needs a way to stage a specific executable and its content for review without granting a build tool access to a store account.

## Decision

### A consumer owns the game

Keep the title in a separate Blood workspace with its own `package.lock`. The [starter](../../pkg/cli/game/scaffold.blood) separates `rules`, which declares `caps: []`, from the executable adapter in `game/main.blood`. The title owns level definitions, input semantics, deterministic state, content and saves. Engine packages never import the consumer.

- [`floki_title`](../../pkg/title/README.md) depends only on `floki_core` and has no host capabilities. It defines the specification, 240 Hz tick and 48 kHz sample schedule, content pins, scene codecs, action log, state trace and offline verification contracts.
- [`floki_player`](../../pkg/player/package.blood) depends on `floki_core` and `floki_title`. It uses filesystem, standard I/O and environment capabilities. Its [rules interface](../../pkg/player/rules.blood) separates state transitions, state digests and text descriptions. The [session driver](../../pkg/player/session.blood) uses the same factory and step function for interactive and recorded sessions.
- [`floki_game`](../../pkg/game/README.md) remains a gameplay library. The [desktop host](../../pkg/host/README.md) supplies independent host and packet functionality. Neither determines the starter's gameplay.

### Keep native authority at the app boundary

The CLI generates one [fixed package](../../pkg/cli/game/native/bridge.blood) with four exports. Its capability ceiling matches the game entry's filesystem, standard streams and environment grants. The exported functions require no effects. The rules package has no grants. The app owns the event loop, display and audio. The player's [native session](../../pkg/player/README.md#embed-a-native-session) and stream command share input validation, simulation and frame encoding. The bridge gives the host a thread-local token and copies the frame into caller storage. It exposes no reference to title state.

The executable and bridge are separate roots. Both depend on the title's `playable` session, so no library imports an executable with an effectful main. Source verification admits the two generated bridge files together and includes their exact bytes in the build identity. A changed grant or extra module invalidates the package. Desktop executables, the WASI command, Android shared libraries and iOS archives have separate output paths and receipts. Only desktop receipts can supply the desktop packager.

### Execute trusted workspaces explicitly

The [desktop viewer](../../pkg/cli/game/view.blood) launches only the verified executable through its standard agent protocol. This preserves a process boundary between editable title code and local platform drivers. The [stream](../../pkg/cli/game/stream.blood) checks the opening plan identity, exact tick sequence, bounded frame replies and final completion counts. Closing early sends a quit request. On failure the host aborts the child. No game project imports the Windows GPU package.

The [window loop](../../pkg/cli/game/window.blood) uses the desktop clock and carries partial ticks across pumps. It drains up to 24 ticks at a time, retaining any backlog. Each completed tick contributes one stereo block. Only the latest picture goes to the display. The CLI's existing platform entry supplies D3D11 and WASAPI operations. Device access requires explicit command flags and is unavailable to offline jobs.

The [CLI](../../pkg/cli/README.md#plan-run-replay-and-package-a-game-scaffold) separates commands that invoke the toolchain or run a title from operations on existing files. The former require a trusted directory. A frozen lock constrains dependency resolution. It does not sandbox a consumer's code.

1. `game new DIR [--floki-rev REV]` writes source and manifests. Run `blood pkg lock` and `blood pkg fetch` in the consumer workspace and review the lock. `game check DIR` invokes the frozen compiler.
2. `game plan DIR` executes the consumer's `game.main --emit-plan` invocation. The generated `game.plan` is a bounded [`FLKPLAN1` record](../../pkg/title/plan_codec.blood). The plan digest covers the exact encoded bytes. The CLI validates the output before use.
3. `game build DIR` regenerates the plan and [compiles and publishes](../../pkg/cli/game/publish.blood) `game.main`. The output is `out/game.exe` or `out/game` and a [`game.build` receipt](../../pkg/cli/game/build_receipt.blood). The receipt binds the title, plan, source and lock digest, platform, launch path, byte count and executable SHA-256.
4. `game play DIR` rebuilds and runs an interactive terminal session. `game run`, `game preview` and `game slice` use the verified current build. They take a level, seed, tick count and either ordered actions or a recorded action log. The default duration is 240 ticks capped by the level budget.

### Keep the input and state trace together

Each recording command writes a single `FLKRUN01` file named `game.run`, `game.preview` or `game.slice`. It binds the exact build receipt by SHA-256, records the zero-based level index and effective seed, embeds a length-prefixed [`FACT` input log](../../pkg/title/input/actions.blood) and [`FTRC` trace](../../pkg/title/trace.blood), and ends with a BLAKE3 checksum. The [record layout](../../pkg/title/README.md#record-and-replay-a-session) distinguishes build identity from simulation identity.

`game replay DIR` defaults to `game.run` and also accepts either of the other recording names. It executes the title again using the embedded actions, checking the state digest after every tick, including ticks without input. `slice` performs this check immediately. A final-state comparison alone would miss divergence followed by reconvergence.

### Keep offline evidence separate

| Operation | Evidence and limits |
| --- | --- |
| [Import and cook](../../pkg/cli/game/import_cmd.blood) | Checks source formats, records license decisions and losses, writes a verified archive and binary asset documents. A declared license still requires review. |
| [Package](../../pkg/cli/game/package_cmd.blood) | Requires a staged launch path and trusted build receipt. Checks the platform image and matching pins, copies the payload and verifies readback. SteamPipe output is preview-only. |
| [Deck audit](../../pkg/cli/game/deck_audit.blood) | Checks a generic host fixture, Linux preview and stage policy offline. `device_validated=false` remains explicit. |
| [Frame comparison](../../pkg/cli/game/frame_diff.blood) | Compares supplied PNGs and optionally verifies a binary golden corpus with external approval. It cannot generate a capture or grant approval. |
| [Jobs](../../pkg/cli/game/job_policy.blood) | Restricts execution to `new`, `cook`, `import`, `package`, `deck-audit` and `frame-diff`. The CLI runs one queued handle explicitly. |

The CLI uses text reports and bounded binary records. The separate [job bridge](../../pkg/cli/game/jobs_mcp.blood) uses MCP 2026-07-28 over stdio JSON-RPC for queue management. It has no execution tool. Runtime readers accept current formats only. Any migration belongs in an explicit offline tool.

## Consequences

- Consumer code can evolve without adding title-specific behavior to the engine. A title author must keep `Rules.digest` complete and stable. A field omitted from the digest can change without detection.
- The [source digest](../../pkg/cli/game/source.blood), plan and executable receipts let a reviewer identify the inputs to a recording. Keep the matching artifacts together. Checksums cannot establish who produced them.
- Interactive play is text-based. A successful replay supplies evidence about simulation only. It cannot establish GPU presentation, audio playback, hardware compatibility or store readiness. Packaging never launches the staged executable, uploads a depot or publishes a store page.

## Alternatives considered

Embedding a demonstration game's rules in the CLI would couple consumer tests to the engine fixture. Maintaining a second editable plan would let configuration drift from executable code. A standalone input file and a final state hash would allow mismatched recordings and miss intermediate divergence. The consumer entry points and self-contained trace avoid those failure modes.

See the [recipe and license catalog](../game-capability-catalog.md) for executable examples and the scope of each check.
