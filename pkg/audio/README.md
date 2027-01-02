# Programme audio at 48 kHz

`floki_audio` is a Pure Blood 48 kHz audio library for streaming WAV I/O, recorded-stem mixing, dialogue frame alignment, Foley/room/spatial rendering, BS.1770 loudness metering, speech alignment auditing, and modular DSP/HRTF/adaptive music blocks.

- **Capabilities (`package.blood`):** `caps: []` (zero filesystem, codec, sample-bank, or FFI requirements).
- **Dependencies:** `audio` (`.Blood`), `math` (`.Blood`), `floki_core`, `floki_graph`.
- **Clock contract:** absolute sample-frame indices per channel at 48 kHz; half-open spans count stereo frames once. Demonstration films require verified field recordings, Foley, and acoustic music with SHA-256 pins (no synthesized audio).

## Module map

| Area | Modules | Purpose |
| --- | --- | --- |
| Core PCM and WAV | [`pcm.blood`](pcm.blood), [`wav.blood`](wav.blood), [`channels.blood`](channels.blood) | `Pcm`, `MixGraph`, `Mixer`, `db_to_lin`, `pcm_blake3`, `WavStream`, `encode_wav`, `decode_wav`, `decode_wav_pcm`, `update_pcm_digest` |
| Field recordings | [`field.blood`](field.blood), [`field_edits.blood`](field_edits.blood), [`recordings.blood`](recordings.blood), [`wet_wick.blood`](wet_wick.blood), [`wick_edits.blood`](wick_edits.blood) | SHA-256-pinned `FieldSource.decode`, `mix_recording`, `field_track` (Spindrift/Cinder/Patina), `wet_wick_track` (Rainlight) |
| Dialogue, Foley, mastering | [`automation.blood`](automation.blood), [`dialogue.blood`](dialogue.blood), [`foley.blood`](foley.blood), [`foley_stage.blood`](foley_stage.blood), [`spatial.blood`](spatial.blood), [`stems.blood`](stems.blood), [`tension.blood`](tension.blood), [`mixer.blood`](mixer.blood), [`master.blood`](master.blood), [`meter.blood`](meter.blood) | `SampleSpan.from_frames`, `DialogueTake`, `FoleyPlan`/`FoleyStage`, `Spatializer`, `StemCursor`, `MasterAssembly`, BS.1770-4/Rev5 `ProgrammeMeter` |
| Signal chain and QA | [`signal/mix.blood`](signal/mix.blood), [`signal/master.blood`](signal/master.blood), [`signal/monitor.blood`](signal/monitor.blood), [`signal/analysis.blood`](signal/analysis.blood), [`signal/breaks.blood`](signal/breaks.blood), [`signal/holes.blood`](signal/holes.blood), [`signal/room.blood`](signal/room.blood) | `mix_and_master_full`, solo monitoring, two-stage 192-frame lookahead limiter, `run_bs1770_qa`, break/silence checks |
| Speech alignment | [`speech/align.blood`](speech/align.blood), [`speech/alignment.blood`](speech/alignment.blood), [`speech/lipsync_score.blood`](speech/lipsync_score.blood), [`speech/reconcile.blood`](speech/reconcile.blood), [`speech/speech_audit.blood`](speech/speech_audit.blood), [`speech/speech_track.blood`](speech/speech_track.blood) | Phone/word alignment reconciliation and lip-sync scoring against 48 kHz dialogue takes |
| DSP, HRTF, adaptive music | [`dsp/processors.blood`](dsp/processors.blood), [`dsp/graph.blood`](dsp/graph.blood), [`dsp/hrtf.blood`](dsp/hrtf.blood), [`dsp/music.blood`](dsp/music.blood) | `DspGraph`, `HrtfSpatializer`, `AdaptiveMusicSequencer` with deterministic `pcm_blake3` digests |

## Stream a PCM WAV

Use [`WavStream`](wav.blood) when total frame count is known: construct `WavStream.new(channels, bits, frames)` (mono/stereo, 16/24 bit), emit `stream.bytes()` for the 44-byte header, and append blocks of `1..=WAV_BLOCK_FRAMES` (4,096) frames via `stream.append(pcm)?` (consuming `stream.bytes()` before the next append). `stream.finish()?` checks completeness and returns `WavDigest` (`bytes`, `wav_sha256`, unquantized LE f32 `pcm_sha256`). Use [`update_pcm_digest`](channels.blood) across block boundaries.

- **Classic RIFF limit:** `WavStream` and `encode_wav(pcm, bits)` reject non-finite samples and cap length at `floor((2^32 - 38) / (channels * bits / 8))` frames (no RF64; odd byte lengths pad one zero).
- **Decoding ([`wav.blood`](wav.blood)):** `decode_wav(bytes)` decodes 16/24/32-bit signed PCM and 32-bit float RIFF/WAVE (including `WAVE_FORMAT_EXTENSIBLE`, pad bytes, and unknown chunks); `decode_wav_pcm(bytes)` yields a 48 kHz mono/stereo `Pcm`.

## Recordings, dialogue sync, and mastering

- **Field recordings:** [`FieldSource.decode`](field.blood) verifies SHA-256 on headerless 48 kHz interleaved f32 `[-1, 1]` cuts; [`mix_recording`](recordings.blood) places `RecordedCut` spans with `-1..1` pan and fade windows. Follow [film studies](../../docs/film-studies.md), [field recordings](../../docs/field-recordings.md), and [Rainlight credits](../../docs/rainlight-credits.md).
- **Dialogue alignment ([`automation.blood`](automation.blood), [`dialogue.blood`](dialogue.blood)):** Map display cuts with `SampleSpan.from_frames(rate, start_frame, end_frame)?` (at `30000/1001` fps, frame 31 owns `49,649..51,250`; projecting via solver ticks starts 49 samples early). Share speaker IDs with [`../rig/speech_track.blood`](../rig/speech_track.blood) and [`../cinema/speakers.blood`](../cinema/speakers.blood). Bind full decoded float PCM to `TakeTrace` before trimming and subtract codec priming/padding once.
- **Programme stems and checkpoints:** Schedule contacts via `contact_sample(tick, fraction)` (200 samples per 240 Hz tick), drive `StemCursor` in `Bus.index` order (`score`, `ambience`, `Foley`, `voice`, `tension`), and finalize in `MasterAssembly`. `StemCursor` rounds each bus to f32 before f64 summation so exported float stems reconstruct the pre-limiter master bit-for-bit via `reconstruct_stems` (never use quantized WAV stems). Clone stateful `Spatializer`/`FoleyStage`/`StemCursor` at shard boundaries and flush `Spatializer.tail_frames()` of silence.
- **Monitoring and BS.1770 metering ([`signal/mix.blood`](signal/mix.blood), [`signal/master.blood`](signal/master.blood), [`meter.blood`](meter.blood)):** `MonitorMix.solo(.Voice)` runs an independent limiter; the two lookahead stages delay dry takes by 384 frames (2 x 192). `measure_pcm(pcm, .Bs1770Rev4 | .Bs1770Rev5)` and `ProgrammeMeter` support 48 kHz C, stereo, 5.0, and 5.1 (400 ms windows, 100 ms hop, `-70 LKFS` / `-10 dB` gating, 4x 192 kHz true-peak interpolator; LFE excluded from loudness only). Re-measure decoded delivery files after lossy encoding.

## Modular DSP, HRTF, and adaptive music

The `dsp/` modules provide three zero-capability 48 kHz block processors (processing may allocate; measure host callback deadlines):

- **`DspGraph` ([`dsp/graph.blood`](dsp/graph.blood), [`dsp/processors.blood`](dsp/processors.blood)):** Kahn-validated acyclic stereo routing with RBJ biquads, fractional feedback delays (zero-delay wet gain `1 / (1 - feedback)`), 4x4 Hadamard FDN reverb, soft-knee compressor, brickwall limiter, and equal-power pan/mix buses.
- **`HrtfSpatializer` ([`dsp/hrtf.blood`](dsp/hrtf.blood)):** Spherical-head Woodworth-Schlosberg ITD (cubic Hermite delay), Brown-Duda head-shadow ILD, pinna notch/shelf, and air absorption.
- **`AdaptiveMusicSequencer` ([`dsp/music.blood`](dsp/music.blood)):** Sample-accurate BPM clock for vertical stem remixing (`Ambient`, `Tension`, `Chase`, `Stinger`) and horizontal transitions (`Immediate`, `NextBeat`, `NextBar`, `NextPhrase`). Interrupted fades start from the currently audible mix without resetting phase; `Next*` boundaries round exact binary BPM once (half-up) and reject `u64` clock overflow.

## Scope and verification

Room spatialization caps dimensions at 250 m/axis, pre-delay at 48,000 frames, diffuse decay at `480..192,000` frames, and six first-order image sources (no geometry tracing, diffraction, resampling, or lossy codecs).

```sh
blood --frozen test pkg/audio
blood --frozen test pkg/audio/dsp
```
