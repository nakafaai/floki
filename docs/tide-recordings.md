# Tide Tower recording credits

Tide Tower uses location recordings and recorded Foley at their original pitch. The [bank](../pkg/audio/tide_bank.blood) holds 6,228,000 stereo pairs, or 49,824,000 bytes. Keep the downloads and prepared cuts in separate directories outside the source tree and game installation. No media is bundled.

## Sources

Each Freesound page identified its recording as [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) on 29 December 2026. The SHA-256 values cover the exact public high-quality MP3 previews used here. The recordings keep their source terms. No author endorsement is implied.

| Download | Recordist | Recording | Source SHA-256 |
| --- | --- | --- | --- |
| [`521590.mp3`](https://cdn.freesound.org/previews/521/521590_9395330-hq.mp3) | Fission9 | [Hiking Boot Footsteps on Stone](https://freesound.org/people/Fission9/sounds/521590/) | `62a89ab50b329495d917a553846795f967c76391aaed5a28419781adcd41efdf` |
| [`521589.mp3`](https://cdn.freesound.org/previews/521/521589_9395330-hq.mp3) | Fission9 | [Hiking Boot Footsteps on Wooden Planks](https://freesound.org/people/Fission9/sounds/521589/) | `f85c345b33d91da886f6c118d1c0c080c39b074c0ac053bcce58f46a6e407e86` |
| [`698697.mp3`](https://cdn.freesound.org/previews/698/698697_9616576-hq.mp3) | IENBA | [Footsteps on Metal](https://freesound.org/people/IENBA/sounds/698697/) | `4e798f8ce17a2ac76eb98c7659062d85131de1a65d316f9e07cc6500645e0393` |
| [`410560.mp3`](https://cdn.freesound.org/previews/410/410560_7122722-hq.mp3) | MichelleGrobler | [Metal warehouse door opened with chains.wav](https://freesound.org/people/MichelleGrobler/sounds/410560/) | `3ea5ffe19bf265fad219e6d0a30d70a1656d20a09a43f8c10650048d55f2b1eb` |
| [`669695.mp3`](https://cdn.freesound.org/previews/669/669695_14100561-hq.mp3) | vestibule-door | [winch and metallic chain.wav](https://freesound.org/people/vestibule-door/sounds/669695/) | `b6519d6e6bb25703480f61681f5fc50bdbfaf3b5d380fea08afc96ab0bf57069` |
| [`760626.mp3`](https://cdn.freesound.org/previews/760/760626_13862037-hq.mp3) | mm4wood | [Metal Latch](https://freesound.org/people/mm4wood/sounds/760626/) | `efd0f95e6ac1bcac125dfb9442fc555c1b6a6ddbadff94c64692fa56bd50b9f8` |
| [`221932.mp3`](https://cdn.freesound.org/previews/221/221932_2737063-hq.mp3) | peridactyloptrix | [Continuous mechanical whir](https://freesound.org/people/peridactyloptrix/sounds/221932/) | `9b2059b67f1b1e63c15d529229fcf4d1d41af9a56b6c5364b5dcc6969d2841c6` |
| [`796396.mp3`](https://cdn.freesound.org/previews/796/796396_1481531-hq.mp3) | richwise | [Whistling wind at marina](https://freesound.org/people/richwise/sounds/796396/) | `4e5934e6d3f449b16d47d7084e8d17629b779cb2ffa7d97ada2a1c6a29b400c6` |
| [`530186.mp3`](https://cdn.freesound.org/previews/530/530186_1661766-hq.mp3) | felix.blume | [Wave on the rocks in Dinard (Britain, France)](https://freesound.org/people/felix.blume/sounds/530186/) | `ddfb4cf9e41d6b77b6a83a5846a4758bc2c1f809fb145a1d8ba7e612bbb01c85` |
| [`254125.mp3`](https://cdn.freesound.org/previews/254/254125_3530854-hq.mp3) | clif_creates | [Harbor Ambience 1](https://freesound.org/people/clif_creates/sounds/254125/) | `d59316bc1e39d43cbdac7a0fad4c12083e91b27d6988e4626b0c224dcd8e917d` |
| [`583348.mp3`](https://cdn.freesound.org/previews/583/583348_9395330-hq.mp3) | Fission9 | [Rock Splash](https://freesound.org/people/Fission9/sounds/583348/) | `b782b47618a73a019ebc6a2925053e7cf8df70ce92eff3953667bb5c14971cbc` |
| [`843339.mp3`](https://cdn.freesound.org/previews/843/843339_16682330-hq.mp3) | loganzsound | [Concrete Breaks Several Denoised](https://freesound.org/people/loganzsound/sounds/843339/) | `62c99bed763b6c8cc7c5d75480dbf63ef35b628c7c4cc255dfbf4f71c150802f` |

## Prepare the pack

Verify the download hashes first. Use an empty output directory. FFmpeg 9.0.2 on Windows x64 produced the cuts below. For each row, change the input ID, first sample, exclusive end and output leaf. All offsets count stereo pairs **after** conversion to 48 kHz. Keep the stream selection, channel conversion and resampler settings unchanged.

```text
ffmpeg -nostdin -n -v error -xerror -threads 1 -filter_threads 1 -i 521590.mp3 -map 0:a:0 -vn -af "aresample=48000:ochl=stereo:osf=flt,atrim=start_sample=0:end_sample=168000" -ac 2 -ar 48000 -c:a pcm_f32le -threads 1 -f f32le stone.f32
```

| Cut | Download ID | First | End | Cut SHA-256 |
| --- | ---: | ---: | ---: | --- |
| `stone.f32` | 521590 | 0 | 168000 | `298ff6ba2a86c41b8342cc82fe7eeb9c5171c7b840625dab8388f4c46dff94be` |
| `planks.f32` | 521589 | 0 | 120000 | `1a8a7f4b73838efd47cc316a8e4ac053c61dbcec079cbb8d0599f56db730518f` |
| `steel.f32` | 698697 | 0 | 492000 | `47ef43d1b792ae035c0b513dfb339bcf3efa77a2791608f3445f475fb7bb233c` |
| `gate.f32` | 410560 | 0 | 216000 | `45536c4fac3548ee5917301621d5806cfbd9c63966e2430321a0b3882d688c3c` |
| `chain.f32` | 669695 | 0 | 312000 | `0a619e5d27e24ef94ea8e511347e73c05f04eb658437e29c89672252ab6f497e` |
| `latch.f32` | 760626 | 0 | 384000 | `da5d3d4706a9f656a23c9dcc4acdee58a7b09c61d177fb803225115c638acb22` |
| `plant.f32` | 221932 | 192000 | 720000 | `04319ad566fa14e2501bd5fe57de54cd99d3fcf0eacec8d862f6c67739917c79` |
| `wind.f32` | 796396 | 60000 | 1164000 | `121836da90a228e5ec4842e21a44710bf940498824f8477ee3230d8d26fb7ea9` |
| `surf.f32` | 530186 | 864000 | 2448000 | `dffa8f7de48692a01c27433dfb665e0eca5d1b4aa789b77614ef6dd54f367de9` |
| `harbor.f32` | 254125 | 96000 | 864000 | `73c2af632dbd450711f42e3e653e5584f08cfebffdb572405b350af817989e0a` |
| `splash.f32` | 583348 | 0 | 144000 | `a28174a2214a865f9b7d63831edbaf2b8941d2f4c99a87edf89a7c6d1d8e7e50` |
| `debris.f32` | 843339 | 0 | 408000 | `3d327001a9d398e4faa51cdf0dc802fc51cd62f3cd52072e4db06b9052578310` |

The [host](../pkg/verify/tide_sound.blood) bounds each read to the expected file size. The bank verifies the shape and SHA-256 of every headerless interleaved little-endian float32 L/R cut. A different decoder, resampler or preview revision can change the bytes. Investigate any mismatch before using a new pack.

## Review the prepared recordings

[Export the recorded route](../pkg/cli/README.md#export-recorded-sound) to verify the pack and review the shutter, pickup and bridge on a fixed timeline. The export needs no sound device. For interactive playback, use the [local Windows player](../pkg/desktop/README.md#enable-local-sound) with explicit sound permission.
