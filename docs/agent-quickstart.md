# Your first Floki session

Start with the [prompt in Get started](../README.md#start-with-a-coding-agent) in Codex, Claude Code, OpenCode or Antigravity. Your agent can run these commands from a terminal with Git. The room, the orbital station and the fluid trial are separate examples. Run them in order so that each result answers one question.

## 1. Can the workspace build?

Install [Blood 0.0.30](https://github.com/anomalyco/blood/releases/tag/v0.0.30) and the standard library from the same release. Check the version before fetching the locked dependencies. If the repository is already open, start with `git rev-parse HEAD` in its root.

```sh
blood --json version
git clone https://github.com/nakafaai/floki.git
cd floki
git rev-parse HEAD
blood pkg fetch
blood --frozen check
```

Keep the commit and the toolchain version with your results. If the frozen check fails, resolve that error before continuing. Repeat it after editing source.

## 2. What is in the room?

Build the local [command line tool](../pkg/cli/README.md). On Windows, change the output to `-o floki.exe` and invoke `.\floki.exe` in place of `./floki`.

```sh
blood --frozen --read-only-store build floki_cli.main --dev -o floki
./floki probe builtin:calibration-studio
./floki catalog builtin:calibration-studio
./floki scout builtin:calibration-studio 0 wide
```

The built-in [calibration studio](../pkg/graph/manifest.blood) includes a gauge block and a recipe for placing additional props. Compare the catalog with the next step to see the instantiated set.

## 3. Can the agent inspect that same scene?

Use a temporary standard input and output connection. Set the working directory to the repository root, the executable to the absolute path of the CLI you just built and the arguments to `["daemon", "--stdio", "builtin:calibration-studio", "--name", "lab", "--read-only"]`. A terminal agent can also keep this command open and exchange one JSON object per line.

```sh
./floki daemon --stdio builtin:calibration-studio --name lab --read-only
```

Send each line below to that process and read the matching reply before sending the next. The [session guide](agent-session.md#keep-a-session-warm) covers the required modern 2026-07-28 per-request metadata.

```jsonl
{"jsonrpc":"2.0","id":1,"method":"server/discover","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{}}}}
{"jsonrpc":"2.0","id":2,"method":"tools/list","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{}}}}
{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{}},"name":"floki_session","arguments":{}}}
{"jsonrpc":"2.0","id":4,"method":"tools/call","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{}},"name":"floki_catalog","arguments":{"session":"lab","expectedRev":0}}}
{"jsonrpc":"2.0","id":5,"method":"tools/call","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{}},"name":"floki_query","arguments":{"session":"lab","expectedRev":0,"path":"/parts/0/shots/0/camera/focal_mm"}}}
```

Check the revision from `floki_session` before querying. A fresh `lab` starts at revision zero. The catalog should show `calibration-studio` with eight props and two shots, `wide` and `detail`. The opening lens is 35 mm. Change the query path to `/parts/0/shots/1/camera/focal_mm` to inspect the 42 mm detail lens. Close standard input to stop the daemon.

## 4. Do picture and sound agree at the cut?

The [Kestrel example](station.md) builds a station procedurally. Follow [the first-shot test](../pkg/cli/first_shot_tests.blood) from `StationTake.solve` to exposure 120. Run the test, then audit the full take.

```sh
blood --frozen --read-only-store test pkg/cli/first_shot_tests.blood --engine native
./floki station-audit
```

At 30 frames per second, frame 120 begins four seconds into the take. Both cameras should see the release on simulation tick 960. Both wing contacts start at audio sample 192000. Check `release_events` for two events and `hold_events` for zero. The audit checks 240 frames per camera and 1440 visibility samples on the CPU.

## 5. Does the GPU return the expected motion and pixels?

Use a device you have permission to run. Otherwise stop after the CPU checks and state which measurements you skipped. Choose the appropriate command for one physical adapter.

**Windows with D3D12** uses DXGI adapter zero in this example.

```sh
./floki torture run E01 d3d12 --enable-hardware 0
```

**Apple silicon with Metal** uses the default device.

```sh
./floki torture run E01 metal --enable-hardware default
```

For the dam release, check the device identity, `observation.event_tick`, 1200 ticks at 240 Hz and matching `submitted` and `completed` counts in `observation`. Keep `observation.readback_sha256` with the result.

Return to the room for one frame. Use a fresh output path. With FFmpeg installed, decode the PNG to RGBA and compare the SHA-256 digest with `rgba_sha256` in the render receipt.

```sh
./floki render builtin:calibration-studio opening.png --part 0 --shot wide --time-ns 0
ffmpeg -v error -threads 1 -i opening.png -pix_fmt rgba -f hash -hash sha256 -
```

Report the adapter, image path, dimensions and digest comparison. Inspect the image at full size. The opening camera crops the calibration mannequin at the head and lower legs, with part of the gauge block at the right edge. Use that crop to check the framing yourself. Matching pixel bytes alone cannot certify shot composition.

## Next steps

- Start a standalone Blood game workspace with [`floki game new`](../pkg/cli/README.md#plan-run-replay-and-package-a-game-scaffold).
- Start a standalone Blood film workspace with [`floki film new`](../pkg/cli/README.md#scaffold-check-and-build-a-blood-film-project).
- Explore offline editorial, color, and LUT checks with `floki edit`, `floki color`, and `floki help`.
