# Floki film demo

`floki_film_demo` is the workspace-member example film binary. It implements `floki_film_host.FilmShow` and the root `FilmDevice` layer in one executable and renders, verifies, delivers and audits `The Lantern Orrery`, a 30 second film at 30 fps, 1280 by 720, with deterministic stereo 48 kHz sound and exact rational clocks.

## Film

| Shot | Frames | Frames range | Reel | Scene |
| --- | ---: | --- | --- | --- |
| `SC01_WIDE` | 225 | 0 to 224 | `reel-one` | `terrace-wide`: low orbit and crane toward the armillary |
| `SC02_DETAIL` | 225 | 225 to 449 | `reel-one` | `ring-detail`: close tracking arc around the three conducting rings |
| `SC03_POOL` | 225 | 450 to 674 | `reel-two` | `pool-reflection`: low pass beside the water mirror |
| `SC04_RISE` | 225 | 675 to 899 | `reel-two` | `lantern-rise`: high pull back over the terrace at dusk |

The scene is rebuilt from the shutter instant alone. A tiled terrace carries a liquid basin, a stepped stone and brass plinth, three precessing conductor rings, orbiting emissive lantern crystals, corner pylons and floating candles. The camera, sun direction, sky and horizon temperature change continuously inside each shot. Every shot uses a 180 degree shutter and eight samples per pixel in one stratum.

The sound is an original deterministic procedural score: a slow four-partial pad with stereo drift and six chimes placed at the shot starts and reel changes. Every sample is a pure function of its absolute 48 kHz index, so frame chunks, the master WAV and arbitrary resumptions stay bit-identical. The repository carries no recorded takes for this package, so the score does not use recorded sound; replace `audio.blood` with recorded takes before treating this demo as a broadcast master.

## Files

| File | Role |
| --- | --- |
| `package.blood` | Workspace package manifest with explicit host capabilities and GPU FFI grants |
| `show.blood` | `ShowState`, spec, reels, scene cards, parameters, exposure, proof and the `FilmShow` layer |
| `scene.blood` | Deterministic mesh builders, camera paths, lighting and `demo_scene` |
| `audio.blood` | Deterministic stereo 48 kHz `demo_audio` |
| `main.blood` | Root `FilmDeviceLive` layer and `main` entry that calls `floki_film_host.run` |
| `film_demo_tests.blood` | Focused CPU tests for layout, clocks, scene admission, audio spans and proof |

## Build and run

From the Floki workspace root, build the demo binary with Blood 0.0.29. The example is a workspace member so local packages can hold the admitted GPU capabilities; generic packages never import it.

```sh
blood --frozen build floki_film_demo.main --target x86_64-pc-windows-msvc --emit exe --opt 3 --lto full -o out/film-demo.exe
```

The binary owns the runtime CLI. Offline commands need no device or optics:

```sh
out/film-demo.exe --lint
out/film-demo.exe --params
out/film-demo.exe --dump-layout
```

Prepare an `optics` directory with `floki shader-plan film dxil` and `floki study shaders` as documented in [docs/film-studies.md](../../docs/film-studies.md), then render on an explicitly enabled DXR adapter:

```sh
out/film-demo.exe --still 225 --width 960 --out still-225.png --optics optics --enable-hardware 0
out/film-demo.exe --render --out frames --cache cache --optics optics --enable-hardware 0
out/film-demo.exe --verify --frames frames
out/film-demo.exe --deliver --from frames --out delivery --codec both --gop 60 --qp 18 --enable-hardware 0
out/film-demo.exe --verify --deliver delivery
```

Use `--frames FIRST COUNT`, `--shot`, `--reel`, `--shard I/N`, `--cache DIR` and `--resume` to render partial selections or resume cached frames. Render and verify with the same `--set` overrides, for example `--set samples=4` on both commands.

## Tests

```sh
blood --frozen test pkg/film_demo/film_demo_tests.blood
```

The tests cover the 900-frame, four-shot, two-reel contract, exact 240 Hz tick and 48 kHz sample ranges, the 1280 by 720 transfer admission for representative exposures, deterministic camera and scene motion, bit-exact audio chunk joins across a reel boundary, master audio shape and proof failures.
