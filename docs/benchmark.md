# Review an ABBA benchmark

Use [floki_verify](../pkg/verify/abba.blood) to compare two builds on one host. The library reads observations supplied by a host. It opens no device, starts no timer and runs no platform integration. The [CLI bench command](../pkg/cli/README.md#render-on-a-supported-device) measures submission through readback of one prepared frame. A benchmark in this guide also needs the workload, full output, resource trace and an independent review.

## Freeze the comparison

1. Save a trusted `AbbaPlan` before collecting data. Use `origin: .Fixture` for generated inputs, rehearsal logs and tests. Reserve `.Recorded` for an actual capture whose provenance the reviewer can establish. Use a separate plan per host, device and workload.
2. Pin each `AbbaBuild` to a full source revision, build recipe, executable and deployment artifact. Include compiler, standard library, lock, flags and shader inputs in the recipe. A and B need distinct executable and artifact hashes.
3. In `AbbaWorkload`, pin the collector, machine, device, driver, environment, scene and profile. Include source assets, camera, seed policy, input tape, clock calibration, power mode, warm-up, quality thresholds, denoising, codec, color space and fallback rules as applicable. Preserve any [scene and media gates](../pkg/verify/README.md) with the profile. A profile change starts a new comparison.
4. Calculate `output_sha256` using `approved.digest(workload)?` on an independently approved [AbbaOutput](../pkg/verify/abba_output.blood). Keep the plan and the review outside the collector's output. Supply observed workload and build pins with every leg. A supplied hash binds bytes. Authentication of people, devices and logs is the host's responsibility.
5. Call `plan.check()?`. Use 3 to 16 complete blocks. Number the legs from zero across the entire experiment. Collect **A, B, B, A** in that order in each block. Give every leg its own raw log and `log_sha256`. Keep the original logs and measured files for the reviewer.

Digest fields use lower-case SHA-256 hex. Zero and the digest of empty input are reserved. A full 40-digit lower-case Git object ID is also valid for `source_revision`. The time and size limits below describe the review format. They are independent of any performance target.

## Choose a workload

| Slice | Profile | Required evidence on each leg |
| --- | --- | --- |
| [Station](station.md) | `.PathTrace` or `.Npr` | Survey at 1290 × 900, Joint at 540 × 960, 240 pictures each and 384,000 stereo pairs per view. The release starts at frame 120. |
| [After Rain](after-rain.md) | `.PathTrace` or `.Npr` | Two native views at 3870 × 2700 and 1080 × 1920, 300 pictures each and 480,000 stereo pairs per view. The cut starts at frame 210. |
| [Tide Tower](tide-tower.md) | `.Interactive` | A 1920 × 1080 reference route over 180 seconds, 10,800 logic ticks, 43,200 physics steps, two respawns, one completion, matching replay and restored state, plus confirmed presentations. |
| Asset and rig sync | `.Sync` | Twelve unique managed objects in three groups, target readbacks, rig bind and motion, repeat application, atomic conflict and restoration. |

### Movies

The [movie checks](../pkg/verify/abba_movie.blood) use two views in stream order 0, 1. Both need every decoded picture from zero through the last index. Call `AbbaPicture.capture(index, extent, rgba)?` on tightly packed top-down RGBA8 before scaling. Hash the pixels without timestamps or padding. Reuse of any pixel digest across the two moving views fails, including a nonadjacent repeat. The approved sequence digest also detects swapped pictures whose indices have been relabeled. Intentional holds require a different policy.

Use `AbbaView.from_decoded(stream, extent, move pictures, scene_sha256, pcm)?` on each complete decoded view. Supply interleaved float32 left and right at 48 kHz after trimming priming and end padding. Both tracks must have the same decoded digest. The host checks packet and presentation timing, synchronization, speaker mapping, color, loudness, peak and visual quality independently. For After Rain use the [delivery checks](after-rain.md#check-the-take-and-a-later-delivery). A digest does not replace decoding or review of motion and sound.

For path tracing, select 40 or more distinct increasing frame indices. Include the first and last frame, both sides of the cut and at least one frame in every eighth of the take. Include other difficult frames in the frozen profile. Use 3 to 8 distinct seeds. For NPR use every frame per pass and at least 600 measured samples over at most 8 distinct seeds. In either profile, submit the ordered `AbbaSample` records in seed order, then frame order. Each records the start and ready times of the agreed unit of work. Leave `input_ns` and `present_ns` at zero. The timing sample never reduces decoded coverage.

### Interactive route

The [Windows desktop player](../pkg/desktop/README.md#capture-the-reference-route) records a raw timing trace and reopens its actual save. Plan the count before launching. A timing trace alone does not establish a recorded comparison. Keep the pinned builds, calibrated clock, external load samples and independent review with the run. Use the complete [stage intervals](../pkg/desktop/stages.blood) and the corresponding `sample` from every frame. A 60 Hz plan over 180 seconds has 10,800 presentations and 32,404 spans. Never thin the run or replace separate active periods with one continuous span.

Call `AbbaRoute.capture(game, saved)?` on the completed game and its actual save bytes. It reopens the save, runs the reference route and checks the input tape and state bytes. Keep the 60 Hz simulation independent of the display. Set `presentations` to the planned number of completed presentations, from 600 to 32,768. Leave `frames` and `seeds` empty. Use the same presentation contract in every leg.

For each confirmed presentation, record the ordinal, zero seed, input acquisition, work start, ready and actual presentation times. Keep work starts and completions in strictly increasing order. Cover the entire 180-second interval after warm-up, with a completion within one second of each end. The report separates ready time, queue delay, input-to-present and gaps between presentations. A simulated tick, scene packet or submitted buffer cannot confirm a display event.

### Asset and rig sync

Use `AbbaOutput.sync` with `objects` in the approved order. Use the canonical [stable ID](../pkg/core/identity.blood) hex for each object and group numbers 0, 1, 2. Capture normalized target readbacks. Position error must be at most 10 millistuds and rotation error at most 100 millidegrees. Keep the rest binding and a distinct motion readback. The target digest should bind the authorized destination, owner and source asset set.

The first application must change the managed scope. A second application of the same input must change nothing and upload nothing. A conflicting batch must report a conflict without changing the applied state. Restore the original snapshot and compare the user-owned property before and after the exercise. Keep timing sample and seed lists empty. This audit consumes receipts. Permission, publication, target execution, streaming and rig fidelity require separate external evidence.

## Record time and load

Use one monotonic nanosecond clock across all legs. Record `start_ns < warm_until_ns < end_ns` for each one. The cold interval includes setup and warm-up. Measure work after that interval. Wall time runs from the first input read through the final validation, including cold work, waiting and storage. Legs must not overlap. The format bounds a leg at seven days and each load interval at 60 seconds. The interval count may impose a tighter bound.

[Stage spans](../pkg/verify/abba_trace.blood) have positive duration and arrive in start order. Begin with `.Read` at the leg start. End a `.Validate` span at the leg end. The general limit is 4,096 spans.

- Movies require `.Simulate`, `.Device`, `.Transfer`, `.Encode`, `.Mix`, `.Mux` and `.Write`. Record `.Bake` and `.Acceleration` when used.
- Tide Tower requires `.Simulate`, `.Device`, `.Present` and `.Write`. For more than 4,096 spans use the [complete desktop sequence](../pkg/verify/abba_desktop.blood). The initial read ends by warm-up. Every sample has a simulation span starting at the measured work start, an adjacent device span ending at readiness, and a presentation span from actual submission to confirmed display. The next acquisition follows that display. Finish with one simulation tail after the 180-second interval, a write and an adjacent validation. This allows exactly `3 × presentations + 4` spans, up to 98,308. Retain the gaps between stages.
- Asset sync uses exactly `.Read`, `.Apply`, `.Repeat`, `.Conflict`, `.Rollback`, `.Validate` in sequence without overlap.

The report measures the union of active spans for each stage. If device work runs from 4 to 7 ms and from 6 to 9 ms, its active duration is 5 ms. Other stages can share that time. Adding the stage totals would overstate elapsed time.

Provide 2 to 4096 consecutive `AbbaLoad` intervals covering each whole leg with no gaps or overlaps. Record peak background CPU, GPU and disk use in parts per thousand, peak temperature in millidegrees Celsius, minimum free RAM, device memory and disk in MiB, and any throttling. Document the sensor and memory accounting in the environment. If a required sensor is unavailable, retain the incomplete run. Never substitute a guessed value.

Choose `AbbaLimits` before measurement. The defaults cap background CPU, GPU and disk at 150, 100 and 150 parts per thousand. Their observed ranges across the study must each stay within 50. Temperature must stay at or below 85 °C with a range at most 5 °C. Minimum free RAM, device memory and disk are 2048, 256 and 1024 MiB. The default maximum load interval is one second. Supply a positive calibrated `clock_error_ns`. A timeout, missing measurement or failed operation belongs in the raw log.

## Replay the evidence

For typed inputs, call `floki_verify.review_abba(plan, runs, .None)?` to obtain an unreviewed trace digest. Have a separate reviewer check the trusted reference, originals, quality, logs, positive controls and injected defects. Bind the independent evidence digest and judgment to that trace in an `AbbaReview`. The reviewer must be the one named in the plan, distinct from the collector. All planned runs must be covered, all positive controls must pass and every injected defect must be caught.

The [streaming API](../pkg/verify/abba_review.blood) also accepts one typed record at a time. This example reads canonical JSON strings already supplied by the host. A file reader can release each row after `push`.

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

Use `std.json.encode` with the [record types](../pkg/verify/abba.blood) in Blood 0.0.25. Bound reads before allocation to 16 KiB per plan, `plan.run_byte_limit()` per run and 2 KiB per review. The [decoders](../pkg/verify/abba_json.blood) check row counts and byte limits before building the timing vectors and reject noncanonical encodings. The general run limit is 12 MiB. Only a complete extended desktop sequence can exceed it. Allow 432 bytes per presentation for one sample and three spans, plus 1.5 MiB for loads and metadata, up to 15 MiB in total. Keep the larger of that allowance and the general limit.

Strip any line terminator outside the record. The trace hashes the UTF-8 bytes of `floki.abba.trace.v1`, a line feed, the encoded plan, then a line feed and the encoded run for each ordinal, with no trailing newline. A change to a threshold, span or load sample invalidates the review.

A failed, skipped or partial capture still occupies its ordinal. Preserve its pins, unique log and quality. For an unavailable trace, set all three timestamps to zero and supply empty spans, loads, samples and output. Those runs prevent comparison. An invalid shape, wrong pin or broken order raises `floki_core.FlokiError`. An audit that rejects a push cannot be resumed. Keep the original records and diagnose the failure.

## Interpret the result

- Check the embedded `plan`, bound `review`, `issues`, per-run `quality` and `failed_runs`. Missing or unbound reviews leave `review` empty. Incomplete coverage, mismatches, ambiguous judgments, load changes and timing drift prevent a speedup. `.Quarantined` keeps usable diagnostics. `.Fixture` means a reviewed synthetic exercise passed the checks.
- [Statistics](../pkg/verify/abba_stats.blood) retain leg order, sample counts, extrema, nearest-rank p50, p95 and p99 and the midpoint median. For movies and sync the comparison uses wall time. For Tide Tower it uses the p95 work-to-ready interval in each leg. A reduced ready cost says nothing about total export time or the speed of a fixed-duration route.
- Each block contributes `A0 - B1` and `A3 - B2`. For example, synthetic times of 100, 80, 81 and 102 ms give differences of 20 and 21 ms. One block is insufficient. Inspect every pair, both distributions, the median paired difference and the sample size. These describe the observed range without a statistical confidence guarantee.
- By default each arm's range must stay within 3% of its minimum. The ranges must be disjoint. The gap must exceed both observed spreads and four times the clock error, and reach at least 2% of A's minimum. A candidate ready-time improvement also requires no increase in paired p95 or p99 input latency, p99 present gap or worst present gap.
- Only a fully reviewed `.Recorded` comparison can yield `.Faster` or `.Slower`. Only `.Faster` supplies `speedup`, the ratio of the two arm medians for the reported metric. Keep the result scoped to this host, build pair, profile and reference. Exact decoded equality is deliberately conservative. A perceptual comparison between vendors or lossy outputs with different decoded bytes needs its own review protocol.

Run the [fixture](../pkg/verify/abba_fixture_tests.blood), [record](../pkg/verify/abba_json_tests.blood), [review](../pkg/verify/abba_review_tests.blood), [timing](../pkg/verify/abba_trace_tests.blood), [movie](../pkg/verify/abba_movie_tests.blood) and [route and sync](../pkg/verify/abba_output_tests.blood) tests from the workspace with the locked packages available.

```sh
blood --frozen test pkg/verify/abba_fixture_tests.blood pkg/verify/abba_json_tests.blood pkg/verify/abba_desktop_tests.blood pkg/verify/abba_review_tests.blood pkg/verify/abba_trace_tests.blood pkg/verify/abba_movie_tests.blood pkg/verify/abba_output_tests.blood --engine native
```
