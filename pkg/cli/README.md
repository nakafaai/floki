# Floki CLI

Build the binary from the workspace root with `blood build floki_cli.main --dev -o floki.exe` on Windows. The commands below show the program name without the platform suffix.

```sh
floki probe examples/room.json
floki catalog examples/room.json
floki scout examples/room.json 0 wide
floki export-usda examples/room.json gallery.usda
floki verify world.json
floki verify world.json --png opening.png --pcm mix.f32le --channels 2
floki render examples/room.json opening.png --part 0 --shot wide --time-ns 0
floki storyboard examples/room.json cuts
floki bench examples/room.json --aspect vertical --iterations 3
```

Successful commands return 0 and print JSON. Status 1 reports a rejected input, failed gate, unavailable device or I/O error. Status 2 reports incorrect usage. The Wave 0 probe checks the manifest, room recipes and both camera matrices at each shot start. The example passes the probe and intentionally exercises failures in production verification with one tension cue and an off-screen aim.

## Inspect and verify

- `catalog` inventories every set, generated prop ID, light ID, part, shot camera and actor ID. Part indices start at zero. Times are integer nanoseconds from the start of the selected part. Part durations add up to the world duration.
- `scout` samples the first instant of the named shot. Matrices are row-major. Projection coordinates are normalized from the top left. An off-screen point keeps its coordinates. A point behind the camera has a null projection.
- `verify` reports each room and shot. It checks deterministic room generation, shot timing, at least four tension cues per part, the 48 kHz cue plan, and both lenses on the 60 Hz grid plus each cut's two endpoints. The final instant is one nanosecond before the exclusive end. The safe inset is 5% on all sides. Actor anchors use the posed upper spine. Torso collision checks use the renderer's prop components. A failed gate records its first failure time while independent gates continue.
- `--png` checks a non-interlaced RGBA8 PNG and hashes its decoded pixels in top-to-bottom order. `--pcm` checks a whole-program, interleaved little-endian float32 mix at 48 kHz. Stereo is the default, with mono available through `--channels 1`. The gate requires -14.2 LUFS within 0.5 LU, a true peak at or below -1 dBTP, the expected duration and zero clipped samples. The digest covers decoded sample bytes. Omitted media gates are null. A supplied file that fails validation makes the command return 1.
- `export-usda` checks the reconstructed manifest in memory and again after atomic publication. Import accepts the ordered Floki ABI 1 text profile. Native meshes, lights and cameras coexist with named custom attributes for performance and recipe data.

## GPU output

Use `--backend d3d12` on Windows or `--backend metal` on macOS, the native defaults. For `--backend vulkan` on Windows, place the renderer DLL beside the executable or set `FLOKI_VK_DLL` to its absolute path. An unavailable backend fails explicitly.

`render` writes one PNG from part 0 unless `--part` selects another part. The default frame is the opening of the part or named `--shot`. A supplied `--time-ns` is absolute in the part and must fall inside the requested shot. `--aspect imax` selects 3870 by 2700. `--aspect vertical` selects 1080 by 1920.

`storyboard` exports both native views at each cut from the same world state. Use `--part` or `--aspect` to narrow the selection. Each frame passes the pixel gate and a lossless PNG round trip before the host writes it.

`bench` repeats one prepared frame three times by default. It requires identical readbacks and reports individual submission-to-readback times in nanoseconds. These samples exclude scene preparation, device opening, image inspection and disk I/O. They do not measure end-to-end video throughput.
