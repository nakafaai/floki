---
name: floki
description: 'Build, inspect, edit, export, render, and audit Pure Blood 0.0.30 scenes, 240 Hz sims, Blood films, editorial/color checks, dual-route proofs, DXR studies, Live Companion sessions, and stdio MCP daemons. Use for floki CLI commands, workspace DAG/arch/source/standards/docs gates, `floki daemon --stdio|--preview`, `floki film|edit|color|proof|study|export|steam`, or `package.lock` imports.'
---

# Floki

Floki runs on Blood 0.0.30 on one deterministic timeline: 240 Hz ticks, exact rational frame rates, and 48 kHz stereo audio. Use `./floki` on Unix or `.\floki.exe` on Windows (`-o floki.exe`). For game titles (`floki game`, cook, package, offline jobs), use [skills/floki-game/SKILL.md](../floki-game/SKILL.md).

## Discovery and error recovery

Query the CLI rather than guessing flags, units, or ranges:

```sh
./floki help
./floki help <topic> --json
./floki session --api ""
```

Valid help topics: `overview`, `proof`, `physics`, `visibility`, `cloth`, `study`, `session`, `daemon`, `export`, `audit`.

JSON error replies (`verify`, `SessionReply`, `candidate-plan`/`audit-candidate`, `film`, and MCP `error.data`) return a deterministic `"fix"` string; follow it directly. Exit codes: `0` ok, `1` check/hardware/I/O failure, `2` CLI syntax error.

## Offline build, audits, and workspace gates

Run from the Floki root and keep generated binaries and reports outside Git.

```sh
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store build floki_cli.main --dev -o floki
./floki probe builtin:calibration-studio
./floki catalog builtin:calibration-studio
./floki scout builtin:calibration-studio 0 wide
./floki plan --example gate.html
./floki station-audit
./floki rain-audit
./floki helio <new-output-dir>
```

`helio` requires a fresh directory (14 files: GLB, USDA, OpenVDB, EXR, PNG, 24-bit WAV + `manifest.json`). `verify builtin:calibration-studio` runs the current policy (no `--profile` flag) and exits `1` by design because framing fails.

Workspace governance gates (matches `.github/workflows/full.yml`):

```sh
blood --frozen --read-only-store map --deps --limit 100000 --json > map.json
./floki check-dag map.json
./floki check-arch
git ls-tree -r --full-tree HEAD > tree.txt
./floki audit-source tree.txt
./floki check-standards tree.txt [previous.blood]
./floki check-docs <changed-paths.txt>
blood --frozen --read-only-store lint --json
```

Done when `check-dag` passes (50 packages, 227 grants), `check-arch` reports `ok: true` against [ARCHITECTURE.md](../../ARCHITECTURE.md), `audit-source` reports `only_blood_sources: true` and `native_source_files: []`, `check-standards` passes (pass `git show BASE:pkg/cli/standards/limits.blood > previous.blood` against a base), `check-docs` passes, and `lint --json` reports `count: 0`.

## Film, editorial, color, and proof workflows

- **Blood films (`floki film`):** `show` stays `caps: []` with zero FFI; `floki_film_host` runs Windows DXR/NVENC and Apple Silicon Metal 3/VideoToolbox (`--sdk-dir .` on current `main` overrides the pre-platform default pin).
  ```sh
  ./floki film new <dir>
  ./floki film check <dir> [--sdk-dir .]
  ./floki film build <dir> [--sdk-dir .]
  ./floki film --lint <dir>
  ./floki film verify|render|deliver|serve|watch <dir> [options]
  ./floki film remux INPUT --input-sha256 SHA256 --out OUT.mp4 [--codec auto|h264|hevc]
  ```
- **Editorial (`floki edit`, CPU-only):** `./floki edit inspect|roundtrip EDITLIST.json`, `./floki edit check EDITLIST.json [--reel REEL.json]`, `./floki edit frame EDITLIST.json --frame N [--reel REEL.json]`, `./floki edit benchmark`.
- **Color (`floki color`, CPU-only):** `./floki color views`, `./floki color inspect`, `./floki color config-check FILE`, `./floki color lut-check FILE [--format cube|spi1d]`, `./floki color bake OUT.cube --space acescg --view agx [--size 17]`.
- **Dual-route proofs (`floki proof`, CPU-only):** Primary/alternate deterministic replay across `fps-horror`, `action-rpg`, `metroidvania`, `rts-city`, `vehicle-flight-marine`, `online-coop`, and `cinema`:
  ```sh
  ./floki proof run fps-horror --seed 4197 --out <new-dir>
  ./floki proof replay <dir> --plan-sha256 <sha256>
  ```

## Agent sessions, stdio MCP, and Live Companion

Sessions edit validated ABI 1 worlds in memory without mutating source files, spawning processes, opening sockets (`--stdio`), or allocating a GPU.

```sh
./floki session builtin:calibration-studio --name lab --state lab.session --rev 0 --op-id mark --snapshot before
./floki session builtin:calibration-studio --name lab --state lab.session --rev 0 --op-id lens --set /parts/0/shots/0/camera/focal_mm=50
./floki session builtin:calibration-studio --name lab --state lab.session --rev 1 --op-id undo --restore before
./floki daemon --stdio builtin:calibration-studio --name lab [--read-only | --state lab.session]
./floki daemon --preview builtin:calibration-studio --name lab --port 4781 --web-only
```

- **MCP `2026-07-28` only:** Send `_meta: {"io.modelcontextprotocol/protocolVersion": "2026-07-28", "io.modelcontextprotocol/clientCapabilities": {}}` on every `server/discover`, `tools/list`, and `tools/call` (`initialize` is rejected).
- **24 tools/methods:** **17 `floki_*` tools** (`floki_session`, `floki_api`, `floki_catalog`, `floki_query`, `floki_plan`, `floki_edit`, `floki_script`, `floki_inspect`, `floki_clearance`, `floki_measure`, `floki_qa`, `floki_snapshot_save`, `floki_snapshot_restore`, `floki_job_start`, `floki_job_status`, `floki_job_step`, `floki_job_cancel`) plus **7 viewport methods** (`session.describe`, `scene.diff`, `feedback.since`, `feedback.get`, `replay.receipt`, `evidence.get`, and writable `scene.edit`). `--read-only` omits mutating tools and `scene.edit`.
- **Safe writes:** Query `floki_session` (or `session.describe`), save a baseline via `floki_snapshot_save`, send `session`, `expectedRev`, and unique `opId` (`1..=64` `[A-Za-z0-9_-]`) on writes, retry uncertain drops with the exact original `opId`/payload, and rebase on `"code": "conflict"`. See [docs/agent-session.md](../../docs/agent-session.md#viewport-methods).

## Opt-in hardware film studies

Three 5-second DXR studies (`spindrift`, `cinder`, `patina`, 150 frames @ 30 fps + 240,000 stereo pairs @ 48 kHz) require explicit `--enable-hardware <index>` on Windows x64:

```sh
./floki study spindrift plan && ./floki study patina catalog && ./floki study shaders
./floki study cinder sound <recordings-dir> <new-audio-dir>
./floki study print-check <optics-dir> --enable-hardware 0
./floki study spindrift render <optics-dir> <new-frame-dir> 60 960 16 --enable-hardware 0
./floki study cinder export <optics-dir> <frames-dir> <recordings-dir> <pins-file> --pins-sha256 <sha256> <new-movies-dir> --manifest-sha256 <sha256> --enable-hardware 0
```

See [docs/film-studies.md](../../docs/film-studies.md) for shader compilation, shutter strata, and delivery checks.

## SOTA Hybrid Audio and Multimodal QA

- **SOTA Hybrid Audio:** Pair verified field recordings, recorded Foley, and original acoustic music with audited AI studio audio generation (Google Flow Music Lyria 4, Astra 6.3 `audiogen`, ElevenLabs). Strictly ban code-synthesized oscillators/beeps and unverified audio. Keep `CREDITS.md` provenance and SHA-256 pins for every input recording and stem, master at 48 kHz stereo with BS.1770 / EBU R128 loudness and clipping checks, and keep private `.dat` continuation files (such as `ambience.dat` or `sound.dat.gz`) out of Git and asset directories (`floki_title` and `floki game import` reject them fail-closed).
- **Capability-First Native Multimodal QA:** Review rendered frames, MP4 deliverables, and decoded audio natively with whichever capable model fits the availability and modality (zero rigid model lockout):
  - **Astra 6.3 (`gpt-6.3-astra`):** `video_understanding` up to 60 fps and 1:1 `view_image`; pair with a 48 kHz stereo `.wav` mastering/clipping check to compensate for its 24 kHz mono audio downsample.
  - **Neon XHigh (`gemini-4-neon`):** local `read_file` with `VideoOptions` up to 24 fps and `AudioOptions` up to 30 min, including `.flac` and offline-only clips.

## Cross-repo `package.lock` dogfooding

Downstream repos (such as `nakafaai/neneksukahati`) pin `caps: []`, zero-FFI libraries (`pkg/visibility` via `blood --frozen test pkg/visibility` and `pkg/cloth_xpbd` via `blood --frozen test pkg/cloth_xpbd`) in `package.lock` without pulling in host adapters. Keep both free of host caps, FFI, and workspace deps beyond pinned `abi`.

## Further reading

- Topology and capability matrix: [ARCHITECTURE.md](../../ARCHITECTURE.md)
- Game title skill: [skills/floki-game/SKILL.md](../floki-game/SKILL.md)
- ADRs: [0001 Cinema](../../docs/adr/0001-coupled-pure-blood-cinema-architecture.md) · [0002 Unified DAG](../../docs/adr/0002-unified-game-cinema-companion.md) · [0003 Companion](../../docs/adr/0003-live-companion-viewport.md) · [0008 Film boundary](../../docs/adr/0008-film-runtime-show-boundary.md)
- Benchmarks, limits, CLI, source boundary: [docs/benchmarks.md](../../docs/benchmarks.md) · [docs/limits.md](../../docs/limits.md) · [pkg/cli/README.md](../../pkg/cli/README.md) · [docs/source-boundary.md](../../docs/source-boundary.md)
