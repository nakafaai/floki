---
name: floki-game
description: Build, run, replay and verify a Pure Blood Floki game with the game CLI. Use for agent sessions, FLKW wire, 6-export native libraries, asset cooking, desktop/web bundles, SteamPipe previews and offline jobs.
version: 2
---

# Floki game pipeline

Use Blood 0.0.30 and a matching Floki CLI. Review title source and `package.lock` before running a build or player; titles can execute host code. Keep authoring in Pure Blood with binary `game.plan` and canonical binary assets (`.fmesh`, `.fpcg`, `.ktx2`, `.wav`, `.exr`, `.png`, `.fpak`); keep JSON, GLB, glTF and native sources out of the project.

## Start a title outside the engine checkout

Run in a fresh local directory with `floki` and `blood` on `PATH` (use the host's heavy-command wrapper when configured):

```sh
floki game new starter
cd starter
blood pkg lock
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store test rules playable bridge
floki game check .
floki game build .
floki game view . --inspect
```

Pass `--floki-rev <40-hex-commit>` to `new` to pin a revision. Keep generated `bridge/` files unchanged. Edit gameplay in `rules/` and presentation in `playable/`. `game build` regenerates `game.plan` and writes `game.build` (compiler image, version output, source, modules, lock, plan and artifact pins). Use `floki game play .` to rebuild and play in the terminal.

## Record, replay and drive sessions

```sh
floki game run . --ticks 60 --action 0 1 1
floki game replay .
floki game slice . --ticks 60 --action 0 1 1
```

Require exit zero and `converged=true` on `replay` and `slice`. Re-record after `game.plan` changes.

- **Desktop agent (`floki game agent .`):** Expect unversioned `ready level_index=I seed=S tick_limit=T plan_sha256=HASH bindings_hex=HEX`, then send one line command at a time (`frame`, `observe`, `step_frame 1 1`, `step 1 -1`, `list`, `find ID`, `quit`, `cancel`). Tick zero has no audio; each 240 Hz tick spans 200 stereo frames at 48 kHz.
- **Resident 3D worlds and `FLKW` wire:** Return `S3DC` asset deltas from `Rules.catalog_delta(state, since_rev)` only on load or revision bump (0 B steady-state static upload) and set `Frame.scene` to `.Some(scene)` for `S3DF` frame deltas (Reverse-Z camera, 64 lights / 8 shadow casters, 5 `LookBin`s). Portable WASI (`floki_player.serve`) and the CLI client (`pkg/cli/game/transport/wire.blood`) speak CRC32C-checked `FLKW` framing (`MSG_READY`, `CMD_CATALOG_SYNC`, `CMD_PRESENT`, `CMD_STEP_AND_PRESENT` for `1..=16` ticks, `CMD_QUIT`).
- **Presenters and device modes:** Interactive rendering lowers through the [FrameGraph IR](../../pkg/pass/README.md) (`pkg/pass/framegraph/`), `GpuWorld` (`pkg/gpu/world/`), 25+7 `VisPixel` (`pkg/gpu/visbuf/`), and cross-OS presenters: Windows D3D12 (`DxWorldPresenter`, `pkg/gpu/dx/present/`), macOS Metal 3 TBDR (`AppleWorldPresenter`, `pkg/gpu/apple/present/`), and Linux Vulkan 1.4 (`VkWorldPresenter`, `pkg/gpu/vk/present/`). On Windows, get device approval before running `game view .` with `--readback`, `--probe-av`, `--audio-preview`, or `--window --audio` (Esc exits); use `--inspect` on CPU.

## Build portable and native targets

Run `floki game build . --target SLUG --opt z` sequentially (each build regenerates `game.plan`). The plan must declare the matching slug and profile.

| Slug | Artifact | Receipt |
| --- | --- | --- |
| `windows-x64` | `out/game.exe` | `game.build` |
| `linux-x64`, `macos-arm64` | `out/game` | `game.build` |
| `wasm32-wasip1` | `out-wasi/game.wasm` | `game.wasi.build` |
| `android-arm64` | `out-android/libfloki_game.so` | `game.android.build` |
| `ios-arm64` | `out-ios/libfloki_game.a` | `game.ios.build` |
| `ios-sim-arm64` | `out-ios-sim/libfloki_game.a` | `game.ios-sim.build` |

WASI compiles `portable.main` (`FLKW` binary stdio); package for itch.io HTML5/WebGPU with `floki game web-bundle . web-out` (`web-itch.zip`). Android (NDK) and iOS (iPhoneOS/iPhoneSimulator SDK) libraries expose the **6-export C-ABI** ([`bridge.blood`](../../pkg/cli/game/native/bridge.blood)) on the creating thread:

`floki_game_open`, `floki_game_bindings` (raw 14-byte LE controls), `floki_game_catalog` (`FLKW` `S3DC` delta, `0` if unchanged), `floki_game_step` (`1..=16` batched ticks + raw mouse look, ONE `present` call), `floki_game_frame` (`FLKW` `MSG_FRAME`), `floki_game_close`.

Copy every complete frame (including tick 0 and the final tick) before stepping. Retry short buffers with the returned byte count; never resend an accepted step.

## Cook assets, package and run offline jobs

Use a fresh output directory per run. Import with `floki game import SRC OUT --license SPDX-EXPR`, or cook with `floki game cook assets cooked --part-files 64` (keep `index_sha256` for `read-asset` range reads and incremental reuse). Receipts do not establish asset rights.

```sh
floki game package . out bundle --store itch --launch game.exe --build-receipt game.build
```

Use `--launch game` on Linux/macOS and optional `--runtime PATH` for a self-contained standalone desktop bundle. Check `archive_verified=true` (`launch_verified=false`, `uploaded=false`), then extract and test the binary without a compiler. `floki steam vdf` writes offline previews (`payload_bytes_verified_on_disk=false`), and `floki game deck-audit` validates a staged tree with `notices.txt` offline. Never publish without authorization.

For bounded offline jobs: `floki game job schema`, `start`, `status`, `run` (or `cancel` while queued), `result`. Keep paths relative without links or traversal.

See [CLI commands](../../pkg/cli/README.md), [player ABI](../../pkg/player/README.md), [title contract](../../pkg/title/README.md), [capability catalog](../../docs/game-capability-catalog.md) and [eval tests](../../pkg/cli/game/skill_eval_tests.blood).
