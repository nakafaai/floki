---
name: floki-game
description: Build, run, replay and verify a Pure Blood Floki game with the game CLI. Use for agent sessions, asset cooking, desktop bundles, mobile library targets, SteamPipe previews and offline jobs.
version: 2
---

# Floki game pipeline

Use Blood 0.0.30 and a Floki CLI built from the revision under test. Review the title source and lock before running a build or a player. A title can execute code on the host. Keep authoring in Blood and use the binary `game.plan` emitted by the title. Keep JSON, GLB, glTF and native source files out of the project.

## Start a title outside the engine checkout

Run these commands in a new local directory with `floki` and the matching `blood` on PATH. Use the machine's heavy-command wrapper for builds, checks and tests when configured.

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

To select an engine revision, pass a full lowercase 40-digit Git commit ID to `new` with `--floki-rev`. Keep the generated bridge intact. Edit gameplay in `rules/` and presentation in `playable/`. Build regenerates the plan and records the compiler, source, modules, dependencies, plan and executable in `game.build`. Use `floki game play .` to rebuild and play from the terminal.

## Record and replay

```sh
floki game run . --ticks 60 --action 1 1 1
floki game replay .
floki game slice . --ticks 60 --action 1 1 1
```

Check for exit zero and `converged=true` on replay and slice. Use a fresh recording after changing the plan. To drive the verified executable over standard streams, run `floki game agent .` and validate the protocol 2 greeting, plan digest and bindings. Send one command per line.

```text
frame
step_frame 1 1
step_frame 1 -1
quit
```

The opening frame has no audio. Each step advances one tick and covers 200 stereo frames at 48 kHz. A repeated observation adds no audio. Inspect the action, HUD and PCM digests with `--inspect` on CPU.

On Windows, request device access before using `game view .` with any of these flags.

| Flag | Check |
| --- | --- |
| `--readback` | Read a 640 by 360 D3D11 surface offscreen. |
| `--probe-av` | Check hidden presentation and muted WASAPI submission. A drained endpoint does not prove audible sound or physical display timing. |
| `--audio-preview` | Play up to 100 ms. Each complete group of eight ticks reports the HUD-inclusive canvas command digest. |
| `--window --audio` | Test interactive controls, focus, rendering and sound. Press Esc to exit. |

## Build other targets

Run `floki game build . --target SLUG --opt z` sequentially. The plan must declare the matching slug and profile. Each build has its own receipt. A library still needs an app host, input, display, audio and platform packaging.

| Slug | Artifact | Receipt |
| --- | --- | --- |
| `windows-x64` | `out/game.exe` | `game.build` |
| `linux-x64`, `macos-arm64` | `out/game` | `game.build` |
| `wasm32-wasip1` | `out-wasi/game.wasm` | `game.wasi.build` |
| `android-arm64` | `out-android/libfloki_game.so` | `game.android.build` |
| `ios-arm64` | `out-ios/libfloki_game.a` | `game.ios.build` |
| `ios-sim-arm64` | `out-ios-sim/libfloki_game.a` | `game.ios-sim.build` |

WASI runs the agent protocol over standard streams. Verify browser integration separately. Use the Android NDK for Android and the matching iPhoneOS or iPhoneSimulator SDK on macOS. Call the four native session exports on their creating thread. Copy every complete frame including the first and last. Retry a short buffer with the reported size. Never resend an accepted action.

## Cook assets and distribute a desktop build

Use a fresh destination for each operation. For licensed inputs, pass the verified SPDX expression to `game import SRC_DIR OUT_DIR --license EXPR`. For local cooking use `floki game cook assets cooked --part-files 64`. Keep the returned index digest for authenticated range reads and incremental builds. A cook receipt does not establish asset rights.

After a Windows build, create and verify a local itch.io archive.

```sh
floki game package game.plan out bundle --store itch --launch game.exe --build-receipt game.build
```

Use `--launch game` on Linux and macOS. Check `archive_verified=true`, extract into a clean directory and run the actual executable without a compiler. Compare the output, actions and trace with the original session. The package command leaves `launch_verified=false` and `uploaded=false`.

Steam packaging requires matching app and depot IDs. `floki steam vdf` writes offline previews and reports `payload_bytes_verified_on_disk=false`. A Deck audit checks a staged tree with notices. Verify actual hardware, installation and store distribution separately. Never publish without explicit authorization.

## Run bounded offline jobs

Read `floki game job schema` for current arguments. From one workspace, use `floki game job start jobs cook assets queued-cook`. Use the printed handle for `status`, then choose either `run` or `cancel` while queued. Read terminal output with `result`. On `job.busy`, check the handle status before retrying. Keep paths relative and free of links or parent traversal.

Consult [CLI commands](../../pkg/cli/README.md), [player protocol](../../pkg/player/README.md), [title resources](../../pkg/title/README.md), [frame comparison and device checks](../../docs/game-capability-catalog.md) and [offline evaluation tests](../../pkg/cli/game/skill_eval_tests.blood).
