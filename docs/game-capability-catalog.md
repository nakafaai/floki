# Game capability and recipe license catalog

Use the [CLI guide](../pkg/cli/README.md#plan-run-replay-and-package-a-game-scaffold) for complete commands and the [title contract](../pkg/title/README.md) for record formats. The examples below assume compatible `floki` and Blood 0.0.30 executables on `PATH` and a trusted consumer workspace.

## Engine and generated starter

Floki engine source and the [starter template](../pkg/cli/game/scaffold.blood) use `MIT OR Apache-2.0`. See the [MIT](../LICENSE-MIT) and [Apache-2.0](../LICENSE-APACHE) licenses. A consumer owns its game rules, content, lockfile and distribution decisions.

| Capability | Implementation | Evidence boundary |
| --- | --- | --- |
| Plan, scene, actions and trace | [Title](../pkg/title/README.md) | Pure data and validation (`caps: []`), canonical `.fmesh` and `.fpcg` admission, anti-JSON/glTF policy. |
| Interactive play and scripted sessions | [Player](../pkg/player/session.blood) and [rules interface](../pkg/player/rules.blood) | Terminal input, unversioned agent stream, `FLKW` binary wire (`S3DC`/`S3DF`), frame descriptions and per-tick state digests. |
| Physical controls and presentation | [Input map](../pkg/player/input_map.blood), [viewer](../pkg/cli/game/view.blood) and [world bridge](../pkg/cli/game/presentation/world_bridge.blood) | Title bindings (keys, pad, raw mouse look, 2D sticks, triggers) and resident 3D catalog lowering. Device checks require an explicit mode. |
| Native 6-export session ABI | [Bridge](../pkg/cli/game/native/bridge.blood) and [playback](../pkg/player/playback.blood) | `floki_game_open`, `bindings`, `catalog`, `step`, `frame`, `close` on the creating thread. Building a library does not test the app host. |
| FrameGraph IR and cross-OS presenters | [FrameGraph](../pkg/pass/README.md), [`GpuWorld`](../pkg/gpu/world/types.blood), [D3D12](../pkg/gpu/dx/present/presenter.blood), [Metal 3](../pkg/gpu/apple/present/presenter.blood), [Vulkan 1.4](../pkg/gpu/vk/present/presenter.blood) | Canonical 8-pass interactive graph, 25+7 `VisPixel`, 0 B steady-state static uploads. Live hardware runs require opt-in flags. |
| Check, plan and build | [Project source](../pkg/cli/game/source.blood) and [compiler selection](../pkg/cli/game/compiler.blood) | Trusted workspace execution. The build pins the compiler image, version output and artifact separately. |
| Asset import and cook | [Cookers](../pkg/cli/game/cook.blood) and [archive writer](../pkg/cli/game/import_cmd.blood) | Local validation (`.fmesh`, `.ktx2`, `.wav`, `.exr`, `.png`), compression, per-asset decisions and `.fpak` readback. |
| Desktop, standalone and web bundles | [Packager](../pkg/cli/game/package_cmd.blood), [standalone launcher](../pkg/cli/game/distribution/launcher/host.blood) and [web packager](../pkg/cli/game/web_package.blood) | File format and SHA-256 checks across `local`, `itch`, `steam` and `web-itch.zip`. No launch, upload or store approval. |
| Offline Deck audit | [Audit](../pkg/cli/game/deck_audit.blood) and [host](../pkg/host/README.md) | Generic host fixture and staged file policy. Device validation remains separate. |
| Golden frame comparison | [Frame verifier](../pkg/cli/game/frame_diff.blood) | Compares supplied PNGs. Approval belongs to an external reviewer. |
| Bounded jobs | [Queue policy](../pkg/cli/game/job_policy.blood) and [job CLI](../pkg/cli/game/jobs_cmd.blood) | Only `game job run` executes a queued operation. |

## External components and asset rights

| Component | License or contract | Distribution boundary |
| --- | --- | --- |
| Steamworks runtime | `LicenseRef-Valve-Steamworks-SDK-Agreement` | Operator-supplied under Valve's terms. A preview script grants no distribution rights. |
| Blood dependencies | Respective upstream licenses | The [engine lock](../package.lock) pins revisions and digests. Review the licenses of dependencies included in each consumer build. |
| Authored procedural test fixtures | `CC0-1.0` | Applies to the small generated fixtures in the cook, frame comparison and recipe tests. |
| Title content | Per-asset declaration | Check rights for each work. Group source files by applicable license before import. An accepted expression records the declaration without establishing ownership. |

## Recipe index

### First interactive session

Set `FLOKI_REV` to the full lowercase commit ID of a reviewed Floki revision matching the CLI. Start outside the engine checkout. Put the native Blood 0.0.30 executable in an absolute directory on `PATH`. Floki resolves installer links and runs the selected compiler with `BLOOD_TOOLCHAIN=local`. Review the generated lock and keep it with the title.

```sh
floki game new starter --floki-rev "$FLOKI_REV"
cd starter
blood pkg lock
blood pkg fetch
blood --frozen test rules playable bridge
floki game check .
floki game plan .
floki game play .
```

At the prompt, enter `1 1` and then `1 -1` on separate lines. The starter moves one cell right and back. Enter `quit` to return to the shell. Plain `play` rebuilds before starting the terminal session. To build without playing, use `floki game build .`.

Inspect the [`floki.game.build.v3` receipt](../pkg/cli/game/build_receipt.blood) in `game.build`. Compare `compiler_sha256` and `compiler_bytes` with the selected compiler file. The separate `compiler_version_sha256` covers the output of `blood version` including LF. Keep the receipt with the matching desktop executable. See the [compiler tests](../pkg/cli/game/compiler_tests.blood) and [publication tests](../pkg/cli/game/build_tests.blood).

### Change a wall and inspect the controls

In `rules/src/level.blood`, change the wall cell in `LOBBY` from 11 to 4. The same cell determines the drawing, collision boundary and world identity. Rebuild and start the [agent](../pkg/player/agent.blood).

```sh
floki game build .
floki game agent . --level lobby --seed 0
```

Check the unversioned `ready level_index=0 seed=0 ...` line for `plan_sha256` and `bindings_hex`. Send `frame` once, then `step_frame 1 1` four times on separate lines. The player reaches cell 3 on the third tick and stays there on the fourth. Send `observe` to read the state and `quit` to finish. Record fresh input after changing the world.

To remap the window controls, edit `Session.bindings` in `playable/session.blood` and rebuild. The starter uses the left and right arrows, A and D, the left and right mouse buttons, the D-pad and the horizontal left stick. Each press sends action 1 with value `-1` or `1`. Escape closes the window. The [mapping tests](../pkg/player/input_map_tests.blood) cover taps, held actions, raw mouse look, analog sticks/triggers, conflicts and reconnects.

### Inspect frames and audio

`floki game view . --inspect` runs the existing desktop build without opening a device. It reports the initial state, then samples right and left arrow taps through the title's bindings. Tick zero has a picture and no audio. Subsequent ticks each cover 200 stereo frames at 48 kHz. A silent title can report zero active words for the entire session.

On Windows, choose a device mode for the check you need.

| Command | What it measures or opens |
| --- | --- |
| `floki game view . --readback` | Offscreen pixel readback and RGBA digest at 640 by 360. |
| `floki game view . --audio-preview` | Up to 100 ms of title audio on the local WASAPI endpoint. |
| `floki game view . --probe-av` | Hidden presentation, muted audio, pixel and PCM digests, title sample progress and endpoint drain. |
| `floki game view . --window --audio` | Interactive display and audio using the verified build. |

Use `floki game play . --window --audio` or `floki game play . --probe-av` to rebuild first. The [timeline](../pkg/cli/game/timing/timeline.blood) distinguishes title samples from endpoint lead silence. A muted probe cannot establish audible synchronization.

### Build a portable player or a native library

Use `floki game build . --target wasm32-wasip1 --opt z` to produce `out-wasi/game.wasm` and `game.wasi.build`. The WASI entry (`portable.main`) speaks canonical CRC32C-checked `FLKW` binary framing (`MSG_READY`, `CMD_CATALOG_SYNC`, `CMD_PRESENT`, `CMD_STEP_AND_PRESENT`, `CMD_QUIT`) over standard streams. To produce a deterministic itch.io HTML5 + WASI Preview 1 + WebGPU + WebAudio archive, run `floki game web-bundle . web-out` ([`web_package.blood`](../pkg/cli/game/web_package.blood)).

For an ARM64 app, build with `--target android-arm64` and the Android NDK or use macOS with `--target ios-arm64` for the iPhoneOS SDK and `--target ios-sim-arm64` for the iPhoneSimulator SDK. The [build recipes](../pkg/cli/game/build.blood) produce `out-android/libfloki_game.so`, `out-ios/libfloki_game.a` or `out-ios-sim/libfloki_game.a` with separate receipts. Keep the generated `bridge/` files unchanged. Use the 6-export [native session](../pkg/player/README.md#embed-a-native-session) (`floki_game_open`, `floki_game_bindings`, `floki_game_catalog`, `floki_game_step`, `floki_game_frame`, `floki_game_close`) on its creating thread: poll `floki_game_catalog` when `since_rev` lags, copy the complete `FLKW` frame before calling `floki_game_step` (`1..=16` ticks per batch), retry short buffers using the returned length, and close the token when finished.

### Replay a recorded session

Continue inside the same workspace with the desktop build. Each recording command below writes one self-contained binary file beside `game.build`. Replay checks every tick against the embedded trace. `slice` performs the replay as part of the command.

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
| [Cook](../pkg/cli/game/cook_tests.blood) | `floki game cook assets cooked --codec deflate` | Check `assets.fpak`, `cook.manifest`, `asset.ledger` and `package.receipt` in each output part or the single output directory. Without a declaration expect `license_clear=false` in a single-package report. |
| [Split a collection](../pkg/cli/game/parts.blood) | `floki game cook assets tiles --part-files 64` | Keep `assets.index` and the reported `index_sha256`. Set `INDEX_SHA256` to that value for the next command. |
| [Read an asset range](../pkg/cli/game/parts_tests.blood) | `floki game read-asset tiles "$INDEX_SHA256" tile.png 0 8 tile-header.bin` | Supply `assets/tile.png` before cooking. Verify the first eight bytes and output SHA-256. |
| [Compare frames](../pkg/cli/game/frame_diff_tests.blood) | `floki verify frame-diff ref.png candidate.png --corpus golden.corpus --frame lobby-tick-12 --out diff.png` | Approved reference pin, extent, threshold, `passed` and highlight image. |
| [Package](../pkg/cli/game/package_tests.blood) | `floki game package . out package-win --target windows-x64 --launch game.exe --build-receipt game.build` | Check current sources and staged executable against receipt (pass `--runtime floki-runtime.exe` for a standalone bundle). Inspect `payload/`, `build.receipt`, `bundle.manifest`, `bundle.ledger` and `package.receipt`. |
| [itch.io ZIP](../pkg/cli/game/archive.blood) | `floki game package . out itch-win --launch game.exe --build-receipt game.build --store itch` | Verify `game.zip` and its digest against the local report. |
| [Web bundle](../pkg/cli/game/web_package_tests.blood) | `floki game web-bundle . web-out --width 1280 --height 720` | Verify `web-itch.zip` (`index.html`, `game.wasm`, `present.wgsl`, `web.manifest`) and SHA-256 pins on reopen. |
| [SteamPipe preview](../pkg/cli/game/skill_eval_tests.blood) | `floki game package . out preview-win --target windows-x64 --launch game.exe --build-receipt game.build --store steam --app-id 4200002 --depot-id 4200003 --os windows` | Example IDs only. Inspect `steam/` and `steam_upload_handoff`. No upload takes place. |
| [Deck checklist](../pkg/cli/game/deck_audit_tests.blood) | `floki game deck-audit . --stage linux-stage --vdf linux-preview --out deck.audit` | Stage a nonempty `notices.txt`. Inspect each check and `device_validated=false`. |

### Queue an offline operation

Run `floki game job schema` to inspect allowed operations, arguments, state transitions and output limits. The [queue](../pkg/cli/game/jobs_tests.blood) accepts workspace-relative paths with forward slashes. Use the handle returned by `start` in place of the example below.

```sh
floki game job start jobs cook assets queued-cook
floki game job status jobs job-000001
floki game job run jobs job-000001
floki game job result jobs job-000001
```

To cancel before execution, use `floki game job cancel jobs job-000001`. Jobs run in the CLI process. The queue has no MCP endpoint.

## Recipe maintenance

Keep recipes aligned with the [command help](../pkg/cli/game/commands.blood) and [offline recipe tests](../pkg/cli/game/skill_eval_tests.blood). Record the Floki revision when adapting recipes for a consumer. Use current binary formats and keep migrations separate. Distinguish automated checks, visual approval, device testing and distribution authorization.
