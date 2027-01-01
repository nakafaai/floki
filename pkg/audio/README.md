# Programme audio at 48 kHz

Use absolute frame indices per channel. Half-open spans count stereo frames once. The existing `Pcm`, `MixGraph`, `FlokiMixer` and WAV APIs remain available. No filesystem, codec, sample bank or external audio dependency is required.

## Stream a PCM WAV

Use [WavStream](audio.blood) when the total frame count is known. Construct `WavStream.new(channels, bits, frames)` for mono or stereo at 16 or 24 bits. Write `stream.bytes()` immediately for the 44-byte header. For each successive block of 1 through `WAV_BLOCK_FRAMES` (4,096) sample frames, call `stream.append(pcm)?` and consume `stream.bytes()` before the next append reuses that storage. An odd data length gets a single zero pad in the last block. A zero-frame stream needs only the header.

`stream.finish()?` consumes the stream and fails if frames are missing. Its `WavDigest` gives the complete file length in `bytes`, the file hash in `wav_sha256` and the unquantized interleaved float32 little-endian hash in `pcm_sha256`. Use [update_pcm_digest](channels.blood) to hash a separate interval across block boundaries. The caller handles storage, I/O errors and publication.

The in-memory `encode_wav(pcm, bits)` shares the same header and sample conversion. Both paths reject nonfinite samples and require at most `floor((2^32 - 38) / (channels * bits / 8))` frames in classic RIFF. Neither writes RF64. The [byte fixtures](wav_tests.blood) cover both depths, padding, invalid blocks and size boundaries.

## Load the Tide Tower recordings

Follow the [credits and cut list](../../docs/tide-recordings.md) to prepare twelve verified stereo takes. Use [tide_recordings](../verify/tide_sound.blood) from a filesystem host or supply a bounded reader to [TideBank.load](tide_bank.blood). The reader gets the file name and expected pair count. The bank admits only the pinned cuts.

Create a [TideMixer](tide_mix.blood) from the current game. Render 800 stereo pairs at each successive 60 Hz wall boundary. The [listener](tide_scene.blood) faces game +Z at zero yaw. A grounded stride selects the [support material](../graph/game_support.blood) beneath the player. The quay, mill and lowered leaf carry stone, timber and steel respectively. The [contact mixer](tide_cues.blood) alternates feet and avoids each foot's previous recording. It keeps the last rotor position through pickup and waits for each lintel fragment to reach the ground.

Point contacts retain direction and travel delay at emission. Pressure falls with distance beyond one metre. Travel time uses 343 m/s rounded to the nearest sample. The [continuous layers](tide_beds.blood) crossfade recorded heads and tails at the original pitch. The [keeper's motor](tide_motor.blood) follows its moving hull. A solid wall or shutter between the motor and listener attenuates and filters the recording. The transition takes 100 ms. Low pipe rails leave the direct path open.

Recreate the mixer after a seek or reload. The [CPU replay](../cli/README.md#export-recorded-sound) measures the full programme and lists listening points.

## Mix recordings against a picture edit

Run `floki study patina plan` to inspect the [sources and principal event](field.blood) before a mix. The [shot guide](../../docs/film-studies.md) shows how the camera interval maps to stereo pairs and how to check a delivered master.

Use [FieldSource.decode](field.blood) with a trusted SHA-256 pin for a prepared field recording. Read exactly eight bytes per stereo pair at 48 kHz. The decoder accepts headerless interleaved little-endian float32 samples in the range from -1 to 1. It checks the complete cut before returning a `Pcm`. The host verifies the source licence and bounds each file read.

For *Spindrift*, *Cinder* and *Patina*, follow the [recording credits and preparation table](../../docs/field-recordings.md). Pass the cuts in `field_sources` order to [field_track](field.blood) for two premaster stems, a stereo master, a meter report and the featured contact position. Encode the five-second buses with `encode_wav(pcm, 24)`.

Use [mix_recording](recordings.blood) to add a cut to a stereo bus. In `RecordedCut`, `at` is the destination pair, `from_sample` is the source pair, and `frames` is the number of pairs. `level` is a linear multiplier before stereo balance. Pan from -1 on the left through 0 at the centre to 1 on the right. Optional attack and release lengths use the [cue window](automation.blood) and count pairs. The cut must fit completely on both sides. A bad input sample rejects the entire cut before the bus changes. Keep floating headroom until the assembled mix is mastered.

## Render water and wick Foley

Pass the [recordings](../../docs/rainlight-credits.md), thirteen edited contacts, wet sample and 240 shutter-averaged power values to [wet_wick_track](wet_wick.blood). It returns stereo ambience, Foley and score stems plus the limited eight-second master and its BS.1770-4 report. [The cut list](wick_edits.blood) uses 48 kHz stereo pairs throughout. The first and last pairs fade to zero. Measure the final codec decode independently.

Use recorded location sound, Foley and acoustic music for demonstration films. Keep a credit record and a digest for every input and stem. Generated diagnostics and oscillator tests belong in isolated verification runs.

## Match dialogue to a display cut

Use [SampleSpan.from_frames](automation.blood) with the [core rate](../core/clock.blood) and absolute display boundaries. At 30000/1001 fps, display frame 31 owns audio samples 49,649 through 51,250. Projecting via its first solver tick would start 49 samples early.

```blood
let rate = floki_core.RationalRate.new(30000, 1001)?
let block = floki_audio.SampleSpan.from_frames(rate, 31, 32)?
let voice = take.render(block)?
```

Use the [take](dialogue.blood) speaker ID for the [rig speech source](../rig/speech_track.blood) and [camera target](../cinema/speakers.blood). Count offsets from the first audible frame after priming. Keep the original decoded PCM for `pcm_digest`. If `dialogue.digest` fails, check the interleave order and whether the hash includes priming and padding. For `dialogue.duration`, subtract those frame counts once from the decoded length and compare with `window.span.frames`.

## Trace a voice transient

Keep all cues, room impulses and automation in [mix_and_master_full](signal/mix.blood). Set the request's monitor to [MonitorMix.solo(.Voice)](signal/monitor.blood) to hear the processed dialogue at the full programme's gain. The solo runs its own peak limiting, so its waveform can differ from the voice in the sum.

At 48 kHz the two [lookahead stages](signal/master.blood) delay the signal by 192 frames each. For an untrimmed dry take, subtract 384 and the cue's start frame from the output frame to find the corresponding source frame. Compare adjacent samples on the same channel.

[run_bs1770_qa](signal/analysis.blood) checks both the size of a step and how much it exceeds recent changes. Programme gain can bring an existing quiet step above the detector's absolute floor. The [monitor test](signal/monitor_tests.blood) compares a smooth signal with a planted step at the same gain settings. A flagged master still needs review.

## Rendering a programme

1. Schedule contacts with `contact_sample(tick, fraction)`. At 240 Hz a tick spans 200 samples. Preserve the physics event ID, impulse magnitude in newton-seconds, relative speed and contact area. Bind the caller's material number to a `FoleySurface` with `SurfaceBinding`.
2. Build each `FoleyPlan` using the project seed. For a dry mono source use `render_contacts`. For stereo use `FoleyStage.new` and feed the result to the Foley bus. Both require increasing sample order, increasing IDs at simultaneous onsets and globally unique event IDs. Add each hit to one route only. `MixGraph.events` still requests recorded material and tier matches.
3. Use `AcousticRoom.from_set` for set dimensions. Choose reflection and diffuse sends explicitly. Supply a listener path in floor-centred metres with Y up. Yaw zero looks along negative Z and positive yaw turns right. For an independent moving mono source use `Spatializer.new` with emitter position and occlusion keys. Feed continuous blocks through `render` and supply silence for gaps.
4. Schedule a `SoundBed` on a shared `TempoMap`. The tempo in quarter notes per minute and oscillator frequency integrate smooth curves from sample zero. Signature changes must fall on a bar line. Overlap matching cue shoulders for an equal-power crossfade. Identical correlated sources can add in level. Preserve headroom.
5. For dialogue, bind the original decoded float PCM to a `TakeTrace` before trimming. `DialogueTake.new` requires a speaker and event ID, bank version, permission reference, channel count, sample rate, matching PCM SHA-256, and an exact window after codec priming and padding. Authorization is checked by the host. A digest only verifies the submitted bytes.
6. Create `StemCursor.new()` at sample zero. Call `render` with block-local sources in `Bus.index` order (score, ambience, Foley, voice, tension). Pass existing shot cues on their absolute clock. Use zero samples inside missing buses and omit only trailing silent buses. Each present source spans the entire block. Supply the same full timeline of overlapping cues, including fade shoulders, at every cut. For `FlokiMixer.premix`, carry a `DialogueState.new()` through the consecutive blocks.
7. Save the five stereo float stems in `StemBlock.buses` before mastering. Append contiguous blocks to `MasterAssembly` and call `finish` once. It checks ordered reconstruction before accepting a block, limits the joined programme and meters it under the chosen edition. `stem_sha256` follows bus order and covers the complete pre-limiter streams. `pcm_sha256` covers the limited master. Both use interleaved little-endian float32 bytes.

`StemCursor` rounds each processed bus to float32 before summing in float64. This makes the exported floats reconstruct the master bit for bit via `reconstruct_stems`. The original `FlokiMixer.premix` retains its existing summation order. Small last-bit differences between these two paths are expected. WAV 16/24-bit delivery rounds and clamps samples. Do not use integer stems to prove exact float reconstruction.

## Checkpoints and edits

Independent dry renders evaluate oscillator phase and indexed noise from the programme clock. Stateful rendering needs a clone of the matching `Spatializer` or `FoleyStage`, plus `StemCursor`, immediately before a shard. Preserve that state through visual cuts. Restore a checkpoint from the same unedited prefix or replay that prefix. An arbitrary seek with zeroed delays loses the incoming tail.

`Spatializer.tail_frames()` bounds propagation, obstruction filtering, pre-delay and the full finite diffuse response. Feed that much silence after the last source sample. `FoleyStage.end()` gives a conservative absolute end including modal decay. The host chooses how much tail fits the programme and owns revision matching and checkpoint persistence. Assemble cores in time order. Re-run lookahead, residual trim and integrated loudness over the complete edited programme.

## Meter profiles

`measure_pcm(pcm, .Bs1770Rev4)` selects the delivery profile. Request `.Bs1770Rev5` separately and retain the labelled report. The compatibility `measure` function pins revision 4 and represents unavailable levels with negative infinity. A `MeterReport` uses absent values for unmeasurable levels. Use `ProgrammeMeter.new`, contiguous `push` calls from frame zero and `report` for streamed or multichannel data. The accepted interleave orders are C, L R, L R C Ls Rs, and L R C LFE Ls Rs. Incorrect labels are rejected. Label metadata cannot detect a mislabelled waveform.

The supported speaker profiles share the same arithmetic in [ITU-R BS.1770-4](https://www.itu.int/dms_pubrec/itu-r/rec/bs/R-REC-BS.1770-4-201510-S!!PDF-E.pdf) and [ITU-R BS.1770-5](https://www.itu.int/dms_pubrec/itu-r/rec/bs/R-REC-BS.1770-5-202311-S!!PDF-E.pdf). Annex 1 Tables 1 through 3 and equations 3 through 7 specify the filters, weights and gates. Each channel has its own two-stage K filter. Surround powers receive a factor of 1.41. LFE is excluded from loudness and included in peak and clip checks. Only complete 19,200-frame windows count, spaced 4,800 frames apart. First retain levels strictly above -70 LKFS. Then require levels strictly above both that floor and 10 dB below the retained power mean expressed in decibels.

Annex 2 supplies the four-phase interpolator used at 192 kHz. Flush the eleven remaining input steps and take the maximum across all channels, retaining the original sample peak as a conservative floor. No fixed-point attenuation is needed in float64. A peak is an estimate. Re-measure the final decoded file before applying delivery policy. Check the expected duration, channel layout, codec delay, loudness and clipping separately. `within_peak` checks only the ceiling and clipped samples.

## Scope

- The spatial renderer uses equal-power stereo speakers, nominal 343 m/s sound speed, inverse-distance pressure beyond one metre, fractional delay, a short occlusion filter and six first-order image sources. Positions and heading are sampled at emission. There is no measured HRTF, geometry tracing, diffraction or receiver-motion solve. The finite diffusion network is a sound-design model.
- The room supports dimensions up to 250 m each, pre-delay up to 48,000 frames and diffuse decay from 480 through 192,000 frames. Direct-only rendering permits zero decay. Peaks may exceed full scale before limiting.
- Foley coefficients are original approximations. The sound bed is a seekable carrier with gain and pulse automation. No melodies, recordings or third-party assets are bundled.
- The meter supports 48 kHz channel programmes through 5.1. Advanced layouts, object rendering and other editions are outside the implementation. No certification is claimed. See the [ITU revision history](https://www.itu.int/rec/R-REC-BS.1770/en) and [EBU test set](https://tech.ebu.ch/publications/ebu_loudness_test_set) for independent conformance work.
- The host owns delivery profiles, source permissions, decoder alignment and final container checks. This package does not resample or encode lossy formats.

Run `blood --frozen test pkg/audio` from the workspace root with Blood 0.0.30 and locked dependencies. The [dialogue tests](dialogue_tests.blood) split a take at a fractional frame boundary. The [programme test](programme_tests.blood) checks a continuous mix against five consecutive blocks, including the reconstructed stems and limited master.

## Modular DSP graph, HRTF spatializer and adaptive music

[DSP, HRTF and adaptive music](dsp_hrtf_music.blood) provides three 48 kHz Pure Blood block processors with zero capabilities and deterministic BLAKE3 block hashing (`pcm_blake3`). Processing can allocate buffers. Measure callback deadlines on the target host.

- **Modular DSP graph (`DspGraph`):** acyclic stereo routing graph validated with Kahn topological cycle detection, implementing RBJ Audio EQ Cookbook biquad filters (LowPass, HighPass, BandPass, PeakEq, LowShelf, HighShelf in Direct Form II Transposed), fractional feedback delay lines, 4x4 unitary Hadamard FDN reverberation with per-line RT60 gains and lowpass damping, peak/RMS soft-knee dynamics compression, hard brickwall stereo limiting, equal-power gain/pan and mix buses.
- **Binaural HRTF 3D spatializer (`HrtfSpatializer`):** listener-relative azimuth and elevation transform, Woodworth-Schlosberg spherical-head ITD with cubic Hermite fractional delay, Brown-Duda frequency-dependent head-shadow ILD filters, elevation pinna notch/shelf shaping and inverse-distance air absorption.
- **Beat-synced adaptive music sequencer (`AdaptiveMusicSequencer`):** sample-accurate 48 kHz tempo clock supporting vertical stem remixing (`Ambient`, `Tension`, `Chase`, `Stinger` with linear or equal-power crossfades) and horizontal transitions quantized to `Immediate`, `NextBeat`, `NextBar` or `NextPhrase`.

Delays below one sample interpolate the current input and previous stored sample, solving the current feedback contribution directly. At zero delay the wet gain is `1 / (1 - feedback)`. HRTF history covers the maximum lateral delay for the configured head radius and sound speed, including the Hermite interpolation taps.

When a section interrupts a fade, the next fade starts from the mix audible at the trigger sample. Each stem keeps playing at its current phase. Returning to a section that is still audible interpolates its existing stem gains to the requested gains and plays each stem once. Equal-power fades interpolate squared gains, so an unchanged gain stays constant. A zero-length section change switches immediately at the trigger. Stingers keep their own weight ramp.

`set_layer_weights` and transitions to the active section adjust the destination weights and stinger gain. A section fade already in progress keeps its captured starting gains. Setting the destination weights to zero immediately can leave the captured mix audible until that fade ends, including the contribution of a section being revisited.

Each `Next` grid chooses the first rounded sample strictly after the current sample. The sequencer uses the exact binary value of the supplied BPM and rounds each absolute boundary once, with half samples rounded up. Construction and block processing return `OutOfRange` if a required future beat, bar or phrase cannot fit the `u64` sample clock.

Run `blood --frozen test pkg/audio/dsp_hrtf_music_tests.blood` to verify RBJ filter attenuation, FDN decay stability, 4:1 dynamics compression, fractional delays, HRTF ITD/ILD cues, section and layer fades, fractional tempo boundaries and BLAKE3 determinism.
