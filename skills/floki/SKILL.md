---
name: floki
description: 'Build, inspect, edit, export, and audit 3D/2D worlds, 240 Hz simulations, DXR film studies, live companion sessions, and stdio MCP daemons with Floki on Blood 0.0.30. Use when running floki CLI commands, verifying DAG/source/docs gates (`only_blood_sources: true`), driving `floki daemon --stdio` or `--preview`, running `floki export` or `floki steam vdf`, planning or rendering opt-in spindrift/cinder/patina studies, or importing Pure Blood packages via package.lock.'
---

# Floki

Floki runs on Blood 0.0.30 with one deterministic timeline pairing a 240 Hz simulation clock, exact rational frame rates, and 48 kHz stereo audio. Use `./floki` on Unix or `.\floki.exe` on Windows (built with `-o floki.exe`).

## Live discovery and error recovery

Query the CLI itself instead of guessing flags, units, or ranges:

```sh
./floki help
./floki help <topic> --json
./floki session --api ""
```

Valid help topics: `overview`, `physics`, `visibility`, `cloth`, `study`, `session`, `daemon`, `export`, `audit`.

Every JSON error reply (`verify` manifest failures, `SessionReply` rejections, `candidate-plan`/`audit-candidate` failures, and MCP JSON-RPC `error.data`) includes a deterministic `"fix"` field naming the concrete recovery step. Follow `"fix"` directly on failure rather than retrying blindly.

Exit codes: `0` success, `1` validation, check, hardware, or I/O failure, `2` CLI syntax error.

## Offline CPU workflow

Run from the Floki repository root. Keep generated executables, manifests, and audit listings outside Git.

1. Sync dependencies and verify the workspace store before running read-only commands:
   ```sh
   blood pkg fetch
   blood --frozen check
   blood --frozen --read-only-store build floki_cli.main --dev -o floki
   ```
2. Run offline scene inspection and CPU audits (no GPU, network, or external media required):
   ```sh
   blood --frozen --read-only-store test pkg/cli/first_shot_tests.blood --engine native
   ./floki probe builtin:calibration-studio
   ./floki catalog builtin:calibration-studio
   ./floki scout builtin:calibration-studio 0 wide
   ./floki station-audit
   ./floki rain-audit
   ./floki helio <new-output-dir>
   ```
   - `helio` requires a fresh output directory and writes 14 verified files (GLB, USDA, OpenVDB, mixed-precision EXR, PNG, 24-bit WAV) plus `manifest.json`.
   - `verify builtin:calibration-studio` uses the current editorial policy (no tension-cue minimum) and exits `1` on the calibration studio by design because framing fails. It has no `--profile` flag. The command checks authored cues, timing, physics inputs, rooms, poses, and framing.
3. Run workspace governance checks before committing:
   ```sh
   blood --frozen --read-only-store map --deps --limit 100000 --json > map.json
   ./floki check-dag map.json
   git ls-tree -r --full-tree HEAD > tree.txt
   ./floki audit-source tree.txt
   ./floki check-docs <changed-paths.txt>
   blood --frozen --read-only-store lint --json
   ```
   Done when `check-dag` passes all workspace packages, `audit-source` reports `only_blood_sources: true` with `native_source_files: []`, `check-docs` passes, and `lint --json` reports zero errors and zero warnings.

## Agent sessions and stdio MCP server

Floki edits validated ABI 1 worlds in memory without mutating the source JSON file, launching subprocesses, opening sockets, or allocating a GPU.

### One-shot CLI edits with journal recovery

```sh
./floki session --api focal_mm
./floki session builtin:calibration-studio --name lab --state lab.session --rev 0 --op-id mark --snapshot before
./floki session builtin:calibration-studio --name lab --state lab.session --rev 0 --op-id lens --set /parts/0/shots/0/camera/focal_mm=50
./floki session builtin:calibration-studio --name lab --state lab.session --rev 1 --query /parts/0/shots/0/camera/focal_mm
./floki session builtin:calibration-studio --name lab --state lab.session --rev 1 --op-id undo --restore before
```

### Warm stdio MCP server and Live Companion preview

Launch one process per project. Standard output carries newline-delimited JSON-RPC 2.0 responses only (`--stdio`), or a single readiness JSON line followed by a strict `127.0.0.1` HTTP/1.1 + SSE + JSON-RPC 2.0 Live Inspector (`--preview`):

```sh
./floki daemon --stdio builtin:calibration-studio --name lab --read-only
./floki daemon --stdio builtin:calibration-studio --name lab --state lab.session
./floki daemon --preview builtin:calibration-studio --name lab --port 4781 --web-only
```

Only the modern `2026-07-28` MCP profile is served. Send `_meta` carrying `io.modelcontextprotocol/protocolVersion: "2026-07-28"` and `io.modelcontextprotocol/clientCapabilities: {}` on each `server/discover`, `tools/list`, and `tools/call` request. `initialize` handshakes and requests without the metadata are rejected.

Safe mutation protocol:
1. Call `floki_session` first to confirm the bound `session` name, current `revision`, `digest`, saved snapshots, and remaining budgets.
2. Save an immutable baseline checkpoint with `floki_snapshot_save` before editing.
3. Supply `session`, `expectedRev`, and a unique `opId` (`1..=64` ASCII `[A-Za-z0-9_-]`) on every write (`floki_edit`, `floki_script`, `floki_snapshot_save`, `floki_snapshot_restore`, `floki_job_*`).
4. On an uncertain transport drop, reconnect with the same `--state` journal and retry the exact original `opId` and payload; Floki replays the original receipt idempotently.
5. On `"code": "conflict"`, read `data.current` and `data.paths`, inspect live values, and retry with updated `expectedRev` and a fresh `opId`.
6. Use `--read-only` whenever inspection alone is needed; write tools are omitted from `tools/list` and rejected with `"code": "forbidden"`.

See [docs/agent-session.md](../../docs/agent-session.md) for the complete 17-tool catalog, Psychoscript subset, and the package-private planner and shard helpers for in-package tests.

## Opt-in hardware film studies

Three five-second DXR studies (`spindrift`, `cinder`, `patina`) run 150 frames at 30 fps paired with 240,000 stereo samples at 48 kHz from 14 verified CC0 field recordings.

### Offline planning, audio mixing, and verification (any host)

```sh
./floki study spindrift plan
./floki study patina plan 1280 64
./floki study patina catalog
./floki study shaders
./floki study cinder sound <recordings-dir> <new-audio-dir>
./floki study patina verify <optics-dir> <frame-dir> --receipt-sha256 <sha256>
./floki study cinder sequence <optics-dir> <frames-dir> <recordings-dir> <pins-file> --pins-sha256 <sha256>
```

### Opt-in Windows x64 DXR rendering and MOV export

Hardware commands require explicit authorization via `--enable-hardware <adapter-index>` in a fresh disposable process. Verify the target adapter ordinal with `device-probe dxgi --enable-hardware <index>` first, compile and audit the camera and display DXIL shaders into `<optics-dir>`, and write every render or export into a new output directory:

```sh
./floki study print-check <optics-dir> --enable-hardware 0
./floki study spindrift render <optics-dir> <new-frame-dir> 60 960 16 --enable-hardware 0
./floki study cinder render <optics-dir> <new-frame-dir> 66 960 16 --enable-hardware 0
./floki study patina render <optics-dir> <new-frame-dir> 75 960 16 --enable-hardware 0 [--catalog finishes.json]
./floki study cinder export <optics-dir> <frames-dir> <recordings-dir> <pins-file> --pins-sha256 <pins-sha256> <new-movies-dir> --manifest-sha256 <manifest-sha256> --enable-hardware 0
```

See [docs/film-studies.md](../../docs/film-studies.md) for shader compilation, shutter strata, finish catalogs, and delivery checks.

## Cross-repo `package.lock` dogfooding

Downstream Blood repositories (such as `nakafaai/neneksukahati`) import canonical Floki libraries directly via `.Git` dependencies pinned in `package.lock` without pulling in `pkg/cli`, `pkg/desktop`, or native host adapters:

| Package | Path | Capabilities | Purpose | Offline CPU check |
| --- | --- | --- | --- | --- |
| `floki_visibility` | `pkg/visibility` | `caps: []` | Pass 1 DXR 1.1 / SM 5.1 / Metal 3 3D visibility shaders, 4x MSAA rotated grid, Pass 2 `1/z` depth gating, and CPU Moller-Trumbore oracle | `blood --frozen test pkg/visibility` |
| `floki_cloth_xpbd` | `pkg/cloth_xpbd` | `caps: []` | Graph-colored 0-ULP GPU compute cloth XPBD (HLSL wave/scalar + MSL), 960-tick TDR chunking, and bit-exact CPU oracle | `blood --frozen test pkg/cloth_xpbd` |

Keep `pkg/visibility` and `pkg/cloth_xpbd` free of host capabilities (`caps: []`), FFI imports, and internal workspace dependencies beyond pinned `abi`.

## Further reading

- Cinema physics architecture (shipped): [docs/adr/0001-coupled-pure-blood-cinema-architecture.md](../../docs/adr/0001-coupled-pure-blood-cinema-architecture.md)
- Unified game, cinema, and live companion architecture: [docs/adr/0002-unified-game-cinema-companion.md](../../docs/adr/0002-unified-game-cinema-companion.md)
- Measured performance: [docs/benchmarks.md](../../docs/benchmarks.md)
- Current capabilities and gaps: [docs/limits.md](../../docs/limits.md)
- Complete CLI command reference: [pkg/cli/README.md](../../pkg/cli/README.md)
- Pure Blood source boundary and retired adapter archive: [docs/source-boundary.md](../../docs/source-boundary.md)
