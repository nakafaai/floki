# Helio CPU regression

The [Blood recipe](../pkg/cli/helio/demo.blood) constructs the dial, its motion and the sky procedurally. This regression checks geometry, release timing, image data and audio. The four [reference PNGs](helio/) are unmodified CPU output from [this main commit](https://github.com/nakafaai/floki/commit/22b7cde6ef6b353ae80b103e0c08ac625c3f218f). No external model, texture, recording or graphics device was used. The four images are distributed under the same choice of [MIT](../LICENSE-MIT) or [Apache-2.0](../LICENSE-APACHE) as the recipe. These documentation images are separate from the [example pack](provenance.md).

## Regenerate and compare

The original checked-in reference PNGs were generated on the historical Blood 0.0.25 baseline (`compiler 02fef4fd`, `store e480e909`) in development mode on Windows x64; active `main` builds run on Blood 0.0.30 (`store_vintage: 0a10e4f809e611dba4c323af17cec0fd48832b11ae129af8ae524d4661b55787`) and reproduce the same deterministic manifest and assets. From a clean checkout, use two new output directories. On Windows, build with `-o floki.exe` and use `.\floki.exe`.

```sh
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store build floki_cli.main --dev -o floki
./floki helio out-helio
./floki helio out-repeat
git diff --no-index --exit-code out-helio out-repeat
```

Two runs matched byte for byte, including the final manifest. A directory without that manifest is incomplete. An existing output directory is rejected. To compare a preview from a current checkout, run `git diff --no-index --exit-code docs/helio/wide-0.png out-helio/wide-0.png`. The reference commit predates this guide and the checked-in copies. The table pins the reference bytes. Other compilers and platforms may round floating-point results differently.

## What to inspect

1. **Exchange.** OpenUSD 26.11 resolved the relative density binding to `helio.vdb`. OpenVDB 13.0 read a fog field with 57,597 active voxels at 0.1 m spacing. The [sky](../pkg/cli/helio/volume.blood) integrates density along Z. It is a static backplate. Each separate GLB contains two meshes and seven nodes. Khronos glTF Validator 2.0.0-dev.3.10 reported zero warnings and zero errors on all three.
2. **Motion and sound.** The [joint load](../pkg/cli/helio/motion.blood) reaches 100 N over 0.01 square metres at tick 120. At 2 radians per second the six vane centers each leave with a tangential speed of 3.44 m/s. After 0.75 seconds the radius is `sqrt(1.72² + (3.44 × 0.75)²)`, about 3.100774 m. This matches each exported translation. At 48 kHz, the source event falls on sample 24,000. The first nonzero 24-bit stereo frame is 24,402 (zero-based), after propagation to the listener.
3. **Images.** The opening is a separate 36 mm setup. At release the 31 mm wide and 28 mm portrait cameras share one pose and clock. The [rasterizer](../pkg/cli/helio/scene.blood) averages four linear samples and takes the nearest covered sample's ID. OpenEXR 3.5.5 read FLOAT red, HALF green, blue and coverage, and UINT `object.ID` with values 0 and 16,777,217 through 16,777,223. Red peaks at 12 in both release plates. The [composite](../pkg/cli/helio/comp.blood) checks a cropped render against the full frame. The previews use an artistic display curve. They exercise a stylized CPU pipeline. Photorealistic video requires separate motion, material, lighting and hardware review.

## File digests

Each SHA-256 covers the complete file, including its header. The manifest itself hashes to `4efc8f50f94d65b3ea257e2e922310b70edfa4de9082dfb5e67a73acd69c3c01`. Hash the file on disk. A terminal capture can include an extra line ending.

| Output | Bytes | SHA-256 |
| --- | ---: | --- |
| `helio.vdb` | 275862 | `1a24d194cd937c7ab0b3bc5e73116199740cb8c4dfe15da2eb78c24576eeeb07` |
| `helio.usda` | 336 | `8b2a58508220d25deef591b0a987bebb253e6ce04aa909ba5bf9b15a92669190` |
| `dial-0.glb` | 187184 | `b220b4033475b4dae6d4197207f83f02a8b4f7af51c4d638ae900037ff3c85d1` |
| `wide-0.exr` | 4631502 | `4fc1a48605bad362db89d4ac958194dc8b18b24897d3257ec713d3b39bc5162f` |
| [wide-0.png](helio/wide-0.png) | 319366 | `ac017d243d0e2f1539ec9684edd2e1115a7245b406c67ad020884d1726a2de24` |
| `release.wav` | 706280 | `2082563971fc9eddddb04e2d588c2d6aa63d609b9aaa9bb8c5a71ea981324f9b` |
| `dial-120.glb` | 187244 | `2ca581f3aaf8682579c2b38593920b9c4e868e174e339233483511813758f1ed` |
| `wide-120.exr` | 4631502 | `8a259df52fd0760930de638ae31cf49f84b73e00ceefd0ba04843ac308bc3e62` |
| [wide-120.png](helio/wide-120.png) | 306372 | `895bfb314f368c59f5e6bc56113462e8cf81966f264dd44412106322243a5eed` |
| `portrait-120.exr` | 1822542 | `676d754d0fe401d158c29aa3d3570500e480c5d395b29471624484166c5424e2` |
| [portrait-120.png](helio/portrait-120.png) | 157256 | `ea10f547425f4a9cadc754059523cf13d62495c9f86a2bc8757556810a27b2c3` |
| `dial-300.glb` | 187244 | `aeaf72d72d191792e8181da2d09ac017b1abcaba5c75ea35813391ee2fa8e69c` |
| `wide-300.exr` | 4631502 | `836542790f4a0094f06a06420aebfb7affed5d8fca1475aaa46a04f87da145f8` |
| [wide-300.png](helio/wide-300.png) | 312638 | `6c35e7c08b0549caebeddfa1e4d51fcc4a4f6ec8048fc82c29a735139fc67b57` |

## Replay the agent edit

This example uses the built-in [calibration studio](../pkg/graph/manifest.blood) (`builtin:calibration-studio`), independent of the procedural dial. Start the [MCP server](agent-session.md) with a new journal.

```sh
./floki daemon --stdio builtin:calibration-studio --name lab --state lab.session
```

Send one line at a time and wait for each reply before sending the next. Every request carries the modern 2026-07-28 `_meta` fields. Close standard input after the final reply.

```jsonl
{"jsonrpc":"2.0","id":"hello","method":"server/discover","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{}}}}
{"jsonrpc":"2.0","id":"list","method":"tools/list","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{}}}}
{"jsonrpc":"2.0","id":"save","method":"tools/call","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{}},"name":"floki_snapshot_save","arguments":{"session":"lab","expectedRev":0,"opId":"save","name":"base"}}}
{"jsonrpc":"2.0","id":"edit","method":"tools/call","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{}},"name":"floki_script","arguments":{"session":"lab","expectedRev":0,"opId":"lens","code":"C.scene.camera.data.lens = 50;"}}}
{"jsonrpc":"2.0","id":"measure","method":"tools/call","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{}},"name":"floki_query","arguments":{"session":"lab","expectedRev":1,"path":"/parts/0/shots/0/camera/focal_mm"}}}
{"jsonrpc":"2.0","id":"restore","method":"tools/call","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{}},"name":"floki_snapshot_restore","arguments":{"session":"lab","expectedRev":1,"opId":"reverse","name":"base"}}}
{"jsonrpc":"2.0","id":"read","method":"tools/call","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{}},"name":"floki_query","arguments":{"session":"lab","expectedRev":2,"path":"/parts/0/shots/0/camera/focal_mm"}}}
```

| Request | Revision | World digest prefix | Lens query |
| --- | ---: | --- | --- |
| Save | 0 | `0a4dc0a63f12` | |
| Edit and measure | 1 | `0f4f0dfda115` | 50 mm |
| Restore and read | 2 | `0a4dc0a63f12` | 35 mm |

Check `result.structuredContent` in the tool replies. Reopening the journal read-only returned 35 mm and rejected a new edit. The world digest matched the saved snapshot in full. The built-in calibration studio recipe kept its canonical SHA-256 of `a856f44aaf7fd4d7a3384e816f16887cbe0ed3a2902b6374decd668f81fd2871`.
