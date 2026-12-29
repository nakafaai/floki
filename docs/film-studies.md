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

The [plan](../pkg/cli/study.blood) without dimensions lists the take names, stereo pair counts and SHA-256 digests. A plan uses no graphics device or audio files. All frame and sample indices start at zero. At 30 Hz, each frame covers 1,600 stereo pairs at 48 kHz. A 180 degree shutter opens a quarter of a frame into that interval and closes three quarters of the way through it.

Patina slows the physical action around the glass strike. Its camera continues moving at display speed. The principal event coincides on both clocks. Align the recorded sound to the display frame.

With a width and sample count, the [schedule](../pkg/cli/study_schedule.blood) gives one time count per frame, the total number of submissions and the number of primary camera paths. Use it to divide a shot between devices. The counts describe work and do not predict wall time.

## Read the light

Prepare the [film shader](../pkg/gpu/README.md) with the matching compiler. Check its source, reflection and executable together. Choose a hardware adapter from the local inventory. The examples below use adapter 0.

```sh
floki shader-audit film dxil optics
floki study spindrift render optics surf-0060 60 960 16 --enable-hardware 0
floki study cinder render optics fire-0066 66 960 16 --enable-hardware 0
floki study patina render optics brass-0075 75 960 16 --enable-hardware 0
```

Supply a new output directory, a frame from 0 to 149, the width and a power of two from 1 to 128 samples per pixel. The widths are 480, 960, 1280 and 1920 at 16:9. Use 1 to 4 samples to inspect framing. The camera starts with one time for 1 to 4 samples, two times for 8 or 16, and four at 32 or above. Patina doubles this count while the projected droplet would move more than two pixels per interval, up to one time per sample. Each time evaluates the geometry at the midpoint of its own interval. Every interval has a distinct range of sample indices. All frames share the same sampling seed.

The [shutter](../pkg/gpu/film_shutter.blood) opens the selected device once for the frame. It builds and retires a separate scene at each time. In the receipt, count one submission per time even if a large image needs several GPU dispatches. For memory planning, use the largest allocation across those times. Sum the transfers to measure traffic.

Read `frame.png` alongside `receipt.json`. Check the study name, camera settings, shader identity, device, timing, sample ranges, geometry counts and pixel digest. Each stratum contributes to the raw colour and moments before a single resolve. The application clock includes scene generation, GPU readback and print processing. The write interval records PNG output. Use the [paired protocol](benchmark.md) for a performance comparison.

## Verify a transferred frame

Keep the SHA-256 of `receipt.json` in the originating job record. Give the receiver that pin separately. The [offline verifier](../pkg/cli/study_verify.blood) checks the selected shot, display and simulation clocks, sample intervals, shader files, transfer sizes, PNG dimensions and decoded RGBA digest. It rejects missing dispatches and incomplete readbacks.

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

The [mixer](../pkg/cli/study_sound.blood) checks the source bytes and writes 24-bit stereo WAV files for ambience, Foley and the master. The stems precede programme mastering. Use `mix.wav` for the cut. The receipt records the principal event, stem and master hashes, the unquantized master digest and its programme measurements. Check the decoded delivery for timing, true peaks and clipping. Listen across the principal event and the head and tail of the shot.

A rendered frame verifies only one instant. Inspect the complete motion, adjacent highlights, shadow continuity and synchronized sound before selecting a shot for publication.
