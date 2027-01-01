---
name: floki-game
description: Build, run, replay, cook, package, audit, and visually verify a Pure Blood Floki game title using the show-neutral title contract and `floki game` CLI. Use when creating a game starter workspace, validating or running a `game.plan.json`, importing/cooking GLB/KTX2/WAV/EXR assets, packaging a title bundle with SteamPipe preview handoff, auditing a Linux/Steam Deck stage offline, checking golden frames with `floki verify frame-diff`, or managing bounded game jobs for agent workflows.
version: 2
---

# Floki game pipeline

Version 2 skill for Blood 0.0.30 and the `floki game` CLI. Every command writes machine-readable JSON to stdout and diagnostics to stderr. Exit `0` is success, `1` is findings or failure, and `2` is usage error. No game command spawns a compiler, uploads to Steam, or opens a GPU window unless the host entry explicitly does so.

## Recipes

### First shot: create, validate, plan, build, preview, run, replay

```sh
./floki game new starter --floki-rev main
./floki game check starter
./floki game plan starter
./floki game build starter --out out
./floki game preview starter --level lobby --ticks 240 --seed 0
./floki game run starter --level lobby --ticks 240 --seed 0
./floki game replay starter starter/game.run.json
```

- `new` writes `game.plan.json`, `workspace.blood`, `game/package.blood` pinned to the requested Floki revision, `game/main.blood`, `inputs/smoke.json`, `README.md`, and `AGENTS.md`.
- `check` and `plan` validate through `floki_title.TitleSpec` and report the canonical plan digest, tick and audio totals, and typed issues.
- `build` accepts a game directory or plan path and writes a staged `game.build.json` recipe. Use a safe relative `--out` path; absolute paths or paths containing colon/space are rejected.
- `preview` and `run` step the real deterministic CPU `floki_game.GameSession` and emit `RunReceipt` artifacts; `replay` proves bit-exact convergence from the recorded `InputReplayLog`.
- Done when every command exits `0`, `game.run.json` validates, and `replay` reports `"converged":true`.

### Import and cook assets

```sh
./floki game import SOURCE_DIR COOKED_DIR --license CC0-1.0
./floki game cook SOURCE_DIR COOKED_DIR
```

- Supported sources: `.glb`, `.ktx2`, `.wav`, `.exr`, and `.png` (see `pkg/cli/game/cook.blood` for the exact cook contract and output layout).
- KTX2 RGBA8 levels are block-compressed on CPU to BC7, BC5, or BC3 (`--bc-route auto|bc7|bc5|bc3`); existing BC7/BC5/BC3 blocks are preserved, and BasisLz/UASTC stay in their GPU-transcoded container. Lossy block compression records a `bc.quantization` loss in the asset receipt.
- `import` requires an explicit SPDX license expression and emits per-asset receipts plus an asset ledger; missing or malformed licenses fail closed.
- Cooked output is read back and verified through the `.fpak` index; tampering or missing inputs must fail. Runtime loading supports cooperative incremental verification through `TitlePakLoader` (`begin`, budgeted `step`, `finish`). Never treat a cook receipt as GPU texture upload proof.

### Verify golden frames

```sh
./floki verify frame-diff reference.png candidate.png --threshold 0.01 --out diff.png
./floki verify frame-diff reference.png candidate.png --corpus golden.json --frame lobby-tick-12 --out diff.png
```

- Identical frames exit `0`; perceptual regressions exit `1` and write a highlight diff PNG when `--out` is given.
- With `--corpus` and `--frame`, the reference PNG SHA-256 and extent must match the golden capture spec and an external reviewer approval pin; the verifier never approves frames itself.
- Golden approval is separate from rendering: visual approval belongs to Astra or the owner.

### Package and SteamPipe preview

```sh
./floki game package starter STAGE_DIR PACKAGE_DIR --target windows-x64
./floki game package starter STAGE_DIR PACKAGE_DIR --target windows-x64 --app-id 4200002 --depot-id 4200003 --os windows
```

- `package` copies payload files with readback SHA-256, writes canonical manifest, ledger, and receipt artifacts verified by `floki_title.verify_bundle`, and optionally writes preview-only SteamPipe VDFs plus `steam_upload_handoff.json`.
- The engine never uploads and never runs `steamcmd`; upload stays with the owner/operator.

### Offline Deck/Proton audit

```sh
./floki game deck-audit starter --stage STAGE_DIR --vdf VDF_PREVIEW_DIR --out deck.audit.json
```

- Runs 1280x800 HUD bounds, controller-only starter completion, Linux SteamPipe preview VDF, staged notices/runtime library policy, and save round-trip checks.
- The report always carries `"device_validated":false`; real Steam Deck/Proton and Steam client validation remains with Astra/owner.

### Bounded agent jobs

```sh
./floki game job schema
./floki game job start JOBS_DIR check starter
./floki game job status JOBS_DIR job-000001
./floki game job run JOBS_DIR job-000001
./floki game job result JOBS_DIR job-000001
./floki game job cancel JOBS_DIR job-000001
```

- Job kinds are limited to the fixed game/verify command whitelist. Arguments and output are bounded; output is UTF-8 boundary truncated and persisted in canonical JSON records.
- `start` creates a queued handle; `run` executes one queued job in-process (no shell, compiler, or network); `status` and `result` poll bounded records; `cancel` only transitions a queued job.
- `floki game job mcp` serves modern-only MCP 2026-07-28 stdio JSON-RPC with tools `job.start`, `job.status`, `job.cancel`, and `job.result`; it never auto-runs jobs, rejects legacy handshakes, and bounds arguments and output.
- Threat model: arguments are JSON data and never interpolated into commands, traversal is rejected, terminal records are immutable, and the game job MCP bridge is isolated from the existing world-session MCP daemon.

### Debug a failure

1. Read stderr for the human diagnostic and stdout JSON for typed fields (`issues`, `error`, `passed`, `ok`).
2. For plan failures, run `floki game check PLAN.json` and inspect `issues[].kind` and `issues[].index`.
3. For replay failures, verify `game.run.json` matches the plan digest and `game.input.json` has one frame per tick.
4. For package failures, inspect `package.receipt.json` and rerun with a fresh output directory; existing outputs are rejected.
5. For visual regressions, keep the diff PNG and check the golden corpus approval pin; never self-approve a visual change.

## Current-schema policy

Every runtime contract accepts only the explicit current schema. `game.plan.json`, `GameInputLog`, run and replay receipts, host settings, `TitleSave` outer and payload envelopes, scene documents, asset manifests, and golden corpora reject missing, older, or newer `schema` values. Do not add backward-compatibility readers or automatic fallbacks; any migration must be a separate explicit offline tool.

## Eval suite

The versioned eval suite is `pkg/cli/game/skill_eval_tests.blood`. Run it with:

```sh
blood --frozen test pkg/cli/game/skill_eval_tests.blood --engine native
```

It exercises the recipes above end-to-end against isolated memory filesystems and asserts the documented exit codes and JSON fields.
