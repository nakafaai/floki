# ADR 0007. Blood game titles, playback and staged delivery

Accepted on 2026-12-31. Updated on 2027-01-02 for canonical `.fmesh`/`.fpcg` admission, unified resident world ABI, `FLKW` binary framing, 6-export native bridge, FrameGraph IR and cross-OS presenters.

Related decisions include the [unified engine](0002-unified-game-cinema-companion.md), [device-resident physics](0004-gpu-unified-physics.md) and [film runtime boundary](0008-film-runtime-show-boundary.md).

## Context

A title author needs to test the same rules interactively and under recorded input. A generic engine demonstration can exercise host code, but it cannot establish that the consumer's title was compiled or that its rules produced a particular result. A game also needs a way to stage a specific executable and its content for review without granting a build tool access to a store account.

## Decision

### A consumer owns the game

Keep the title in a separate Blood workspace with its own `package.lock`. In the [starter](../../pkg/cli/game/scaffold.blood), `rules` declares `caps: []` and owns the world and movement rules. The `playable` package maps controls and presents that same state. The lobby wall's cell determines where movement stops, where the wall appears and which world digest enters the plan. Moving the wall invalidates recordings for the old world. Engine packages never import the consumer.

- [`floki_title`](../../pkg/title/README.md) depends only on `floki_core` and has no host capabilities. It defines the specification, 240 Hz tick and 48 kHz sample schedule, content pins, scene codecs, action log, state trace and offline verification contracts.
- [`floki_player`](../../pkg/player/package.blood) depends on `floki_core` and `floki_title`. It uses filesystem, standard I/O and environment capabilities. Its [rules interface](../../pkg/player/rules.blood) separates input bindings, state transitions, digests, descriptions, incremental resident catalog deltas (`catalog_delta`) and presentation (`present`). The [session driver](../../pkg/player/session.blood) uses the same factory and step function for interactive and recorded sessions.
- [`floki_game`](../../pkg/game/README.md) remains a gameplay library. The [desktop host](../../pkg/host/README.md) supplies independent host and packet functionality. Neither determines the starter's gameplay.

### Separate title records from world export

The [title package](../../pkg/title/documents.blood) owns the JSON and glTF name policy across plan validation, resources, portable paths and CLI staging. Check all path components including nested compression suffixes. A source literal may contain a documentation URL, so source scanning checks its final suffix. Opaque game resource payloads are also inspected for disguised UTF-8 JSON (`{`/`[`), XML/HTML (`<`), GLB (`glTF`), ZIP (`PK`) and native executable headers (`MZ`, ELF, Mach-O), and typed asset extensions (`.png`, `.ktx2`, `.r8`, `.exr`, `.wav`, `.fmesh`, `.fpcg`, `.fpak`) must match their declared `ContentKind`, magic header and size bounds:

- `.fmesh` admits the single canonical meshlet format (`FMESH\0\r\n` magic, version 3, 88-byte header, optional UV0/MikkTSpace tangent/4-bone skinning attribute streams defined in [`pkg/assets/meshlet/header.blood`](../../pkg/assets/meshlet/header.blood)) under `ContentKind.Mesh`.
- `.fpcg` admits canonical procedural assets (`FPCG\0\r\n\0` magic, version 1, at least 20 bytes) under `ContentKind.World`, `ContentKind.Mesh`, or `ContentKind.Texture`, and [`is_runtime_asset_path`](../../pkg/title/assets/asset.blood) admits `.fpcg` alongside `.fmesh`, `.ktx2`, `.wav`, `.exr`, `.png`, and `.fpak`.

Decode each typed binary record with its current codec. Opaque textures and audio still need a format decoder at the consumer.

The [world exporter](../../pkg/cli/export_cmd.blood) consumes a serialized world and writes platform recipes and JSON manifests. It stays outside `game` and its offline job allowlist. Use `game build` for title executables or libraries, `game package` for desktop delivery, and `game web-bundle` for WASI WebGPU itch.io bundles. The historical Tide desktop workload (`pkg/desktop`, subsequently retired in E04 in favor of [pkg/verify/game](../../pkg/verify/README.md#game-benchmarks-and-title-independent-parity)) retained separate replay, sound and release evidence at acceptance time.

### Keep native authority at the app boundary

The [viewer](../../pkg/cli/dispatch/entrypoint.blood) selects the provider set exhaustively by mode. Inspection has no native provider. Readback and audio preview each get their own services. The combined probe and window need both. Blood 0.0.30 does not expose a `caps`-only native GPU or audio output API (`gpu` and `audio` in the Blood catalog are pure CPU/simulator/DSP packages, while `ui` requires `allow_ffi: true`), so `std.Unsafe` and native driver FFI remain isolated at the trusted Floki host root. Generated `rules`, `playable`, `game` and `bridge` packages never acquire `std.Unsafe` or GPU/audio device packages and communicate only via typed `floki_player.Frame` / `WorldCatalogDelta` records over standard streams (line agent or `FLKW` binary wire) or the fixed 6-export C-ABI.

The CLI generates one [fixed bridge](../../pkg/cli/game/native/bridge.blood) with six exports: `floki_game_open`, `floki_game_bindings`, `floki_game_catalog`, `floki_game_step`, `floki_game_frame`, and `floki_game_close`. Its capability ceiling matches the game entry's filesystem, standard streams and environment grants. The exported functions require no effects. The app owns the event loop, display, audio and output buffers. The player's [native session](../../pkg/player/playback.blood) and [`FLKW` wire server](../../pkg/player/agent.blood) share input validation, resident catalog delta caching, batched stepping and CRC32C-checked binary frame encoding ([`wire.blood`](../../pkg/player/scene3d/wire.blood)).

1. `floki_game_open(level, seed)` returns a thread-local token after validating physical controls and the initial binary `FLKW` frame.
2. Optional `floki_game_bindings(token, out)` copies raw 14-byte little-endian binary binding records (`0` when empty) without gating frame delivery.
3. `floki_game_catalog(token, since_rev, out)` copies one binary `FLKW` `MSG_CATALOG_DELTA` (`S3DC`) envelope only when resident assets changed since `since_rev`; steady-state frames return `0` without modifying `out`.
4. `floki_game_frame(token, out)` copies one binary `FLKW` `MSG_FRAME` packet (optional `S3DF` scene delta, 20-byte overlay rects, UTF-8 HUD, raw `PCM16LE`). A short buffer returns the required byte count without writing. A complete copy releases stepping.
5. `floki_game_step(token, ticks, actions, look_dx, look_dy)` commits a batch of `1..=16` simulation ticks with raw mouse look deltas and runs `present` once over the full `ticks * 200` stereo audio interval. If presentation then fails, the frame call returns zero; close the session with `floki_game_close` instead of retrying input. Busy or released tokens reject further operations.

The native hosts accumulate monotonic time at 240 ticks per second. Each committed tick contributes one 200-frame stereo interval at 48 kHz, including silence, and repainting never resubmits audio. Interactive GPU rendering lowers resident `S3DC`/`S3DF` worlds through the backend-shared [FrameGraph IR](../../pkg/pass/README.md) (`pkg/pass/framegraph/`, 8-pass interactive topology with transient heap aliasing and 0 B DRAM for `MemorylessTbdr` targets), the shared resident [`GpuWorld`](../../pkg/gpu/world/types.blood) core (5 `LookBin`s, up to 64 lights / 8 shadow casters, 0 B static upload on steady-state frames), and canonical 25+7 [`VisPixel`](../../pkg/gpu/visbuf/abi.blood) visibility buffers onto cross-OS presenters:

- **Windows D3D12:** [`DxWorldPresenter`](../../pkg/gpu/dx/present/presenter.blood) (Flip-Model swapchain, placed transient heaps, hardware GPU timestamps, multi-shadow atlas, textured shading, optional DXR/SVGF GI hook, HUD overlay and offscreen RGBA8 readback).
- **macOS Metal 3 TBDR:** [`AppleWorldPresenter`](../../pkg/gpu/apple/present/presenter.blood) (3-frame UMA shared upload ring, `dispatch_semaphore_t` pacing, Reverse-Z shadows, 32-bit Visibility Buffer, textured MikkTSpace resolve, post-FX and cross-OS audio clock parity).
- **Linux Vulkan 1.4:** [`VkWorldPresenter`](../../pkg/gpu/vk/present/presenter.blood) (Pure Blood SPIR-V assembler, dynamic rendering, Gamescope/WSI presentation, 3 frames in flight, Steam Deck 1280x800 @ 90 FPS and desktop presets).

The executable and bridge are separate roots. Both depend on the title's `playable` session, so no library imports an executable with an effectful main. Source verification admits the two generated bridge files together and includes their exact bytes in the build identity. A changed grant or extra module invalidates the package. Desktop executables, the WASI command, Android shared libraries and iOS archives have separate output paths and receipts. Only desktop receipts can supply the desktop packager.

### Execute trusted workspaces explicitly

The [CLI](../../pkg/cli/README.md#plan-run-replay-and-package-a-game-scaffold) separates commands that invoke the toolchain or run a title from operations on existing files. The former require a trusted directory. A frozen lock constrains dependency resolution. It does not sandbox a consumer's code.

1. `game new DIR [--floki-rev COMMIT]` writes source and manifests. The optional revision is a full lowercase commit ID. Run `blood pkg lock` and `blood pkg fetch` in the consumer workspace and review the lock. `game check DIR` invokes the frozen compiler.
2. `game plan DIR` executes the consumer's `game.main --emit-plan` invocation. The generated `game.plan` is a bounded [`FLKPLAN1` record](../../pkg/title/plan_codec.blood). The plan digest covers the exact encoded bytes. The CLI validates the output before use.
3. `game build DIR` regenerates the plan and [publishes](../../pkg/cli/game/publish.blood) the native desktop executable in `out/` by default. The [`floki.game.build.v3` receipt](../../pkg/cli/game/build_receipt.blood) binds the title, plan, project, modules, lockfile, compiler, optimization settings, target, launch path and output bytes. Rebuild to replace an older receipt.
4. `game play DIR` rebuilds and starts a terminal session by default. `game agent`, `game view`, `game run`, `game preview` and `game slice` use the verified current desktop build. The last three commands take a level, seed, tick count and either ordered actions or a recorded action log. The default duration is 240 ticks capped by the level budget.

The [compiler selector](../../pkg/cli/game/compiler.blood) resolves an executable from absolute `PATH` entries. Check, plan and build invoke that path with `BLOOD_TOOLCHAIN=local` to prevent toolchain dispatch. The build rechecks the resolved path, file identity and SHA-256 between invocations. It records `compiler_sha256` and `compiler_bytes` separately from the version string and the digest of the exact `blood version` output, including its final LF. Machine paths and file IDs stay local.

### Map physical input and present each tick

The [desktop viewer](../../pkg/cli/game/view.blood) launches the verified executable as a separate process. The [agent stream](../../pkg/cli/game/stream.blood) checks the unversioned `ready` line (`level_index`, `seed`, `tick_limit`, `plan_sha256`, `bindings_hex`), and the [binary `FLKW` transport client](../../pkg/cli/game/transport/wire.blood) streams `S3DC`/`S3DF` frames with zero hex overhead (`game_transport_sync_catalog`, `game_transport_step_and_present`). The title can advertise up to 64 [bindings](../../pkg/player/bindings.blood). Logical action clients can use an empty map. The window and scripted key probes require a nonempty map. The host checks each bounded frame reply, tick and final action count. Closing early sends `quit` (or `CMD_QUIT`). A failed exchange aborts the child.

The [input map](../../pkg/player/input_map.blood) converts keys, mouse buttons, controller buttons, stick directions, raw mouse look (`.MouseLook`), 2D analog sticks (`.StickLeft2D`, `.StickRight2D`) and analog triggers (`.TriggerLeft`, `.TriggerRight`) to ordered action ID/value pairs and raw axis deltas. A press survives a short tap. A held action repeats each tick and emits zero on release. Equal values coalesce and opposing values cancel for that action. Record logical actions so replay is independent of the physical device.

The initial picture carries no audio. Each 240 Hz tick covers 200 stereo frames at 48 kHz. The [Windows loop](../../pkg/cli/game/window.blood) submits each span once and displays the latest picture. Its [timeline](../../pkg/cli/game/timing/timeline.blood) limits outstanding title audio to 100 ms while retaining whole and fractional ticks. It tracks WASAPI lead silence separately from title samples. Loss of focus or a zero-sized window pauses simulation and resets the audio queue. Resuming starts at the next title interval.

### Keep the input and state trace together

`run`, `preview` and `slice` each write a single `FLKRUN01` file named `game.run`, `game.preview` or `game.slice`. It binds the exact build receipt by SHA-256, records the zero-based level index and effective seed, embeds a length-prefixed [`FACT` input log](../../pkg/title/input/actions.blood) and [`FTRC` trace](../../pkg/title/trace.blood), and ends with a BLAKE3 checksum. The [record layout](../../pkg/title/README.md#record-and-replay-a-session) distinguishes build identity from simulation identity.

`game replay DIR` defaults to `game.run` and also accepts either of the other recording names. It executes the title again using the embedded actions, checking the state digest after every tick, including ticks without input. `slice` performs this check immediately. A final-state comparison alone would miss divergence followed by reconvergence.

### Keep offline evidence separate

| Operation | Evidence and limits |
| --- | --- |
| [Import and cook](../../pkg/cli/game/import_cmd.blood) | Checks source formats (`.fmesh`, `.ktx2`, `.wav`, `.exr`, `.png`), records license decisions and losses, writes a verified `.fpak` archive and binary asset documents. A declared license still requires review. |
| [Desktop and web package](../../pkg/cli/game/package_cmd.blood) | Checks staged executables (`--runtime` optional standalone bundle), current project and trusted build receipt; [`web_package.blood`](../../pkg/cli/game/web_package.blood) packages verified WASI builds into `web-itch.zip`. Local archives and SteamPipe previews never upload. |
| [Deck audit](../../pkg/cli/game/deck_audit.blood) | Checks a generic host fixture, Linux preview and stage policy offline. `device_validated=false` remains explicit. |
| [Frame comparison](../../pkg/cli/game/frame_diff.blood) | Compares supplied PNGs and optionally verifies a binary golden corpus with external approval. It cannot generate a capture or grant approval. |
| [Jobs](../../pkg/cli/game/job_policy.blood) | Restricts execution to `new`, `cook`, `import`, `package`, `deck-audit` and `frame-diff`. The CLI runs one queued handle explicitly. |

The [job CLI](../../pkg/cli/game/jobs_cmd.blood) publishes its contract through `game job schema`. It stores bounded `FLKJOB02` records with `timeout_ms` and `elapsed_ms` and returns text reports. `start` queues a job with optional `--max-output N` and `--timeout-ms N` (100 through 300,000 ms, default 60,000 ms), `run` executes it in process under monotonic clock deadline checkpoints transitioning to `Succeeded`, `Failed` or `TimedOut` (`error=job.timeout`), and `cancel` applies only while queued. No MCP tool manages the game queue. Runtime readers accept current formats only.

## Consequences

- Consumer code can evolve without adding title-specific behavior to the engine. A title author must keep `Rules.digest` complete and stable. A field omitted from the digest can change without detection.
- The [source digest](../../pkg/cli/game/source.blood), plan and executable receipts let a reviewer identify the inputs to a recording. Keep the matching artifacts together. Checksums cannot establish who produced them.
- A successful replay verifies simulation. Hardware presentation and audio require explicit device modes and separate checks across D3D12, Metal 3 and Vulkan 1.4. Packaging never launches the staged executable, uploads a depot or publishes a store page.

## Alternatives considered

Embedding a demonstration game's rules in the CLI would couple consumer tests to the engine fixture. Maintaining a second editable plan would let configuration drift from executable code. A standalone input file and a final state hash would allow mismatched recordings and miss intermediate divergence. The consumer entry points and self-contained trace avoid those failure modes.

See the [recipe and license catalog](../game-capability-catalog.md) for executable examples and the scope of each check.
