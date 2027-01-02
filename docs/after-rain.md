# After Rain

A keeper of a forest spring crosses a flooded clearing at dusk. Six steps disturb the pool. The keeper crouches to lift a split cup fungus, watches the luminous gills open and turns as a gust carries the spores away. An oil wick burns on the bank. All shapes, materials, movement and sound are procedural.

Use this ten-second take for CPU simulation, optical sampling and offline checks. The functions below need Blood 0.0.30 and propagate `floki_core.FlokiError`. The [camera transport](indirect.md) scans geometry per path. Start with a landmark or a narrow rectangle. A complete delivery needs a separate renderer budget, review of the moving pictures and sound, and verification of the encoded streams.

## Run the numeric check

Build [the CLI](../README.md#get-started) and run `./floki rain-audit`. It bakes the Reed take once, checks contact and conservation through the final tick, measures the light on the chin from both cameras at frame 225 and compares a continuous stereo mix to all 300 separately requested audio blocks.

The [report](../pkg/cli/rain_report.blood) includes the two receiver coordinates, the cap emission and the direct, indirect and volume differences in linear AP1. The source meter uses BS.1770-4 and checks a true peak ceiling of -1 dBTP. The audio digest covers little-endian interleaved float32 samples. Keep it with the scene seed for a later comparison. The check produces no movie and makes no measurement of a codec or display.

## Read one take

```blood
let film = floki_cinema.AfterRain.bake(.Reed)?
let check = floki_verify.rain_preflight(film)?
assert check.frames == 300 && check.steps == 6
let scene = floki_render.RainScene.new(film, 225)?
let uv = scene.locate(0, .Chin)?
let chin = scene.pick(0, uv)?
assert chin.part == .Chin
let portrait = scene.pick(1, scene.locate(1, .Lip)?)?
assert portrait.part == .Mouth
```

[AfterRain](../pkg/cinema/studies/after_rain/timeline.blood) retains the solved world. Choose `.Reed` for the 1.64 m performer or `.Cedar` for the 1.86 m build. The choice changes reach, proportions, contacts and skin tone. Reuse one bake and one [RainScene](../pkg/render/studies/after_rain/scene.blood) per presentation index for both views. The two lenses share the same eye position, subject, pose, liquid and gas. Each projects its own rays.

| Stream | Gate | Delivery extent | Example working extent |
| --- | --- | --- | --- |
| 0 | 43:30 | 3870 × 2700 | 430 × 300 |
| 1 | 9:16 | 1080 × 1920 | 180 × 320 |

The presentation rate is 30/1. Frame `i` owns solver ticks `[8i, 8i + 8)` at 240 Hz and stereo sample pairs `[1600i, 1600i + 1600)` at 48 kHz. Read the actual half-open intervals from `film.frame(i)?.clock`. No frame exists at the end boundary.

| Event | Tick | First sample per channel |
| --- | ---: | ---: |
| First heel lands on the bed | 200 | 40000 |
| The palm supports the cup | 1368 | 273600 |
| First close view, frame 210 | 1680 | 336000 |
| The cup releases spores | 1836 | 367200 |
| Silent lip closure cue | 2016 | 403200 |
| End | 2400 | 480000 |

`AfterRain.bake_shutter(.Reed, floki_cinema.Shutter { samples: 2 })?` retains an opening state plus two equally weighted taps in the centred 180° exposure. One to four taps are supported. Each optical time samples the containing solver tick, and the shutter stops at the edit. The default `bake` samples the opening alone. For a single inspection, `RainScene.solve(.Reed, 225, .None)?` replays from tick zero and retains only the requested state.

## Inspect lighting without a display transform

```blood
let gate = floki_cinema.rain_extent(0)?
let spot = floki_render.RainRect {
    x: (uv.x * gate.width.to_f64()).to_u32(),
    y: (uv.y * gate.height.to_f64()).to_u32(),
    width: 1, height: 1,
}
let look = floki_render.RainLook { samples: 2, candidates: 32, bounces: 4 }
let pair = floki_verify.rain_light_pair(scene, 0, gate, spot, .Chin, look)?
assert pair.count == 1 && pair.emission.length() == 0.0
assert pair.direct.y > 0.00001 && pair.indirect.y > 1e-8
```

This is a fixed numerical regression for the opening of frame 225 on the Reed take. Repeat it with stream 1, its own extent and a freshly located point. At `.Fruit`, select the `.Moss` surface and check for visible primary emission. A landmark projects the intended point. [Picking](../pkg/render/studies/after_rain/sample.blood) identifies the first surface on the opening centre ray. Use both checks to detect occlusion.

The [paired measurement](../pkg/verify/studies/after_rain/light.blood) holds the sky, wick, geometry, sample addresses, pupil and exposure fixed. It switches together the luminous gills, the cup's small area source, the bank colonies and the airborne spores. It rejects different opening hits and empty masks. For skin or chin it also rejects a primary source mixed into that pixel by motion or aperture sampling. Compare the mean differences in scene-linear AP1. `.y` is the green channel. Read `direct` and `indirect` separately. Visible emission, a primary gas integral or a single lighting interaction cannot establish a second bounce. This one-point comparison says nothing about convergence elsewhere.

- `RainLook {}` uses the amber break in the canopy, emission on, one centred lens sample, four path candidates and five bounces. `.Cloud` changes the sky and the two large disks. Lens samples and path candidates each accept 1 to 64, bounces accept 2 to 16. The reference starts with empty lighting histories.
- `scene.linear_tile(stream, extent, rect, look)?` reads up to 65,536 pixels in top-down row order. Supply absolute pixel coordinates, positive dimensions and an exact gate aspect. The raster limit is 16,777,216 pixels. Tiling does not reseed paths. A single sample uses the pixel centre and the pupil centre.
- `RainPixel.linear()` adds the four radiance terms once. `ap1()?` returns opaque float32 scene-linear AP1 for [compositing](compositing.md). `display(scene.camera().exposure_ev)?` applies the camera's −0.35 EV, converts to linear Rec.709, compresses luminance with `Y / (1 + Y)`, shortens out-of-gamut chroma toward grey and encodes the Rec.709 transfer. Keep these paths separate.
- `scene.rgba(stream, extent, look)?` packs opaque, top-down BT.709 RGBA8 with a stride of `4 × width` bytes. A host that needs display pixels can use this entry point. Do not apply a second exposure or transfer. The host owns delivery metadata, range conversion, encoding and muxing.

## Keep one continuous sound clock

Use [RainFoley](../pkg/verify/studies/after_rain/foley.blood) to read contiguous blocks. Keep one reader alive across the camera change. This example starts at zero.

```blood
let sound = floki_verify.RainFoley.new(film)?
let first = sound.read(floki_audio.SampleSpan { first_sample: 0, frames: 1600 })?
assert first.channels == 2 && first.frames()? == 1600
assert sound.next() == 1600
```

For a host that wants a complete stem, `floki_verify.rain_foley(film)?` returns interleaved float32 left and right, 480,000 pairs in total. Feed the same stem to both views. The source clock records wet entries, stone heel strikes, leaf drips, the scoop, cloth movement, wick crackle and the opening pod. Sub-tick crossings use the containing audio sample. The fixed listener hears impacts after propagation at 343 m/s. A low diffuse return, filtered wind and a power-dependent hiss continue through the cut. The first and last 30 ms have smooth gain ramps. The end boundary cuts the remaining tail.

The lip movement for the Indonesian word *pelan* uses authored phoneme intervals. The stem contains no spoken line, cloned voice or music. A silent timing exercise cannot verify synchronization to a recording.

## Check the take and a later delivery

1. Run [rain_preflight](../pkg/verify/studies/after_rain/preflight.blood) on the bake. It checks all opening clocks and exposure taps, both camera margins, the six wet steps, the scoop, palm support, spore release and lip closure. It rejects a heel, palm or planted slip error above one micrometre, a liquid volume residual above 10⁻¹⁰ m³ or a momentum residual above 10⁻⁶ N·s. The cloth, strand and combustion checks apply to this take. See `film.audit()` for extrema, water transfers, burned fuel and energy.
2. Keep the requested body, shutter, gate, look and a trusted source revision with the job. [RainHistory.accepts](../pkg/verify/studies/after_rain/history.blood) checks a proposed predecessor for the same nonzero revision, body, lamp, emission, extent, gate and shot. Change the revision on any other input change. The first frame, the cut and seeks with a missing predecessor reset history. This predicate does not validate ray visibility or supply a motion vector.
3. For each decoded output, build a [presentation index](../pkg/cinema/edit/media.blood) from its actual timestamps, per-picture durations and decoded sample count. Use a reduced timebase, a common presentation origin and exact 1/30 s durations. `floki_verify.rain_check_index(stream, index)?` rejects timing holes, an extra or missing sample, a wrong extent or a channel count other than two. Bind the real bytes and any missing ranges in an `EditReel`. [rain_conform(stream, reel)](../pkg/verify/studies/after_rain/conform.blood) checks all 300 original picture and audio requests through the edit engine. A proxy cannot stand in for the original. The host must still validate the contents of each decoded picture.
4. Instantiate [RainSoundReview](../pkg/verify/studies/after_rain/pcm.blood) with `new(film, 48000, order)?` and the decoder's actual `[.Left, .Right]` speaker labels. After removing priming and end padding, call `push(first_sample, decoded_pcm)?` in order. `finish()?` requires exactly 480,000 pairs. For lossless float PCM, require `exact()` on the report. For a lossy codec, inspect the first difference, unequal pairs, peak and RMS errors and the loudness and true-peak meter against a delivery policy fixed in advance. A correct count alone cannot detect swapped channels or a delayed waveform.
5. Check every decoded picture against independently approved output and review both moving takes at the intended size. Inspect the contact shadows, hair and cloth clearance, pool edges, the turn after the cut and the release of the spores. Numerical evidence does not establish visual realism, rights, device parity or release readiness.

## Model limits

- The [performance](../pkg/cinema/studies/after_rain/performance.blood) drives an articulated biped with breathing, contact solves, eye convergence and asymmetric facial controls. The neck uses weighted skinning. The facial surface, hairline, hands, sleeves and boots use procedural geometry. A separate pinned coat panel and four strand guides respond to wind, water and contact. Followers reuse the strand directors. The solver's collision shapes approximate the body. They do not guarantee clearance of every triangle.
- The [liquid](fluid.md) uses a 6 × 9 × 11 FLIP window with 20 cm cells. Boots and palm displace conservative packets and exchange surface film. Cloth has a separate initial moisture donor. Incoming drops follow a prescribed drag law. The optical sheet repacks each wet column from the bed up, preserving its liquid volume and momentum. Sloped patches drive both the medium and the visible top. Short capillary waves perturb the normals. The thin transmitting surface and bulk extinction approximate shallow water. They omit breaking waves, fully resolved spray and focused caustics.
- The [wick](../pkg/cinema/studies/after_rain/fire.blood) uses one ignition pulse, a metered fuel source, a small vented Pyro domain, a conducting wall and an incandescent volume. The sky is constant within each look. Two area sources represent openings in the canopy. Skin uses a local scattering slab and wet hair uses directional fibre scattering. These are authored material parameters. The gas, foliage and bioluminescent surfaces have no measured spectral reference.

For focused CPU regressions, use the [camera and water tests](../pkg/render/studies/after_rain/sample_tests.blood), [performance tests](../pkg/cinema/studies/after_rain/performance_tests.blood), [paired lighting tests](../pkg/verify/studies/after_rain/light_tests.blood), [audio tests](../pkg/verify/studies/after_rain/foley_tests.blood) and [conform tests](../pkg/verify/studies/after_rain/conform_tests.blood).
