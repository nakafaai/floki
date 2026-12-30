# The last signal | Recording credits

The 18-second rescue uses eight recordings at their recorded pitch. A close wave gives way to the whir of machinery. A warehouse gate supplies the weight of the hook and a small metal latch supplies the relay click. The gate rings out beneath the first distant breakers. There is no music or synthesized layer.

## Sources and permissions

On 30 December 2026 each linked Freesound page identified its recording as [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/legalcode.en) and listed the high-quality MP3 preview used for the cut. CC0 permits adaptation and distribution, including commercial use, within the rights the contributor can grant. It gives no warranty of ownership. Privacy and other third-party rights may still apply. No endorsement is implied. See [Freesound's licensing guidance](https://freesound.org/help/faq/) and the [CC0 deed](https://creativecommons.org/publicdomain/zero/1.0/).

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

The [Tide Tower source table](../tide-recordings.md#sources) and [cut table](../tide-recordings.md#prepare-the-pack) give the MP3 and prepared SHA-256 values for six takes. Use the [field sources](../field-recordings.md#recordings-and-rights) and [field cuts](../field-recordings.md#prepare-the-takes) for `breakers.f32` and `surge.f32`. The source pins identify the exact preview bytes. Original uploads may use a different format. Keep the two sets of headerless 48 kHz float32 L/R cuts in separate directories outside the checkout. Verify each preview and the entire prepared cut before using a shorter region. Stop on any mismatch.

## Edit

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

The [cue sheet](../../pkg/cli/showcase_sound_edits.blood) specifies the additional gain curves for water, wind and machinery. The [mixer](../../pkg/cli/showcase_sound.blood) applies them to individual cuts. Pan runs from -1 on the left to +1 on the right. The three premaster stems share sample zero and preserve their relative levels. Sum the float stems, multiply by the receipt's gain, apply the linked true-peak limiter, then apply the receipt's trim curve. The trim rises from 0.8 to 0.88 over the 35 ms before the release and falls back over 85 ms. The 24-bit stems have already been rounded. Use the float master for a lossless mux.

## Reference audio

Blood 0.0.26 on Windows x64 produced the following files from the release take with seed 4197. Each 24-bit stereo WAV contains 864,000 pairs at 48 kHz. The pins cover the full files, including the 44-byte WAV headers.

| Output | SHA-256 |
| --- | --- |
| `ambience.wav` | `3c6bddd7a203fca2d29505b76a7171e9b0998d65b358b142f68c36d67a402ee3` |
| `machinery.wav` | `3116fb13c954ca98208df3f9b10c9d5a7be76b10cca28e2b4c9f7a4b81d2a945` |
| `foley.wav` | `05cc7381c4209417fc5f27658e4135eb4cb57ece31f72c90af1ccc848b14a949` |
| `mix.wav` | `f458defaf7c616cb3c2e306f9ac5df2790bb06997f9ae445545a45f68a125268` |

The float master used gain `2.6710739976094926` before limiting. Its interleaved little-endian float32 SHA-256 is `7ee605d6b5bf193baccdf3a73c425f27b80b514a5932520743569a8732749241`. The BS.1770-4 meter measured -14.002 LUFS integrated, -2.113 dBTP and zero clipped samples. The largest absolute sample fell at pair 432,000.

An audio-only AAC-LC check with FFmpeg 9.0.2 at a requested 512 kbit/s decoded to 864,000 stereo pairs, with the largest absolute sample at pair 432,000 and no clipped samples. The [EBU R128 scanner](https://ffmpeg.org/ffmpeg-filters.html#ebur128) measured -14.0 LUFS integrated and -2.1 dBTP on both the WAV and the AAC decode. Check the actual video separately. Listen against picture, verify priming and the final pair, and measure the decoded stream again against -14 LUFS integrated and a true peak strictly below -1 dBTP.
