# Showcase recording credits

## The Last Signal

The 18-second rescue uses twelve recordings. Close water gives way to machinery. A warehouse gate supplies the weight of the hook and a small metal latch supplies the relay click. Four other recordings form the original found-object percussion score. Each strike plays at its recorded pitch and speed. The score is an arrangement of individual acoustic impacts. There are no synthesized sounds or excerpts from existing music.

## Sources and permissions

On 30 December 2026 each linked Freesound page identified its recording as [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/legalcode.en). The source tables below identify the high-quality MP3 previews used for the cuts. CC0 permits adaptation and distribution, including commercial use, within the rights the contributor can grant. It gives no warranty of ownership. Privacy and other third-party rights may still apply. No endorsement is implied. See [Freesound's licensing guidance](https://freesound.org/help/faq/) and the [CC0 deed](https://creativecommons.org/publicdomain/zero/1.0/).

| Prepared take | Recordist and recording | Use |
| --- | --- | --- |
| `surf.f32` | felix.blume, [waves on the rocks in Dinard](https://freesound.org/people/felix.blume/sounds/530186/) | Close water |
| `wind.f32` | richwise, [whistling wind at a marina](https://freesound.org/people/richwise/sounds/796396/) | Masts and distant harbour activity |
| `breakers.f32` | bruno.auzet, [strong waves on rocks](https://freesound.org/people/bruno.auzet/sounds/706466/) | Distant shore |
| `surge.f32` | Andrew Holman (amholma), [crashing waves into rocks](https://freesound.org/people/amholma/sounds/376794/) | Returning wash |
| `plant.f32` | peridactyloptrix, [industrial boiler whir](https://freesound.org/people/peridactyloptrix/sounds/221932/) | Engine Foley |
| `chain.f32` | vestibule-door, [winch and metallic chain](https://freesound.org/people/vestibule-door/sounds/669695/) | Tow under load |
| `gate.f32` | MichelleGrobler, [metal warehouse door](https://freesound.org/people/MichelleGrobler/sounds/410560/) | Hook release |
| `latch.f32` | mm4wood, [metal latch](https://freesound.org/people/mm4wood/sounds/760626/) | Relay |
| `steel.f32` | IENBA, [Footsteps on Metal](https://freesound.org/people/IENBA/sounds/698697/) | Score, two low resonances |
| `planks.f32` | Fission9, [Hiking Boot Footsteps on Wooden Planks](https://freesound.org/people/Fission9/sounds/521589/) | Score, three hollow knocks |
| `stone.f32` | Fission9, [Hiking Boot Footsteps on Stone](https://freesound.org/people/Fission9/sounds/521590/) | Score, short scuff |
| `metal.f32` | deleted_user_2104797, [Water dripping on metal.wav](https://freesound.org/people/deleted_user_2104797/sounds/166324/) | Score, high ring |

The [Tide Tower source table](../tide-recordings.md#sources) and [cut table](../tide-recordings.md#prepare-the-pack) give the MP3 and prepared SHA-256 values for nine takes. Use the [field sources](../field-recordings.md#recordings-and-rights) and [field cuts](../field-recordings.md#prepare-the-takes) for `breakers.f32`, `surge.f32` and `metal.f32`. The source pins identify the exact preview bytes. Original uploads may use a different format. Keep the two sets of headerless 48 kHz float32 L/R cuts in separate directories outside the checkout. Verify each preview and the entire prepared cut before using a shorter region. Stop on any mismatch.

## Loop recordings

The [loop edit](../../pkg/cli/showcase/sound/loops.blood) lists every source offset, length, gain and pan. The [percussion cuts](../../pkg/cli/showcase/sound/score.blood) identify the original strikes. All offsets count stereo pairs at 48 kHz. Each mix overlaps the last 24,000 pairs of its ambience with the first 24,000 pairs.

| Loop | Recordings |
| --- | --- |
| Emulsion Rescue | Surf, wind, plant, chain, latch, steel, planks and metal |
| Studio Press | Wind, plant, steel, planks and metal |
| Ink Harbor | Surf, wind, chain, stone, latch, planks, steel and metal |

## Load and Release and Seven Ways Through the Harbor

The six physical shots use the [measured contact times](../../pkg/cli/showcase/physics/contacts.blood) for the sheet, press, vessel, wheel, cargo and spray. The [sound edit](../../pkg/cli/showcase/sound/physics.blood) sets each impact against its own four-second interval. The [seven-genre edit](../../pkg/cli/showcase/sound/play.blood) takes its cues from the same primary routes as the picture. The hook and relay meet at stereo pair 1,560,000 in this cut. Both scores use original arrangements of recorded hits.

Three more CC0 recordings supply the split, falling cargo and spray. The [field recording table](../field-recordings.md#recordings-and-rights) and [Tide Tower source table](../tide-recordings.md#sources) give the preview pins and preparation steps.

| Prepared take | Recordist and recording | Stereo pairs | SHA-256 of the prepared take |
| --- | --- | ---: | --- |
| `split.f32` | mltrig, [Fire with wet wood.wav](https://freesound.org/people/mltrig/sounds/220786/) | 240,000 | `3bf4732aa5835a3a027e4d2db14d5d30f5bcba6f35c639379e445bcc40da3b09` |
| `debris.f32` | loganzsound, [Concrete Breaks Several Denoised](https://freesound.org/people/loganzsound/sounds/843339/) | 408,000 | `3d327001a9d398e4faa51cdf0dc802fc51cd62f3cd52072e4db06b9052578310` |
| `splash.f32` | Fission9, [Rock Splash](https://freesound.org/people/Fission9/sounds/583348/) | 144,000 | `a28174a2214a865f9b7d63831edbaf2b8941d2f4c99a87edf89a7c6d1d8e7e50` |

## The Last Signal edit

Count stereo pairs from zero. At 30 fps each picture frame occupies 1,600 pairs. The engine starts at frame 0, gains power at frame 180 (288,000) and falls back at frame 300 (480,000). The loaded hook trips and powers the relay at frame 270, tick 2,160, pair 432,000. The edit aligns the gate peak at source pair 122,302 and the latch peak at 155,030 to that same pair. It omits the over-range section near the start of the gate recording.

| Take | Source start | Mix start | Pairs | Gain | Pan | Fade in | Fade out |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Surf | 312000 | 0 | 864000 | 0.67 | -0.57 | 2400 | 28000 |
| Wind | 96000 | 0 | 864000 | 7.8 | -0.35 | 16800 | 32400 |
| Breakers | 0 | 417600 | 240000 | 2.6 | 0.015 | 45600 | 105600 |
| Surge | 0 | 624000 | 240000 | 0.76 | 0.32 | 45600 | 57600 |
| Plant | 0 | 0 | 528000 | 2.7 | 0.17 | 14400 | 43200 |
| Chain | 0 | 324000 | 120000 | 4.0 | -0.18 | 3600 | 11200 |
| Gate | 120000 | 429698 | 84000 | 0.48 | -0.13 | 1350 | 26400 |
| Latch | 154320 | 431290 | 16800 | 1.98 | 0.22 | 192 | 3840 |

The [cue sheet](../../pkg/cli/showcase/sound/edits.blood) gives the gain curves for water, wind and machinery. The [mixer](../../pkg/cli/showcase/sound/mix.blood) applies them to individual cuts. Pan runs from -1 on the left to +1 on the right.

## Percussion score

The [score](../../pkg/cli/showcase/sound/score.blood) runs for six bars of 4/4 at 80 beats per minute. A hollow knock answers a low metal footfall. The second bar groups eighth notes in threes, then a pair. The stone anticipates the beat by two ticks. The wood follows by one or two. The rhythm tightens as the engine gains power. The hook takes the downbeat of bar four. The score is silent from pair 404,400 up to pair 519,600, including the gate's entire decay. A single water drop answers the release. The last bar leaves 0.95 seconds of wind and water alone.

Each row describes one cut from a prepared take. The mix start is `tick × 200 - lead`. The peak at `source start + lead` lands on the tick. Each fade in lasts 480 pairs. All levels are linear gains before panning.

| Stroke | Take | Source start | Lead | Pairs | Pan | Fade out |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Boom | Steel | 143749 | 960 | 40800 | -0.08 | 12000 |
| Thud | Steel | 431732 | 960 | 31200 | 0 | 9600 |
| Hollow | Planks | 44240 | 960 | 10080 | -0.29 | 2880 |
| Knock | Planks | 66424 | 960 | 8640 | 0.23 | 2400 |
| Tap | Planks | 24968 | 960 | 7680 | -0.16 | 2160 |
| Scuff | Stone | 32570 | 960 | 9600 | 0.38 | 2400 |
| Ring | Metal | 0 | 2400 | 28800 | 0.32 | 5200 |

| Stroke | Occurrences in tick / gain order |
| --- | --- |
| Boom | `180 / 0.63`, `1260 / 0.64`, `1710 / 0.78`, `2880 / 0.78` |
| Thud | `720 / 0.69`, `1440 / 0.76`, `3600 / 0.71` |
| Hollow | `452 / 0.98`, `992 / 1.08`, `1532 / 1.07`, `1936 / 1.12`, `3422 / 1.04`, `3872 / 0.95` |
| Knock | `1351 / 0.91`, `1801 / 1.12`, `3152 / 1.12` |
| Tap | `541 / 0.69`, `1037 / 0.64`, `1576 / 0.72`, `1982 / 0.71`, `3512 / 0.71` |
| Scuff | `898 / 0.69`, `1393 / 0.72`, `1618 / 0.92`, `1843 / 0.78` |
| Ring | `630 / 0.76`, `1170 / 0.79`, `1890 / 0.92`, `2610 / 0.96`, `3240 / 1.00`, `3960 / 0.77` |

## Mix and receipt

The four premaster stems share sample zero and preserve their relative levels. Sum the float stems, multiply by the receipt's gain, apply the linked true-peak limiter, then apply the receipt's trim curve. The trim rises from 0.8 to 0.88 over the 35 ms before the release and falls back over 85 ms. Use the float master for a lossless mux. The 24-bit stems have already been rounded.

The receipt lists each prepared recording once, in first-use order, with its pack, file, pair count and SHA-256. Its cue sheet gives the source, bus, timing, fades, levels, pan and envelopes for all 39 cuts. The score meter measures the float stem before mastering. Physics and play supply their own cue lists. Only edits with score cues produce a score file and its meter and digest.

## Reference audio

Blood 0.0.26 on Windows x64 produced the following files from the release take with seed 4197. Each 24-bit stereo WAV contains 864,000 pairs at 48 kHz. The pins cover the full files, including the 44-byte WAV headers.

| Output | Integrated LUFS | dBTP | SHA-256 |
| --- | ---: | ---: | --- |
| `ambience.wav` | -22.2 | -4.3 | `3c6bddd7a203fca2d29505b76a7171e9b0998d65b358b142f68c36d67a402ee3` |
| `machinery.wav` | -23.3 | -6.9 | `3116fb13c954ca98208df3f9b10c9d5a7be76b10cca28e2b4c9f7a4b81d2a945` |
| `foley.wav` | -30.6 | -2.4 | `05cc7381c4209417fc5f27658e4135eb4cb57ece31f72c90af1ccc848b14a949` |
| `score.wav` | -27.0 | -5.0 | `1f089251198cbd3048495ad1ec247a73c0bcad2094a640a8edc014f24321ff85` |
| `mix.wav` | -14.0 | -2.1 | `99967610945b525413ec974f59c63ecde40e22798ed2c27aab487979b33e262e` |

The float score measured -27.042 LUFS integrated and -4.919 dBTP. The float master used gain `2.5506712934475524` before limiting. Its interleaved little-endian float32 SHA-256 is `a773cc538b56d3a1b8b66743d29b2ec4468dc8585ec339725f26e4bc562dd78f`. The BS.1770-4 meter measured -14.002 LUFS integrated, -2.112 dBTP and zero clipped samples. The largest absolute sample fell at pair 432,000.

FFmpeg 9.0.2 provided the [EBU R128 measurements](https://ffmpeg.org/ffmpeg-filters.html#ebur128) in the table. An audio-only AAC-LC encode of the float master at a requested 512 kbit/s measured -14.0 LUFS integrated and -2.2 dBTP after decoding. The container skipped 1,024 priming pairs and discarded 256 padding pairs. The decode contained 864,000 stereo pairs with no clipped samples. The largest absolute sample remained at pair 432,000. Normalized cross-correlation with the float master was 0.99995 at zero lag and below 0.964 at either one-pair offset.

Check the delivered video separately. Listen against picture, verify priming and the final pair, and measure the decoded stream again against -14 LUFS integrated and a true peak strictly below -1 dBTP.
