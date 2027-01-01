# Game capability and recipe license catalog

Use the [CLI guide](../pkg/cli/README.md#plan-run-replay-and-package-a-game-scaffold) for complete commands and the [title contract](../pkg/title/README.md) for record formats. The examples below assume compatible `floki` and Blood 0.0.30 executables on `PATH` and a trusted consumer workspace.

## Engine and generated starter

Floki engine source and the [starter template](../pkg/cli/game/scaffold.blood) use `MIT OR Apache-2.0`. See the [MIT](../LICENSE-MIT) and [Apache-2.0](../LICENSE-APACHE) licenses. A consumer owns its game rules, content, lockfile and distribution decisions.

| Capability | Implementation | Evidence boundary |
| --- | --- | --- |
| Plan, scene, actions and trace | [Title](../pkg/title/README.md) | Pure data and validation with no host I/O. |
| Interactive play and scripted sessions | [Player](../pkg/player/session.blood) and [rules interface](../pkg/player/rules.blood) | Text input, state descriptions and per-tick digests from the title. No GPU gameplay or device measurements. |
| Check, plan and build | [Project source](../pkg/cli/game/source.blood) and [compiler](../pkg/cli/game/publish.blood) | Trusted workspace execution and a compiled binary with a build receipt. |
| Asset import and cook | [Cookers](../pkg/cli/game/cook.blood) and [archive writer](../pkg/cli/game/import_cmd.blood) | Local validation, compression, per-asset decisions and archive readback. |
| Desktop bundle and SteamPipe preview | [Packager](../pkg/cli/game/package_cmd.blood) and [stage writer](../pkg/cli/game/staging.blood) | File format and digest checks. No launch, upload or store approval. |
| Offline Deck audit | [Audit](../pkg/cli/game/deck_audit.blood) and [host](../pkg/host/README.md) | Generic host fixture and staged file policy. Device validation remains separate. |
| Golden frame comparison | [Frame verifier](../pkg/cli/game/frame_diff.blood) | Compares supplied PNGs. Approval belongs to an external reviewer. |
| Bounded jobs | [Queue policy](../pkg/cli/game/job_policy.blood) and [MCP bridge](../pkg/cli/game/jobs_mcp.blood) | Only an explicit CLI operation can execute an offline job. |

## External components and asset rights

| Component | License or contract | Distribution boundary |
| --- | --- | --- |
| Steamworks runtime | `LicenseRef-Valve-Steamworks-SDK-Agreement` | Operator-supplied under Valve's terms. A preview script grants no distribution rights. |
| Blood dependencies | Respective upstream licenses | The [engine lock](../package.lock) pins revisions and digests. Review the licenses of dependencies included in each consumer build. |
| Authored procedural test fixtures | `CC0-1.0` | Applies to the small generated fixtures in the cook, frame comparison and recipe tests. |
| Title content | Per-asset declaration | Check rights for each work. Group source files by applicable license before import. An accepted expression records the declaration without establishing ownership. |

## Recipe index

### First interactive session

Choose a reviewed revision containing both `floki_title` and `floki_player`. Set `FLOKI_REV` to that revision before running the example. Work outside the engine checkout. Review the generated lock and keep it with the title.

```sh
floki game new starter --floki-rev "$FLOKI_REV"
cd starter
blood pkg lock
blood pkg fetch
floki game check .
floki game plan .
floki game build .
floki game play .
```

At the prompt, enter `1 1` and then `1 -1` on separate lines. The starter moves one position right and back. Enter `quit` to return to the shell. See [scaffold tests](../pkg/cli/game/commands_tests.blood), [compiler tests](../pkg/cli/game/build_tests.blood) and [player tests](../pkg/player/session_tests.blood).

### Replay a recorded session

Continue inside the same workspace. Each command that records ticks writes one self-contained binary file beside `game.build`. Replay checks every tick against the embedded trace. `slice` performs the replay as part of the command.

```sh
floki game run . --ticks 60 --action 0 1 1 --action 15 1 -1
floki game replay . game.run
floki game preview . --level lobby --seed 0 --ticks 60
floki game replay . game.preview
floki game slice . --ticks 60 --action 0 1 1
```

See the [action log tests](../pkg/title/input/actions_tests.blood) and [trace tests](../pkg/title/trace_tests.blood). Preserve the matching build when comparing runs.

### Offline recipes

Supply the named inputs and use new output paths. The Windows example assumes `out` contains the matching `game.exe`. Substitute the actual license for the example declaration.

| Recipe | Command | What to inspect |
| --- | --- | --- |
| [Import](../pkg/cli/game/import_tests.blood) | `floki game import assets licensed --license CC0-1.0` | Per-asset declarations in `asset.ledger`. |
| [Cook](../pkg/cli/game/cook_tests.blood) | `floki game cook assets cooked --codec deflate` | `assets.fpak`, `cook.manifest`, `asset.ledger` and `package.receipt`. Without a declaration expect `license_clear=false`. |
| [Compare frames](../pkg/cli/game/frame_diff_tests.blood) | `floki verify frame-diff ref.png candidate.png --corpus golden.corpus --frame lobby-tick-12 --out diff.png` | Approved reference pin, extent, threshold, `passed` and highlight image. |
| [Package](../pkg/cli/game/package_tests.blood) | `floki game package . out package-win --target windows-x64 --launch game.exe --build-receipt game.build` | `payload/`, `build.receipt`, `bundle.manifest`, `bundle.ledger` and `package.receipt`. |
| [SteamPipe preview](../pkg/cli/game/skill_eval_tests.blood) | `floki game package . out preview-win --target windows-x64 --launch game.exe --build-receipt game.build --app-id 4200002 --depot-id 4200003 --os windows` | Example IDs only. Inspect `steam/` and `steam_upload_handoff`. No upload takes place. |
| [Deck checklist](../pkg/cli/game/deck_audit_tests.blood) | `floki game deck-audit . --stage linux-stage --vdf linux-preview --out deck.audit` | Stage a nonempty `notices.txt`. Inspect each check and `device_validated=false`. |
| [Queue](../pkg/cli/game/jobs_tests.blood) | `floki game job start jobs cook assets queued-cook` | Use the returned handle with `status`, then `run` and `result`, or `cancel` while queued. |
| [Job protocol](../pkg/cli/game/jobs_mcp_tests.blood) | `floki game job mcp` | MCP 2026-07-28 over stdio JSON-RPC. The bridge can queue work, read status and results, or cancel queued work. |

## Recipe maintenance

Keep recipes aligned with the [command help](../pkg/cli/game/commands.blood) and [offline recipe tests](../pkg/cli/game/skill_eval_tests.blood). Record the Floki revision when adapting recipes for a consumer. Use current binary formats and keep migrations separate. Distinguish automated checks, visual approval, device testing and distribution authorization.
