# Review an ABBA benchmark

Use [floki_verify](../pkg/verify/abba/harness.blood) to compare two builds on one host. The library reads observations supplied by a host. It opens no device, starts no timer and runs no platform integration. The [CLI bench command](../pkg/cli/README.md#render-on-a-supported-device) measures submission through readback of one prepared frame. A benchmark in this guide also needs the workload, full output, resource trace and an independent review.

## Freeze the comparison

1. Save a trusted `AbbaPlan` before collecting data. Use `origin: .Fixture` for generated inputs, rehearsal logs and tests. Reserve `.Recorded` for an actual capture whose provenance the reviewer can establish. Use a separate plan per host, device and workload.
2. Pin each `AbbaBuild` to a full source revision, build recipe, executable and deployment artifact. Include compiler, standard library, lock, flags and shader inputs in the recipe. A and B need distinct executable and artifact hashes.
3. In `AbbaWorkload`, pin the collector, machine, device, driver, environment, scene and profile. Include source assets, camera, seed policy, input tape, clock calibration, power mode, warm-up, quality thresholds, denoising, codec, color space and fallback rules as applicable. Preserve any [scene and media gates](../pkg/verify/README.md) with the profile. A profile change starts a new comparison.
4. Calculate `output_sha256` using `approved.digest(workload)?` on an independently approved [AbbaOutput](../pkg/verify/abba/output.blood). Keep the plan and the review outside the collector's output. Supply observed workload and build pins with every leg. A supplied hash binds bytes. Authentication of people, devices and logs is the host's responsibility.
5. Call `plan.check()?`. Use 3 to 16 complete blocks. Number the legs from zero across the entire experiment. Collect **A, B, B, A** in that order in each block. Give every leg its own raw log and `log_sha256`. Keep the original logs and measured files for the reviewer.

Digest fields use lower-case SHA-256 hex. Zero and the digest of empty input are reserved. A full 40-digit lower-case Git object ID is also valid for `source_revision`. The time and size limits below describe the review format. They are independent of any performance target.

## Choose a workload

| Slice | Profile | Required evidence on each leg |
| --- | --- | --- |
| [Station](station.md) | `.PathTrace` or `.Npr` | Survey at 1290 × 900, Joint at 540 × 960, 240 pictures each and 384,000 stereo pairs per view. The release starts at frame 120. |
| [After Rain](after-rain.md) | `.PathTrace` or `.Npr` | Two native views at 3870 × 2700 and 1080 × 1920, 300 pictures each and 480,000 stereo pairs per view. The cut starts at frame 210. |
| [Rainlight](rainlight.md) | `.FrameRender` | One to eight named 1920 × 1080 frames. Each leg repeats the complete ordered frame set, sampling, shutter, camera and decoded RGBA8 output. |
| [Game runtime](../pkg/verify/README.md#game-benchmarks-and-title-independent-parity) | `.Interactive` | A 1920 × 1080 title-independent reference route over 180 seconds, 10,800 logic ticks, 43,200 physics steps, two respawns, one completion, matching replay and restored schema-2 save state, plus confirmed presentations. |
| Asset and rig sync | `.Sync` | Twelve unique managed objects in three groups, target readbacks, rig bind and motion, repeat application, atomic conflict and restoration. |

### Movies

The [movie checks](../pkg/verify/abba/movie.blood) use two views in stream order 0, 1. Both need every decoded picture from zero through the last index. Call `AbbaPicture.capture(index, extent, rgba)?` on tightly packed top-down RGBA8 before scaling. Hash the pixels without timestamps or padding. Reuse of any pixel digest across the two moving views fails, including a nonadjacent repeat. The approved sequence digest also detects swapped pictures whose indices have been relabeled. Intentional holds require a different policy.

Use `AbbaView.from_decoded(stream, extent, move pictures, scene_sha256, pcm)?` on each complete decoded view. Supply interleaved float32 left and right at 48 kHz after trimming priming and end padding. Both tracks must have the same decoded digest. The host checks packet and presentation timing, synchronization, speaker mapping, color, loudness, peak and visual quality independently. For After Rain use the [delivery checks](after-rain.md#check-the-take-and-a-later-delivery). A digest does not replace decoding or review of motion and sound.

For path tracing, select 40 or more distinct increasing frame indices. Include the first and last frame, both sides of the cut and at least one frame in every eighth of the take. Include other difficult frames in the frozen profile. Use 3 to 8 distinct seeds. For NPR use every frame per pass and at least 600 measured samples over at most 8 distinct seeds. In either profile, submit the ordered `AbbaSample` records in seed order, then frame order. Each records the start and ready times of the agreed unit of work. Leave `input_ns` and `present_ns` at zero. The timing sample never reduces decoded coverage.

### Rainlight frame comparison

Use the [Windows DXR camera](rainlight.md#render-a-frame) for one fixed set of indices. For example, freeze frame 100 at 1920 × 1080, 128 samples per pixel and seed 12743127. This measures application time for those frames on this host. It cannot establish GPU-only time, movie throughput, real-time presentation at 60 fps or release readiness.

The [frame binder](../pkg/verify/abba/rainlight.blood) accepts 1 to 8 strictly increasing indices in 0 through 239. Use one sample budget throughout the study, a power of two from 1 through 128. A lower budget requires its own reference and plan. Both build recipes, executable digests and deployment artifact digests must differ between A and B. Use 3 to 16 complete blocks. Keep a separate, authenticated reference outside both timed builds. Never take the first run as approval.

#### Freeze the approved inputs

The [offline reader](../pkg/cli/dispatch/abba.blood) takes single-record files. Use Blood 0.0.30 `std.json.encode` order, compact UTF-8 without a BOM, no extra keys and no whitespace except an optional final LF or CRLF. Include default fields. File pins cover **every byte on disk**, including any terminator. Canonical trace encoding strips that terminator. Keep 64-bit integers exact. A host that converts them through a binary64 JSON number will damage the clock bits.

Use these object fields in the listed order. SHA-256 values are lower-case hex strings. Counts, indices, bit patterns and nanoseconds are unsigned integers.

| Record | Ordered fields |
| --- | --- |
| `approval.json` | `workload, a, b, reviewer_sha256, limits, blocks, approved`. The last field is an ordered array of `AbbaFrame`. The file limit is 16 KiB. |
| `workload` | `origin, slice, profile, scene_sha256, profile_sha256, host_sha256, device_sha256, driver_sha256, environment_sha256, collector_sha256`. Use `"Rainlight"` and e.g. `{"FrameRender":{"samples_per_pixel":128}}`. Reserve `"Recorded"` for actual host observations. Keep rehearsal inputs at `"Fixture"`. |
| Each build | `source_revision, build_sha256, binary_sha256, artifact_sha256`. Include the instrumented build, compiler, flags, lock and shader evidence in the recipe. |
| `limits` | `max_cpu_permille, max_gpu_permille, max_disk_permille, max_range_permille, max_temp_mc, max_temp_range_mc, min_free_ram_mib, min_free_vram_mib, min_free_disk_mib, max_interval_ns, clock_error_ns, max_spread_bps, min_change_bps`. See [defaults and units](#record-time-and-load). |
| `AbbaFrame` | `picture, extent, seed, samples_per_pixel, exposures`. The extent is `{"width":1920,"height":1080}`. Each element of `exposures` is an `AbbaExposure`. |
| `picture` | `index, bytes, rgba_sha256`. Decode the approved PNG to exactly 8,294,400 top-down, tightly packed RGBA8 bytes. Hash only these bytes. Each distinct index must have a distinct digest. The same index must match exactly on every replay. |
| `AbbaExposure` | `screen_bits, simulation_bits, sample_start, samples, lens_sha256`. Use the unsigned binary64 bits of each clock in seconds. Use the actual lens at that exposure. |

Use `device_sha256 = SHA256(std.json.encode(receipt.adapter))` on the approved device. Include the adapter identity, shader admission policy, shutter, camera, sample schedule, warm-up and comparison boundary in the frozen profile and environment. Authenticate the executed binaries, submitted shaders, timer and sensor evidence independently. The offline checks do not prove which hardware generated a file.

At budget `p`, use one stratum below 8, two below 32 and four otherwise. For stratum `j` of `k`, start at `j × (p / k)` and use `p / k` samples. At frame `i`, compute `x = clamp((abs(i - 105) - 21) / 13, 0, 1)` and `d = 0.20 + 0.20 × x × x × (3 - 2 × x)`. The screen time is `(i + 0.2 + d × ((j + 0.5) / k - 0.5)) / 30`. The second clock uses [rainlight_clock](../pkg/cinema/studies/rainlight/study.blood) on that exact value. Compare both by bit pattern.

Hash [camera rows 2 through 5](../pkg/gpu/film/host/rows.blood) as 16 little-endian binary32 words in row order. Append each xyz triple and its fourth value in turn, `eye, half_tan`, `forward, focus`, `right, aperture`, then `up, +0.0`. Use the independently approved lens digest for each stratum. An image receipt without camera or timing evidence cannot supply a measured leg.

An earlier independently approved PNG can still provide the reference pixels. Establish the exact shutter and lens records separately from a reviewed reference build, before timing A or B. For an instrumented reference, copy the ordered `exposures[j].sampling` objects from its independently checked receipt. Never substitute camera data from a measured leg.

Place only the approved PNGs named `<index>.png` in `trusted`. The following PowerShell invocation checks them against the supplied attributes and writes a canonical `AbbaPlan` before collection. Retain the approved plan hash independently.

```powershell
$plan = & .\floki.exe abba plan approval.json trusted
if ($LASTEXITCODE -ne 0) { throw "Invalid approval" }
[IO.File]::WriteAllText("$PWD\plan.json", $plan, [Text.UTF8Encoding]::new($false))
$planPin = (Get-FileHash -LiteralPath .\plan.json -Algorithm SHA256).Hash.ToLowerInvariant()
```

The plan contains `workload, a, b, reviewer_sha256, output_sha256, limits, blocks, frames, seeds, presentations`. The last three fields are the approved index list, `[12743127]` and `0`. The [output digest](../pkg/verify/abba/output.blood) hashes the concatenation of UTF-8 `floki.abba.output.v1/`, JSON slice, JSON profile, scene hex, profile hex and canonical output JSON, with no separators added. The output record is `views, route, sync, objects, rainlight` with the first four values `[], null, null, []` and the ordered frame records last. An empty `rainlight` field is omitted for failed slots and all earlier profiles.

#### Collect and replay

On an authorized Windows host use an independent monotonic collector. Freeze the sensor and warm-up policy first. Capture every invocation in a fresh directory, including failed attempts. For a single frame, these are the first four measured invocations after setup, shown without the host's surrounding load recorder. Repeat the order twice more for three blocks. A trusted collector must supply the actual readings and observed pins.

```powershell
& .\A\floki.exe rainlight render .\A\shaders .\originals\0 100 1920 128 --enable-hardware 0
& .\B\floki.exe rainlight render .\B\shaders .\originals\1 100 1920 128 --enable-hardware 0
& .\B\floki.exe rainlight render .\B\shaders .\originals\2 100 1920 128 --enable-hardware 0
& .\A\floki.exe rainlight render .\A\shaders .\originals\3 100 1920 128 --enable-hardware 0
```

Keep the [producer receipt](../pkg/cli/rainlight/command.blood) and original PNG. The producer uses `std.perf.now_ns()` on both sides of sensor allocation, simulation, submission, synchronous readback, resolve and print. The application interval ends before output locking and PNG encoding. The separate `write` span includes PNG encoding, round-trip verification and storage. Measure launch, preparation, warm-up, waits and final validation in leg wall time. Use the same monotonic nanosecond epoch as the producer, calibrate cross-process agreement and bound the clock error. Never infer a GPU timer or subtract a guessed launch overhead.

Make `legs` a closed directory with just the ordinal subdirectories `0` through `4 × blocks - 1` in decimal without leading zeroes. Inside each directory put only these files.

| File | Contents |
| --- | --- |
| `journal.log` | Unique, nonempty original host observations, up to 16 MiB. Keep collector provenance, actual build identities, launch and sensor records. A journal cannot also serve as independent review evidence. |
| `raw.json` | Up to 128 KiB. The fields are `ordinal, journal_sha256, receipts`. Hash the full journal bytes. Embed each original producer `receipt.json` object in frame order in the array, retaining the exact canonical JSON. |
| `<index>.png` | Each corresponding original frame, up to 16 MiB. Use a regular file per index. The reader decodes every image on both passes. |
| `run.json` | Up to 12 MiB. Supply canonical `AbbaRun` in field order `ordinal, arm, workload, build, log_sha256, quality, start_ns, warm_until_ns, end_ns, spans, loads, samples, output`. Use `"A"` or `"B"`, the observed workload and build, and the SHA-256 of the entire `raw.json` file. |

For each measured frame copy the producer's `sample` to `samples` in order. Its fields are `index, seed, start_ns, ready_ns, input_ns, present_ns`. The last two must be zero. Build each observed frame from the actual decoded `picture`, receipt `raster`, `sample.seed`, `samples_per_pixel` and the ordered `exposures[j].sampling` records. Never fill these from the expected output. Both the receipt and the decoded PNG must agree. For a failed slot with no trace, keep the journal, raw log and run, no PNGs, empty receipts and the [failure shape](#replay-the-evidence).

Each span has `stage, start_ns, end_ns`. Start `"Read"` at leg start and finish it by `warm_until_ns`. After warm-up use one `"RenderReadback"` span per sample from its start to ready time, then the producer's exact `"Write"` span. Finish the last `"Validate"` at leg end. Load fields are `start_ns, end_ns, cpu_permille, gpu_permille, disk_permille, temp_mc, free_ram_mib, free_vram_mib, free_disk_mib, throttled`, ending with a boolean. Cover the entire wall interval, including gaps between spans.

```powershell
& .\floki.exe abba trace plan.json legs --plan-sha256 $planPin
& .\floki.exe abba review plan.json legs review.json evidence.bin --plan-sha256 $planPin --trace-sha256 $tracePin --review-sha256 $reviewPin
```

The first pass emits `AbbaReport` with `trace_sha256`, diagnostics and `Quarantined` and exits 1. A separate reviewer checks the originals, coverage, positive controls and injected defects and independently confirms the [trace formula](#replay-the-evidence). Obtain `$tracePin` and the complete review file's lower-case SHA-256 `$reviewPin` through that trusted channel. The 2 KiB canonical `review.json` fields are `reviewer_sha256, trace_sha256, evidence_sha256, quality, reviewed_runs, positive_controls, passed_controls, injected_defects, detected_defects`. Use the measured judgment and counts. Only `"Match"` with complete successful controls can pass. The second pass reopens the inputs and prints the bound report. Invalid files or pins fail. A quarantined report exits 1. Syntax errors exit 2.

Supply the independent reviewer's original nonempty evidence file (up to 64 MiB) as `evidence.bin`. The reader verifies its exact SHA-256 against `evidence_sha256`. Keep the reviewer, file and pins independent of the collector. Authenticate the sources through a trusted channel. Blood 0.0.30's cryptographic implementation is unaudited.

Read `stats.metric = "RenderReadback"` as the sum of `ready_ns - start_ns` for exactly the planned frames per leg. Inspect `stats.legs` for wall, warm-up, active stage durations and individual work distributions. Inspect both arm distributions and `paired_ns` before interpreting a reviewed verdict. A fixture never confers a speedup.

### Interactive route

The [title-independent game parity harness](../pkg/verify/game/route.blood) and interactive host record a raw timing trace and reopen the schema-2 save. Plan the count before launching. A timing trace alone does not establish a recorded comparison. Keep the pinned builds, calibrated clock, external load samples and independent review with the run. Use the complete [desktop stage intervals](../pkg/verify/abba/desktop.blood) and the corresponding `sample` from every frame. A 60 Hz plan over 180 seconds has 10,800 presentations and 32,404 spans. Never thin the run or replace separate active periods with one continuous span.

Call `AbbaRoute.capture(world, saved)?` on the completed `ParityWorld` and its actual schema-2 save bytes. It reopens the save, runs the reference route and checks the input tape and state bytes. Keep the 60 Hz logic and 240 Hz simulation independent of the display. Set `presentations` to the planned number of completed presentations, from 600 to 32,768. Leave `frames` and `seeds` empty. Use the same presentation contract in every leg.

For each confirmed presentation, record the ordinal, zero seed, input acquisition, work start, ready and actual presentation times. Keep work starts and completions in strictly increasing order. Cover the entire 180-second interval after warm-up, with a completion within one second of each end. The report separates ready time, queue delay, input-to-present and gaps between presentations. A simulated tick, scene packet or submitted buffer cannot confirm a display event.

### Asset and rig sync

Use `AbbaOutput.sync` with `objects` in the approved order. Use the canonical [stable ID](../pkg/core/identity.blood) hex for each object and group numbers 0, 1, 2. Capture normalized target readbacks. Position error must be at most 10 millistuds and rotation error at most 100 millidegrees. Keep the rest binding and a distinct motion readback. The target digest should bind the authorized destination, owner and source asset set.

The first application must change the managed scope. A second application of the same input must change nothing and upload nothing. A conflicting batch must report a conflict without changing the applied state. Restore the original snapshot and compare the user-owned property before and after the exercise. Keep timing sample and seed lists empty. This audit consumes receipts. Permission, publication, target execution, streaming and rig fidelity require separate external evidence.

## Record time and load

Use one monotonic nanosecond clock across all legs. Record `start_ns < warm_until_ns < end_ns` for each one. The cold interval includes setup and warm-up. Measure work after that interval. Wall time runs from the first input read through the final validation, including cold work, waiting and storage. Legs must not overlap. The format bounds a leg at seven days and each load interval at 60 seconds. The interval count may impose a tighter bound.

[Stage spans](../pkg/verify/abba/trace.blood) have positive duration and arrive in start order. Begin with `.Read` at the leg start. End a `.Validate` span at the leg end. The general limit is 4,096 spans.

- Movies require `.Simulate`, `.Device`, `.Transfer`, `.Encode`, `.Mix`, `.Mux` and `.Write`. Record `.Bake` and `.Acceleration` when used.
- Rainlight requires one `.Read`, one `.RenderReadback` and `.Write` pair per planned frame, then one `.Validate`. Keep these spans disjoint and in order.
- GameRuntime requires `.Simulate`, `.Device`, `.Present` and `.Write`. For more than 4,096 spans use the [complete desktop sequence](../pkg/verify/abba/desktop.blood). The initial read ends by warm-up. Every sample has a simulation span starting at the measured work start, an adjacent device span ending at readiness, and a presentation span from actual submission to confirmed display. The next acquisition follows that display. Finish with one simulation tail after the 180-second interval, a write and an adjacent validation. This allows exactly `3 × presentations + 4` spans, up to 98,308. Retain the gaps between stages.
- Asset sync uses exactly `.Read`, `.Apply`, `.Repeat`, `.Conflict`, `.Rollback`, `.Validate` in sequence without overlap.

The report measures the union of active spans for each stage. If device work runs from 4 to 7 ms and from 6 to 9 ms, its active duration is 5 ms. Other stages can share that time. Adding the stage totals would overstate elapsed time.

Provide 2 to 4096 consecutive `AbbaLoad` intervals covering each whole leg with no gaps or overlaps. Record peak background CPU, GPU and disk use in parts per thousand, peak temperature in millidegrees Celsius, minimum free RAM, device memory and disk in MiB, and any throttling. Document the sensor and memory accounting in the environment. If a required sensor is unavailable, retain the incomplete run. Never substitute a guessed value.

Choose `AbbaLimits` before measurement. The defaults cap background CPU, GPU and disk at 150, 100 and 150 parts per thousand. Their observed ranges across the study must each stay within 50. Temperature must stay at or below 85 °C with a range at most 5 °C. Minimum free RAM, device memory and disk are 2048, 256 and 1024 MiB. The default maximum load interval is one second. Supply a positive calibrated `clock_error_ns`. A timeout, missing measurement or failed operation belongs in the raw log.

## Replay the evidence

For typed inputs, call `floki_verify.review_abba(plan, runs, .None)?` to obtain an unreviewed trace digest. Have a separate reviewer check the trusted reference, originals, quality, logs, positive controls and injected defects. Bind the independent evidence digest and judgment to that trace in an `AbbaReview`. The reviewer must be the one named in the plan, distinct from the collector. All planned runs must be covered, all positive controls must pass and every injected defect must be caught.

The [streaming API](../pkg/verify/abba/review.blood) also accepts one typed record at a time. This example reads canonical JSON strings already supplied by the host. A file reader can release each row after `push`.

```blood
priv fn compare(plan_text: str, rows: [str], review_text: str)
    -> floki_verify.AbbaReport fails { floki_core.FlokiError } {
    let plan = floki_verify.AbbaPlan.decode(plan_text)?
    let audit = floki_verify.AbbaAudit.new(plan)?
    for row in rows { audit.push(floki_verify.AbbaRun.decode(row)?)? }
    let review = floki_verify.AbbaReview.decode(review_text)?
    floki_verify.AbbaAudit.finish(move audit, .Some(review))?
}
```

Use `std.json.encode` with the [record types](../pkg/verify/abba/harness.blood) in Blood 0.0.30. Bound reads before allocation to 16 KiB per plan, `plan.run_byte_limit()` per run and 2 KiB per review. The [decoders](../pkg/verify/abba/json.blood) check row counts and byte limits before building the timing vectors and reject noncanonical encodings. The general run limit is 12 MiB. Only a complete extended desktop sequence can exceed it. Allow 432 bytes per presentation for one sample and three spans, plus 1.5 MiB for loads and metadata, up to 15 MiB in total. Keep the larger of that allowance and the general limit.

Strip any line terminator outside the record. The trace hashes the UTF-8 bytes of `floki.abba.trace.v1`, a line feed, the encoded plan, then a line feed and the encoded run for each ordinal, with no trailing newline. A change to a threshold, span or load sample invalidates the review.

A failed, skipped or partial capture still occupies its ordinal. Preserve its pins, unique log and quality. For an unavailable trace, set all three timestamps to zero and supply empty spans, loads, samples and output. Those runs prevent comparison. An invalid shape, wrong pin or broken order raises `floki_core.FlokiError`. An audit that rejects a push cannot be resumed. Keep the original records and diagnose the failure.

## Interpret the result

- Check the embedded `plan`, bound `review`, `issues`, per-run `quality` and `failed_runs`. Missing or unbound reviews leave `review` empty. Incomplete coverage, mismatches, ambiguous judgments, load changes and timing drift prevent a speedup. `.Quarantined` keeps usable diagnostics. `.Fixture` means a reviewed synthetic exercise passed the checks.
- [Statistics](../pkg/verify/abba/stats.blood) retain leg order, sample counts, extrema, nearest-rank p50, p95 and p99 and the midpoint median. For movies and sync the comparison uses wall time. For GameRuntime it uses the p95 work-to-ready interval in each leg. Rainlight compares the sum of its measured application intervals. A reduced ready cost says nothing about total export time or the speed of a fixed-duration route.
- Each block contributes `A0 - B1` and `A3 - B2`. For example, synthetic times of 100, 80, 81 and 102 ms give differences of 20 and 21 ms. One block is insufficient. Inspect every pair, both distributions, the median paired difference and the sample size. These describe the observed range without a statistical confidence guarantee.
- By default each arm's range must stay within 3% of its minimum. The ranges must be disjoint. The gap must exceed both observed spreads and four times the clock error, and reach at least 2% of A's minimum. For a sum of `n` Rainlight intervals, require a gap strictly above `4 × n × clock_error_ns`. A candidate ready-time improvement also requires no increase in paired p95 or p99 input latency, p99 present gap or worst present gap.
- Only a fully reviewed `.Recorded` comparison can yield `.Faster` or `.Slower`. Only `.Faster` supplies `speedup`, the ratio of the two arm medians for the reported metric. Keep the result scoped to this host, build pair, profile and reference. Exact decoded equality is deliberately conservative. A perceptual comparison between vendors or lossy outputs with different decoded bytes needs its own review protocol.

Run the [fixture](../pkg/verify/abba/fixture_tests.blood), [record](../pkg/verify/abba/json_tests.blood), [review](../pkg/verify/abba/review_tests.blood), [timing](../pkg/verify/abba/trace_tests.blood), [movie](../pkg/verify/abba/movie_tests.blood) and [route and sync](../pkg/verify/abba/output_tests.blood) tests from the workspace with the locked packages available.

```sh
blood --frozen test pkg/verify/abba/fixture_tests.blood pkg/verify/abba/json_tests.blood pkg/verify/abba/desktop_tests.blood pkg/verify/abba/review_tests.blood pkg/verify/abba/trace_tests.blood pkg/verify/abba/movie_tests.blood pkg/verify/abba/output_tests.blood pkg/verify/abba/rainlight_tests.blood pkg/cli/dispatch/abba_tests.blood --engine native
```
