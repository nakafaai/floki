# Film studies

Use a five-second shot to check a change to the film camera. Each scene takes a shutter time in seconds, builds a world in metres and uses the same [DXR film camera](../pkg/cli/film_camera.blood). The recordings stay on the original timeline.

| Shot | Inspect | Event frame | Stereo pair |
| --- | --- | ---: | ---: |
| [Spindrift](spindrift.md) | The jet, detached spray and the light on the sand as the water draws back | 60 | 96,000 |
| [Cinder](cinder.md) | The opening in the wood, the puff of smoke and the flakes it lifts | 66 | 105,600 |
| [Patina](patina.md) | The focal plane moving from the needle to a bead on the crystal | 75 | 120,000 |

## Plan a shot

```sh
floki study spindrift plan
floki study cinder plan
floki study patina plan
floki study patina plan 1280 64
```

The [plan](../pkg/cli/study/command.blood) without dimensions lists the take names, stereo pair counts and SHA-256 digests. A plan uses no graphics device or audio files. All frame and sample indices start at zero. At 30 Hz, each frame covers 1,600 stereo pairs at 48 kHz. A 180 degree shutter opens a quarter of a frame into that interval and closes three quarters of the way through it.

Patina slows the physical action around the glass strike. Its camera continues moving at display speed. The principal event coincides on both clocks. Align the recorded sound to the display frame.

With a width and sample count, the [schedule](../pkg/cli/study/schedule.blood) gives one time count per frame, the total number of submissions and the number of primary camera paths. Use it to divide a shot between devices. The counts describe work and do not predict wall time.

## Read the light

Prepare an empty directory named `optics`. The [film shader](../pkg/gpu/README.md) exposes the scene. Four compute programs reconstruct the image, collect highlights at smaller scales, spread their light and encode the final display pixels. Use the reviewed [Slang and DXIL toolchain](direct-compute.md#compile-and-verify-offline) for both steps. In PowerShell 7, run the following from the parent directory.

```powershell
$camera = floki shader-plan film dxil | ConvertFrom-Json
if ($LASTEXITCODE -ne 0) { throw 'Camera plan failed' }
$display = floki study shaders | ConvertFrom-Json
if ($LASTEXITCODE -ne 0 -or $display.Count -ne 4) { throw 'Display plan failed' }
Push-Location -LiteralPath optics -ErrorAction Stop
try {
    foreach ($plan in (@($camera) + $display)) {
        Set-Content -LiteralPath $plan.input -Value $plan.source -Encoding utf8NoBOM -NoNewline -ErrorAction Stop
        $arguments = $plan.arguments
        slangc @arguments
        if ($LASTEXITCODE -ne 0) { throw $plan.input }
        dxv $plan.artifact
        if ($LASTEXITCODE -ne 0) { throw $plan.artifact }
    }
} finally {
    Pop-Location
}
```

Check both sets of files offline. Keep the four shader identities in the take record.

```sh
floki shader-audit film dxil optics
floki study shaders optics
```

Choose the device from the local inventory. The examples below use adapter 0. First run the [print check](../pkg/cli/study/print_check.blood). It places a single noisy glint at the centre, repeats the same negative and then lights the last pixel of an odd-sized sensor. Check that the diagonal and axial samples retain light, the two runs agree exactly and the corner glare stays on its side of the image.

```sh
floki study print-check optics --enable-hardware 0
floki study spindrift render optics surf-0060 60 960 16 --enable-hardware 0
floki study cinder render optics fire-0066 66 960 16 --enable-hardware 0
floki study patina render optics brass-0075 75 960 16 --enable-hardware 0
```

Supply a new output directory, a frame from 0 to 149, the width and a power of two from 1 to 128 samples per pixel. The widths are 480, 960, 1280 and 1920 at 16:9. Use 1 to 4 samples to inspect framing. The camera starts with one time for 1 to 4 samples, two times for 8 or 16, and four at 32 or above. Patina doubles this count while the projected droplet would move more than two pixels per interval, up to one time per sample. Each time evaluates the geometry at the midpoint of its own interval. Every interval has a distinct range of sample indices. All frames share the same sampling seed.

The [shutter](../pkg/gpu/film/host/shutter.blood) opens the selected device once across all exposure times. It builds and retires one scene at each time. Count one camera submission per time even if a large image needs several GPU dispatches.

After the final exposure, the host averages the colour and moments in order. A separate [DirectCompute list](../pkg/gpu/film/host/development.blood) on the same adapter receives that negative. The `development` record identifies its four programs, display seed, schedule and final fence. Count that submission once per frame. Sum the camera and development transfers to measure traffic. The two stages run in sequence, so use the larger peak when planning their buffer storage.

Read `frame.png` alongside `receipt.json`. Check the study name, camera settings, shader identity, device, timing, sample ranges, geometry counts and pixel digest. Each stratum contributes to the raw colour and moments before a single resolve. The application clock includes scene generation, GPU readback and print processing. The write interval records PNG output. Use the [paired protocol](benchmark.md) for a performance comparison.

## Verify a transferred frame

Keep the SHA-256 of `receipt.json` in the originating job record. Give the receiver that pin separately. The [offline verifier](../pkg/cli/study/verify.blood) checks the selected shot, display and simulation clocks, sample intervals, shader files, transfer sizes, PNG dimensions and decoded RGBA digest. It also reconstructs the development schedule from the dimensions and checks the adapter, four module identities and completed fence. It rejects missing dispatches and incomplete readbacks.

```text
floki study patina verify optics brass-0075 --receipt-sha256 SHA256
```

Replace `SHA256` with the lowercase digest of the original file, including its exact bytes. A successful response names the first stereo pair and the length of the frame. It establishes consistency with the supplied pin. Keep the original job, its device evidence and the visual review separately.

## Change one finish

```sh
floki study patina catalog > finishes.json
floki study patina render optics variant-0075 75 960 16 --enable-hardware 0 --catalog finishes.json
```

Keep the file in UTF-8. Change `brass.grain_m` in metres or `brass.retention` from zero to one. The camera checks all five entries and holds a single catalog for the shutter. The receipt contains a SHA-256 digest of the parsed settings in canonical field order. With an unedited catalog the two pixel digests should match. Save the catalog with the variant so the take can be reconstructed.

## Mix and check the cut

Prepare the [recorded takes](field-recordings.md) first. Use the same input directory for each edit and a new output directory for each mix.

```sh
floki study spindrift sound takes surf-audio
floki study cinder sound takes fire-audio
floki study patina sound takes brass-audio
```

The [mixer](../pkg/cli/study/sound.blood) checks the source bytes and writes 24-bit stereo WAV files for ambience, Foley and the master. The stems precede programme mastering. Use `mix.wav` for the cut. The receipt records the principal event, stem and master hashes, the unquantized master digest and its programme measurements. Check the decoded delivery for timing, true peaks and clipping. Listen across the principal event and the head and tail of the shot.

A rendered frame verifies only one instant. Inspect the complete motion, adjacent highlights, shadow continuity and synchronized sound before selecting a shot for publication.

## Verify the complete take

Give each frame a four-digit directory name from `0000` through `0149` under one take directory. Each must contain exactly `frame.png` and `receipt.json`. The [input reader](../pkg/cli/study/inputs.blood) also accepts the camera's empty `.0000.lock` through `.0149.lock` files beside the directories. Keep reports, alternate versions and pin files outside this tree. Use ordinary local directories and singly linked files. Keep the inputs stable during the check.

From the originating job records, write the 150 lowercase SHA-256 digests of the original receipt files in display order. Use 64 ASCII characters followed by one LF for every entry, including the last. The result is 9,750 bytes with no names or byte order mark. Keep its SHA-256 separately. Generating new pins from a delivery would let a replacement file approve itself.

```text
floki study cinder sequence optics fire takes fire.pins --pins-sha256 SHA256
```

Replace `SHA256` with that separately held lowercase digest. Use the reviewed optics files and the original [field takes](field-recordings.md). The [sequence check](../pkg/cli/study/sequence.blood) reads each pinned receipt and PNG once. It requires a single study, raster, sampling budget, adapter and finish catalog throughout. Each index must own its scheduled shutter strata and its 1,600 stereo pairs. It rejects a repeated picture in either the original or converted sequence, even with a new receipt.

The command runs offline. It returns a compact JSON object with `manifest` and `manifest_sha256`. Hash the exact UTF-8 bytes of the compact manifest object in the displayed field order, without the wrapper or a trailing newline. Preserve the response and its trusted digest for comparison. An independent receiver can check each field.

| Field | Reproduction |
| --- | --- |
| `plan` | Compare with `study NAME plan`, including all source pins and the event sample. |
| `camera`, `shutter_submissions` | Check the camera identity and compare the total with `study NAME plan WIDTH SAMPLES`. Patina can vary the number of strata from frame to frame. |
| `pins_sha256` | Hash the original 9,750-byte pin file. |
| `optics_sha256` | Hash the compact JSON object with `camera` from `shader-audit film dxil` followed by `display` from `study shaders`. Omit command line endings. |
| `frame_checks_sha256` | Hash the 150 single-frame `verify` responses in order, each ending with one LF. They bind the receipt, PNG file, decoded sRGB RGBA8 and sample interval. |
| `bt709_frames_sha256` | Hash the ordered list of 150 lowercase SHA-256 digests of converted top-down RGBA8 images, each digest followed by one LF. |
| `stereo_pairs`, `pcm_f32le_sha256` | Compare 240,000 pairs and the `sound` receipt's digest of the master before WAV rounding. Hash interleaved left and right little-endian float32 samples. |

### Transfer the display codes

The [conversion](../pkg/cli/study/color.blood) preserves the camera's framing, RGB primaries and D65 white point. For each 8-bit RGB channel, divide by 255 and invert the [sRGB transfer](https://www.w3.org/TR/css-color-4/#predefined-sRGB). For a code `c` at or below 0.04045 use `L = c / 12.92`. Above that use `L = ((c + 0.055) / 1.055)^2.4`.

Apply the source transfer from [ITU-R BT.709-6, item 1.2](https://www.itu.int/rec/R-REC-BT.709-6-201506-I/en). Use `4.5 L` below 0.018 and `1.099 L^0.45 - 0.099` otherwise. Multiply by 255 and round to the nearest integer, with ties upward. The resulting full-range codes map 0, 128 and 255 to 0, 115 and 255. Alpha must already be 255. The encoder converts this RGB input to limited-range BT.709 NV12 exactly once. The PNG stays unchanged.

## Export the same picture to two codecs

After reviewing the offline manifest, run the [Windows export](../pkg/cli/study/export.blood) in a new Windows x64 process on the approved NVIDIA adapter. Keep the two hashes separately. Use the original pin-file digest for `PINS_SHA256` and the approved `manifest_sha256` for `MANIFEST_SHA256`. The example selects adapter 0.

```text
floki study cinder export optics fire takes fire.pins --pins-sha256 PINS_SHA256 fire-movies --manifest-sha256 MANIFEST_SHA256 --enable-hardware 0
```

The parent of `fire-movies` must exist. Choose a new directory outside the inputs. The command repeats the offline check before opening [NVENC](nvenc.md#call-the-encoder). The requested ordinal must match the camera. The encoder checks both halves of the camera LUID against the enumerated adapter and the actual D3D12 device. A changed device identity, including a new LUID after a restart, stops the job. Keep the original job and adapter evidence with the take. Never edit a receipt to change its device.

The [source](../pkg/cli/study/encode.blood) supplies the same full-resolution image twice in display order, first for H.264 and then HEVC. It releases each image after the second callback. Both encoders use 30/1 fps, GOP 30 and QP 18. The maximum retained picture payload is 1,244,160,000 bytes for 150 frames at 1920 × 1080. The device allocation budget is 160 MiB, the combined elementary stream limit is 96 MiB and each complete movie is limited to 112 MiB. Allow additional space for the decoder, working buffers, vector capacity and driver internals. No scaling, frame holds, shared handles or codec retries are used.

Both streams must finish before the [paired mux](mux.md#consume-a-paired-encoder-report) receives two copies of the same unquantized stereo master. The [writer](../pkg/cli/study/delivery.blood) exclusively creates `h264.mov` and `hevc.mov`, verifies the complete files against a canonical replay, and hashes the actual PCM chunks from each file. It writes and rereads `receipt.json` last. Standard output gives the receipt digest, manifest digest and two movie records. Preserve an interrupted directory for diagnosis and use a new name for a retry.

For [independent acceptance](mux.md#require-independent-evidence), match the saved receipt to the separately captured digest and the approved manifest. Match both movie hashes, views and field master hashes. Compare packet timestamps, fence progression, IDRs and end of stream against the two stream records. Independently decode all 150 pictures and all 240,000 stereo pairs in each MOV. Check progressive limited-range BT.709, the head, principal event and tail, and listen for clipping and sync. Lossy decoded video needs its own reference. The converted RGBA8 digest describes encoder input only.
