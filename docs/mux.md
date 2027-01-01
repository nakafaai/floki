# Mux and audit two camera movies

Use [MuxMovie](../pkg/interop/mux.blood) to package a drained Annex B stream and a stereo mix into one QuickTime MOV. Run it once per camera. Each movie has one progressive H.264 or HEVC track and one 48 kHz float PCM track. The cameras can differ in codec, dimensions, frame count, frame rate and end time. Finish both before accepting the pair. The generic `floki_interop.MovieMix` and `floki_interop.mux_movie(stream, mix)` helper builds a movie from a `MuxStream` and interleaved stereo samples with an edit origin and file limit, so hosts do not need their own mux wrapper. `floki_interop.verify_mov(bytes)` parses and strictly verifies the written MOV layout, sample tables, parameter set boxes, sample framing, clock coverage and payload digests offline.

The writer and [decode audit](../pkg/verify/mux.blood) are pure Blood. The host owns the encoder, decoder, file handles, persistence and promotion. No device or process is opened by either package.

## Consume a paired encoder report

On Windows, a Blood host calls [`floki_cli.mux_windows`](../pkg/cli/mux_pair.blood) with the original request, the successful report and two `MovieMix` values in stream order. Inside `pkg/cli`, the package-private `mux_apple` helper applies the same checks to an Apple encoder report for in-package tests; it is not exported to other Blood packages. Move the report and both mixes into the call. For a complete take use the default origins and supply the 48 kHz stereo `Pcm`. For an edit, carry the absolute frame and sample coordinates from the timeline. Set `file_limit` on each mix for the complete file, including its tables and audio.

On Windows, the [paired encoder diagnostic](nvenc.md#check-a-movie-pair) exercises this path with two test patterns, different codecs and exact stereo markers. It writes the movies and returns the digests of the verified files.

The [report checks](../pkg/gpu/encode_receipt.blood) validate the selected device, profile, packet count, drain status, total byte limit and per-picture fence or generation. A Windows lock status is diagnostic. An Apple report must confirm hardware for each stream and the exact requested input mode. A [Metal pair](videotoolbox.md#send-one-gpu-frame-to-both-codecs) must also show simultaneous sessions, one frame in flight per stream and matching IOSurface IDs at each frame. A serial retry is specific to the NV12 upload path. The adapters transfer the bitstreams into two movies together. If either fails there is no pair to write. Save any diagnostic metadata before transferring ownership. These checks cover consistency within a trusted host. They cannot authenticate the creator of a report or establish the quality of a decode.

## Prepare a camera

Start from the approved request and a successful, fully drained encoder report. Match both stream indices, extents, codecs, rates, frame counts and GOPs against that request. Check the producer's success and hardware flags where present. Require progressive, unreordered, limited-range BT.709 `yuv420p` and `annex-b` framing. Keep device diagnostics with the encoder report.

1. Copy the expected fields into `floki_interop.MuxView`. Select `.H264` or `.Hevc`. Set `first_frame` to the absolute frame where this clip begins, normally zero.
2. Build a `MuxStream` with that view, the camera's bytes, its `eos` flag and one `MuxPacket` per access unit in the original order. Copy `frame`, `offset`, `length`, `pts`, `dts`, `duration` and `idr` without retiming. The [Windows encoder](nvenc.md#consume-the-two-streams) uses these fields directly.
3. Obtain the absolute half-open audio interval from `view.sample_range()?`. Supply the corresponding interleaved left/right float32 samples. Count a stereo pair as one sample position. Preserve the mixer's actual start, sample rate and channel count. A nonfinite value, wrong origin, wrong format or one missing or extra pair fails the input.

This function takes ownership of a mix and a validated producer report projected into `MuxStream`. The limit includes the header, payloads and sample tables.

```blood
pub fn package_camera(move stream: floki_interop.MuxStream, move mix: floki_audio.Pcm,
    first_sample: u64, limit: u64) -> floki_interop.MuxMovie fails { floki_interop.MuxError } {
    let floki_audio.Pcm { channels, samples } = move mix
    let audio = floki_interop.MuxPcm {
        first_sample, sample_rate: floki_audio.SAMPLE_RATE, channels, samples: move samples,
    }
    floki_interop.MuxMovie.new(move stream, move audio, limit)?
}
```

To reuse the same mix for another codec, finish writing the first movie, call `movie.verify(stored)?` and check `floki_interop.verify_mov(stored)?`. Then call `floki_interop.MuxMovie.into_pcm(move movie)`. This consumes the movie and returns its original interleaved float32 vector without allocating or decoding samples. Save the absolute origin before consuming the movie. Only move the vector into another `MovieMix` if both views cover the same absolute sample interval. The next muxer validates that mix again.

## Keep both clocks exact

Video time units are `1 / fps_num` seconds, even for an unreduced rate. At local frame `i`, both timestamps equal `i * fps_den`. Duration is `fps_den`. The byte range starts exactly where the preceding one ended. The first offset is zero and the last range must consume the entire stream.

The [core clock](../pkg/core/clock.blood) projects absolute audio boundaries once. For frame `f`, the absolute first stereo pair is `floor(f * fps_den * 48000 / fps_num)`. Subtract the clip's first projected boundary to obtain movie-local sample positions. At 30000/1001 fps, the first six boundaries are 0, 1601, 3203, 4804, 6406 and 8008. A clip starting at frame 1 therefore owns 1602 pairs in its first frame. Never round a frame duration and repeatedly add it.

The [movie header](../pkg/interop/mux_mov.blood) uses the least common multiple of both track scales. Each track keeps its own duration, and the movie ends with the longer track. The difference is less than one audio sample. Within each picture interval, the earlier chunk starts first. Video wins exact ties. A demuxer may split one PCM chunk into smaller blocks.

## Write, interrupt and resume

For an in-memory output, create `std.bytes.Bytes.with_capacity(movie.size())` and call `movie.write(mut output)?`. A second call on the same complete file is idempotent. For staged output, use [parts](../pkg/interop/mux_write.blood) to keep a single scratch buffer.

1. Start at part 0. For every index below `movie.parts()`, call `movie.part(index, mut scratch)?`. Persist only the live bytes. Advance after the write succeeds.
2. Part 0 holds `ftyp` and the final `mdat` length. Each following picture part contains the picture and all its PCM. The last part contains `moov`. An interrupted write is a private prefix.
3. After a stop or a torn write, reconstruct the movie from the pinned input and call `movie.recover(partial)?`. It compares every retained byte, including a partial final part. Truncate the staging file to `keep` bytes and restart at `next`. A mismatch or extra suffix fails before any repair. Preserve such a file for diagnosis and retry from clean staging.
4. Reread the finished file. In memory, `movie.verify(stored)?` compares the entire file with a canonical replay and returns its SHA-256. For file-backed output use `movie.verify_parts(length)` with a comparator that checks every byte of each supplied part at its absolute offset. Both reject a truncated footer, even when a decoder can recover pictures.
5. Independently check the container with `verify_mov(bytes)` or [`verify_mov_source(length)`](../pkg/interop/container/mov.blood). The [film host](../pkg/film_host/movie.blood) hashes the file during replay and checks the parser's bounded reads against those block digests on the same handle. The parser reports the SHA-256 of each complete PCM chunk to the caller and returns the track digests after checking coverage.

## Stream a camera

For a long take, create [`MuxWriter.new(view, limit)`](../pkg/interop/mux_write.blood) once per output. Validate each encoder report against its request. For every picture, rebase the packet ordinal, Annex B offset and timestamps to the beginning of the movie. Keep the view and decoder configuration across GOP boundaries.

1. Call `writer.append(packet, unit, first_sample, samples, mut scratch)?` with just that packet's Annex B bytes and its exact interval of interleaved 48 kHz stereo float32 samples. The pair origin is absolute. Write the live scratch bytes to private storage in order. Discard the attempt on any input or write error.
2. After drain call `writer.finish(eos)?`. Keep the returned `MuxParts` separate from candidate storage. Check the original Annex B length and SHA-256 against the producer. Write the header, the exact saved media and the footer. Check the media length and SHA-256 on every replay. The header length can change by eight bytes, so it is only known at drain.
3. Sync, close, compare every stored byte with a fresh replay and run `verify_mov_source`. Bind the file identity, complete digest, clock, stream and PCM observations to the expected source before promotion.

The writer retains one NAL index per current picture and one table entry per frame. The final tables and host packet records grow with picture count. The [sparse tests](../pkg/interop/container/long_movie_tests.blood) exercise real headers and offsets above 4 GiB with an empty media region. A separate layout test places 360,000 picture intervals at 30000/1001 fps from frame 1. Its placement loop uses a preallocated table and a zero-allocation budget. These tests do not measure throughput or validate a full-length encode.

## Require independent evidence

Keep a trusted `floki_verify.MuxJob` outside candidate storage. Use a nonzero job ID, revision and attempt. Give each retry a fresh attempt. Its two ordered `MuxTarget` records bind the expected view, approved movie SHA-256, decoded video SHA-256 and exact PCM SHA-256. Obtain the video reference by independently decoding the approved elementary stream. Lossy encoding can change pixel values. Hash tightly packed 8-bit Y, U, V planes consecutively in display order. For PCM, hash interleaved little-endian float32 bytes, including the final sample and the sign of zero.

- Check `MuxTracks` against the decoder's observations. Use zero-based stream indices 0 and 1, exact tick scales, zero starts and full track durations. Supply stereo `pcm_f32le` with no resampling, clipping or channel remix.
- Call `MuxAudit.new(job, move movie, stored, tracks)?` with the actual staged bytes. Decode that same file completely. Send every picture to `audit.picture` with its observed packet DTS, decoded presentation stamp, keyframe flag, geometry, format, color and planar bytes. Send each audio block to `audit.audio` with the observed PTS, duration, pair count and bytes. Preserve order within each track. Any rejected callback invalidates the run.
- Call `MuxAudit.finish(move audit, eof, errors)?` only after draining both streams. A missing picture, missing tail, decoder error or digest mismatch prevents a proof. A successful `proof.index()` is a [cinema edit index](../pkg/cinema/edit_media.blood).
- Call [`mux_commit(current, proofs, first, second)`](../pkg/verify/mux_commit.blood) with exactly two ordered proofs and both reread files. Immediately before promotion, use `commit.verify(current, first, second)?` with the current job and actual bytes. If the job or files changed, discard the stale result. The host must coordinate the final storage transaction. `commit.record()` is a diagnostic JSON receipt. After a restart, call `MuxCommit.reopen(current, proofs, saved, first, second)` with fresh proofs and the original receipt bytes as a string. A missing, altered or truncated receipt fails. It cannot authorize a different job or replace either proof.

The host must supply truthful decoder observations and independently approved hashes. A caller that controls both the expected values and the candidate can make them agree.

## Profile and limits

- [Annex B framing](../pkg/interop/mux_annex.blood) accepts three- and four-byte start codes. The first picture and every GOP boundary must be IDRs. Each IDR carries SPS and PPS, plus VPS for HEVC. Additional IDRs are allowed. Keep one stable configuration throughout a camera. The [sample entries](../pkg/interop/mux_tables.blood) use `avc1` or `hvc1` with four-byte NAL lengths and out-of-band parameter sets. Audio uses QuickTime version 2 `lpcm`.
- The [header reader](../pkg/interop/mux_parameters.blood) supports progressive 8-bit 4:2:0 AVC Baseline, Main or High and HEVC Main with square pixels, explicit limited-range BT.709 signaling and no picture reordering. Use ordinary I and P pictures. Custom sequence scaling lists, AVC picture order type 1, HEVC open GOP access points and parameter changes are outside the profile. Header inspection does not decode entropy-coded slices.
- Use even dimensions from 2 through 8192 per side, 1 through 1,000,000 frames, GOP 1 through 10,000, 1 through 240 fps and a positive rate denominator at most 100,000. The common movie timescale must fit a positive signed 32-bit integer.
- The elementary stream and complete file are each limited to 1 GiB in memory or 64 GiB with `MuxWriter`. A caller can lower the file limit. The `mdat` header expands to 16 bytes if the short size would exceed 32 bits. Each track switches from `stco` to `co64` if a chunk starts above 4,294,967,295. Audio `stts` and `stsz` counts still limit the movie to 4,294,967,295 stereo pairs. Each access unit is limited to 64 MiB and 4096 NALs. Each parameter set fits 65,535 bytes. At most 4,194,304 payload NALs can be indexed per movie. Budget separately for source bytes, PCM, frame and NAL indices, the final sample tables, scratch space and any in-memory output or decoder storage.

## Focused checks

With Blood 0.0.30 and the locked packages available, select only the mux tests.

```sh
blood --frozen check pkg/interop pkg/verify
blood --frozen --read-only-store test pkg/interop/mux_tests.blood pkg/interop/mux_annex_tests.blood pkg/interop/mux_recovery_tests.blood pkg/interop/container/long_movie_tests.blood pkg/interop/container/mov_tests.blood pkg/verify/mux_tests.blood pkg/verify/mux_failure_tests.blood --engine vm --timeout 90
```

The [diagnostic access units](../pkg/interop/mux_tests.blood) encode flat YUV planes, with two GOPs per camera and no music. For independent validation, decode both the elementary streams and the resulting MOVs with a software decoder. Compare every decoded byte, packet timestamp, sync point, color field and track end. Seek to frame 3 and compare the last three pictures again. Device behavior requires a separate authorized run.
