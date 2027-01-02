# Mux and audit two camera movies

Use [MuxMovie](../pkg/interop/container/mux/mov/movie.blood) to package a drained Annex B stream and a stereo mix into one QuickTime MOV. Run it once per camera. Each movie has one progressive H.264 or HEVC track and one 48 kHz float PCM track. The cameras can differ in codec, dimensions, frame count, frame rate and end time. Finish both before accepting the pair. The generic `floki_interop.MovieMix` and `floki_interop.mux_movie(stream, mix)` helper builds a movie from a `MuxStream` and interleaved stereo samples with an edit origin and file limit, so hosts do not need their own mux wrapper. `floki_interop.verify_mov(bytes)` parses and strictly verifies the written MOV layout, sample tables, parameter set boxes, sample framing, clock coverage and payload digests offline.

The writer and [decode audit](../pkg/verify/mux/audit.blood) are pure Blood. The host owns the encoder, decoder, staging and promotion. The audit borrows the decoder's open file and the promotion checks reopen staged paths with the verifier's existing filesystem grant. Neither package opens a device or starts a process.

## Consume a paired encoder report

On Windows, a Blood host calls [`floki_cli.mux_windows`](../pkg/cli/io/mux_pair.blood) with the original request, the successful report and two `MovieMix` values in stream order. Inside `pkg/cli`, the package-private `mux_apple` helper applies the same checks to an Apple encoder report for in-package tests; it is not exported to other Blood packages. Move the report and both mixes into the call. For a complete take use the default origins and supply the 48 kHz stereo `Pcm`. For an edit, carry the absolute frame and sample coordinates from the timeline. Set `file_limit` on each mix for the complete file, including its tables and audio.

On Windows, the [paired encoder diagnostic](nvenc.md#check-a-movie-pair) exercises this path with two test patterns, different codecs and exact stereo markers. It writes the movies and returns the digests of the verified files.

The [report checks](../pkg/gpu/dx/encode/receipt.blood) validate the selected device, profile, packet count, drain status, total byte limit and per-picture fence or generation. A Windows lock status is diagnostic. An Apple report must confirm hardware for each stream and the exact requested input mode. A [Metal pair](videotoolbox.md#send-one-gpu-frame-to-both-codecs) must also show simultaneous sessions, one frame in flight per stream and matching IOSurface IDs at each frame. A serial retry is specific to the NV12 upload path. The adapters transfer the bitstreams into two movies together. If either fails there is no pair to write. Save any diagnostic metadata before transferring ownership. These checks cover consistency within a trusted host. They cannot authenticate the creator of a report or establish the quality of a decode.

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

The [movie header](../pkg/interop/container/mux/mov/write.blood) uses the least common multiple of both track scales. Each track keeps its own duration, and the movie ends with the longer track. The difference is less than one audio sample. Within each picture interval, the earlier chunk starts first. Video wins exact ties. A demuxer may split one PCM chunk into smaller blocks.

## Write, interrupt and resume

For an in-memory output, create `std.bytes.Bytes.with_capacity(movie.size())` and call `movie.write(mut output)?`. A second call on the same complete file is idempotent. For staged output, use [parts](../pkg/interop/container/mux/mov/write.blood) to keep a single scratch buffer.

1. Start at part 0. For every index below `movie.parts()`, call `movie.part(index, mut scratch)?`. Persist only the live bytes. Advance after the write succeeds.
2. Part 0 holds `ftyp` and the final `mdat` length. Each following picture part contains the picture and all its PCM. The last part contains `moov`. An interrupted write is a private prefix.
3. After a stop or a torn write, reconstruct the movie from the pinned input and call `movie.recover(partial)?`. It compares every retained byte, including a partial final part. Truncate the staging file to `keep` bytes and restart at `next`. A mismatch or extra suffix fails before any repair. Preserve such a file for diagnosis and retry from clean staging.
4. Reread the finished file. In memory, `movie.verify(stored)?` compares the entire file with a canonical replay and returns its SHA-256. For file-backed output use `movie.verify_parts(length)` with a comparator that checks every byte of each supplied part at its absolute offset. Both reject a truncated footer, even when a decoder can recover pictures.
5. Independently check the container with `verify_mov(bytes)` or [`verify_mov_source(length)`](../pkg/interop/container/mux/mov/verify.blood). The [film host](../pkg/film_host/deliver/movie.blood) hashes the file during replay and checks the parser's bounded reads against those block digests on the same handle. The parser reports the SHA-256 of each complete PCM chunk to the caller and returns the track digests after checking coverage.

## Stream a camera

For a long take, create [`MuxWriter.new(view, limit)`](../pkg/interop/container/mux/mov/write.blood) once per output. Validate each encoder report against its request. For every picture, rebase the packet ordinal, Annex B offset and timestamps to the beginning of the movie. Keep the view and decoder configuration across GOP boundaries.

1. Call `writer.append(packet, unit, first_sample, samples, mut scratch)?` with just that packet's Annex B bytes and its exact interval of interleaved 48 kHz stereo float32 samples. The pair origin is absolute. Write the live scratch bytes to private storage in order. Discard the attempt on any input or write error.
2. After drain call `writer.finish(eos)?`. Keep the returned `MuxParts` separate from candidate storage. Check the original Annex B length and SHA-256 against the producer. Write the header, the exact saved media and the footer. Check the media length and SHA-256 on every replay. The header length can change by eight bytes, so it is only known at drain.
3. Sync, close, compare every stored byte with a fresh replay and run `verify_mov_source`. Bind the file identity, complete digest, clock, stream and PCM observations to the expected source before promotion.

The writer retains one NAL index per current picture and one table entry per frame. The final tables and host packet records grow with picture count. The [sparse tests](../pkg/interop/container/mux/long_movie_tests.blood) exercise real headers and offsets above 4 GiB with an empty media region. A separate layout test places 360,000 picture intervals at 30000/1001 fps from frame 1. Its placement loop uses a preallocated table and a zero-allocation budget. These tests do not measure throughput or validate a full-length encode.

## Make a fast-start MP4

For a file on disk, run [`floki film remux`](../pkg/cli/README.md#make-a-fast-start-mp4-from-an-approved-mov) with the approved MOV hash and a new MP4 destination. The CLI handles streaming, readback and publication. Use the APIs below for a custom host.

Start with the complete SHA-256 from the approved AVC MOV receipt. Keep it separate from candidate storage. For small files call [`floki_interop.remux_mov_bytes(bytes, expected_sha256)?`](../pkg/interop/container/delivery.blood). Each input and output must fit 1 GiB. For larger masters, provide a [`MovSource`](../pkg/interop/container/isobmff/window.blood) for the open file and use the streaming entry point.

1. Check the file identity, length and EOF on the same handle. Supply the exact length and the trusted lowercase hex digest to `floki_interop.remux_mov_source(length, expected_sha256)`. Its callback receives an absolute byte offset and a borrowed range. Write each range in order to a new private file. The converter pins each 64 KiB input block and checks every reread against the initial pass.
2. On error discard the output prefix. `MovDeliveryError.Master` carries the original parser or read failure. A wrong source digest, HEVC, incompatible clock, insufficient AVC level, wrong per-frame pair count, nonfinite sample and size overflow have separate errors. Output errors propagate to the caller.
3. Use the returned `MovDelivery` to check the source, video and PCM digests, dimensions, frame rate, frame count, stereo pair count and AAC packet count. Recheck source identity and EOF. Sync and reopen the output, compare the complete length and SHA-256 with `file_bytes` and `sha256`, then validate playback before promotion.

The input rate must reduce to a whole number from 1 through 240 that divides 48,000. Each PCM chunk must cover exactly one picture. A 30/1 or 30000/1000 master produces 1,000 ticks per frame at 30,000 Hz, with 1,600 stereo pairs per frame. A 30000/1001 master fails without rounding. The [30 fps delivery verifier](../pkg/interop/container/verify.blood) checks this specific output rate. For other accepted rates compare [parsed track times](../pkg/interop/container/isobmff/read.blood) against the original rational times.

The MP4 carries the full verified `avcC` record, four-byte NAL lengths, unchanged AVC samples and sync points, square pixels and limited-range BT.709. The [AAC-LC encoder](../pkg/interop/container/aac/plan.blood) targets 512 kbps and clamps finite input to the unit range. Its edit list skips 1,024 priming pairs and presents exactly the source interval. The coded track includes final padding. Check the one-packet preroll mapping with [`verify_aac_roll`](../pkg/interop/container/isobmff/priming.blood).

The streaming path accepts up to 64 GiB of MOV input. Pass 1 measures exact AAC packet sizes and stereo gains (2 bytes per packet, ~675 KiB at two hours) without emitting bitstreams; pass 2 replays MDCT and quantization directly with those gains while reusing one packet buffer, retaining a 2,048-pair PCM window, transform scratch, block pins (up to 32 MiB), track tables and the final header. Table memory grows with frame and packet counts. The version-zero AAC media duration allows up to 4,194,303 packets including priming and padding. The writer places `moov` before `mdat`, followed by one video chunk and one audio chunk. Large outputs use an extended `mdat` and a 64-bit audio offset when needed. The [delivery layout tests](../pkg/interop/container/delivery_tests.blood) also cover 216,000 video frames and 337,501 AAC packets across the 4 GiB `co64` boundary without materializing media bytes.

## Require independent evidence

Keep a trusted `floki_verify.MuxJob` outside candidate storage. Use a nonzero job ID, revision and attempt. Give each decode retry a fresh attempt. Its two ordered `MuxTarget` records bind the expected view and four independent SHA-256 values.

- Pin the approved decoder build and settings in `decoder_sha256`. Use the same deterministic encoding of that identity when reporting the actual decoder in `MuxTracks`.
- Pin the complete approved MOV in `file_sha256` after comparing it with the producer's canonical replay. Include all headers and the last byte of the footer.
- Obtain `yuv420p_sha256` by independently decoding the approved elementary stream. Lossy encoding can change pixel values. Hash tightly packed 8-bit Y, U, V planes consecutively in display order.
- For `f32le_sha256`, hash the approved interleaved little-endian float32 samples, including the final sample and the sign of zero.

1. Open a private, single-link regular file with `std.sys.Fs.open(path, .ReadNonBlockNoFollow)?`. Keep it immutable. Report the observed tracks with zero-based stream indices 0 and 1, exact tick scales, zero starts and full durations. Supply stereo `pcm_f32le` with no resampling, clipping or channel remix.
2. Call `MuxAudit.new(job, camera, fd, tracks)?` with the original camera request and the decoder's handle. The audit reads through EOF, compares the file digest, and runs `verify_mov_source` against pinned blocks. It checks the parsed clocks, sync samples and PCM chunk boundaries against the requested edit.
3. Decode that same file completely. Send every picture to `audit.picture` with its observed packet DTS, decoded presentation stamp, keyframe flag, geometry, format, color and planar bytes. Send each audio block to `audit.audio` with its observed PTS, duration, pair count and bytes. Preserve order within each track. The audit compares even partial PCM chunks against pinned file bytes before accepting a callback. Any rejected callback invalidates the run.
4. Call `MuxAudit.finish(move audit, eof, errors)?` after draining both streams. A missing picture, missing tail, decoder error or digest mismatch prevents a proof. A successful `proof.index()` is a [cinema edit index](../pkg/cinema/edit/media.blood). Close the borrowed handle on success or failure.
5. Call [`mux_commit(current, proofs, first, second)`](../pkg/verify/mux/commit.blood) with exactly two ordered proofs and the two staged **paths**. Immediately before each promotion attempt use `commit.verify(current, first, second)?`. Both calls reopen and hash each file in order and check its identity, length and EOF. Discard stale results if the job or either file changes. The host must coordinate the final storage transaction.
6. Save `commit.record()` as a version 2 diagnostic JSON receipt. After a restart call `MuxCommit.reopen(current, proofs, saved, first, second)` with fresh proofs for the active attempt, the original receipt bytes as a string and both paths. A missing, altered or truncated receipt fails. It cannot authorize a different job or replace either proof.

The audit keeps parsed track tables, presentation stamps and one 32-byte pin per 64 KiB block (32 MiB of pins at 64 GiB). It borrows decoder buffers. Pair verification needs one block at a time and retains neither file's payload. Budget separately for decoder memory.

The host must supply truthful decoder observations and independently approved hashes. A caller that controls both the expected values and the candidate can make them agree.

## Profile and limits

- [Annex B framing](../pkg/interop/container/codec/access_unit.blood) accepts three- and four-byte start codes. The first picture and every GOP boundary must be IDRs. Each IDR carries SPS and PPS, plus VPS for HEVC. Additional IDRs are allowed. Keep one stable configuration throughout a camera. The [sample entries](../pkg/interop/container/mux/mov/write.blood) use `avc1` or `hvc1` with four-byte NAL lengths and out-of-band parameter sets. Audio uses QuickTime version 2 `lpcm`.
- The [header reader](../pkg/interop/container/codec/avc.blood) supports progressive 8-bit 4:2:0 AVC Baseline, Main or High and HEVC Main with square pixels, explicit limited-range BT.709 signaling and no picture reordering. Use ordinary I and P pictures. Custom sequence scaling lists, AVC picture order type 1, HEVC open GOP access points and parameter changes are outside the profile. Header inspection does not decode entropy-coded slices.
- Use even dimensions from 2 through 8192 per side, 1 through 1,000,000 frames, GOP 1 through 10,000, 1 through 240 fps and a positive rate denominator at most 100,000. The common movie timescale must fit a positive signed 32-bit integer.
- The elementary stream and complete file are each limited to 1 GiB in memory or 64 GiB with `MuxWriter`. A caller can lower the file limit. The `mdat` header expands to 16 bytes if the short size would exceed 32 bits. Each track switches from `stco` to `co64` if a chunk starts above 4,294,967,295. Audio `stts` and `stsz` counts still limit the movie to 4,294,967,295 stereo pairs. Each access unit is limited to 64 MiB and 4096 NALs. Each parameter set fits 65,535 bytes. At most 4,194,304 payload NALs can be indexed per movie. Budget separately for source bytes, PCM, frame and NAL indices, the final sample tables, scratch space and any in-memory output or decoder storage.

## Focused checks

With Blood 0.0.30 and the locked packages available, use the native CPU engine. The file tests need host effects and the long edit exceeds the VM's byte budget.

```sh
blood --frozen check pkg/interop pkg/verify
blood --frozen --read-only-store test pkg/interop/container/delivery_tests.blood pkg/interop/container/codec_tests.blood --engine native
blood --frozen --read-only-store test pkg/interop/container/mux/mux_tests.blood pkg/interop/container/mux/mux_annex_tests.blood pkg/interop/container/mux/mux_recovery_tests.blood pkg/interop/container/mux/long_movie_tests.blood pkg/interop/container/mux/mov_tests.blood pkg/verify/mux/audit_tests.blood pkg/verify/mux/failure_tests.blood pkg/verify/mux/stream_tests.blood --engine native --timeout 90
```

The [stream audit tests](../pkg/verify/mux/stream_tests.blood) exercise the production block loop on a logical 1 GiB plus 31 bytes. They count offsets and check the short tail without storing or hashing a full-length movie. Small MOV fixtures exercise actual file hashing, parser and PCM rereads, pair verification and receipt retries. Decoder callbacks in these tests are controlled inputs.

The [diagnostic access units](../pkg/interop/container/mux/mux_tests.blood) encode flat YUV planes, with two GOPs per camera and no music. For independent validation, decode both the elementary streams and the resulting MOVs with a software decoder. Compare every decoded byte, packet timestamp, sync point, color field and track end. Seek to frame 3 and compare the last three pictures again. Device behavior requires a separate authorized run.
