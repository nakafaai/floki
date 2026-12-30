# Media verification

[Audit both camera movies](../../docs/mux.md#require-independent-evidence) through the last decoded picture and sample before accepting a pair.

Use [preflight](preflight.blood) to inspect a scene before producing media. The default profile requires four tension cues per part. Choose `preflight_with_profile(world, .Neutral)` for productions without a cue quota. Both profiles evaluate the shot clock, rooms, poses, framing and every authored audio cue. A missing measurement is distinct from a pass.

Use [After Rain](../../docs/after-rain.md#check-the-take-and-a-later-delivery) to check solver drift, missing presentation intervals and differences from the continuous stereo reference.

## Check the edit clock

Run `blood --frozen --read-only-store test pkg/verify/clock_properties_tests.blood` after the workspace check. The [clock properties](clock_properties_tests.blood) use the upstream `verify` test dependency. They compare 30000/1001 fps against exact 48 kHz sample boundaries, join adjacent partitions at fractional rates and recover sample offsets from Rainlight's speed ramps. Each test has a fixed seed and 512 trials.

## Bind a job to its output

1. At production time, call [capture_frame](identity.blood) on the render request and its top-down RGBA8 readback. Call `capture_mix` on the complete interleaved 48 kHz mono or stereo program. Keep the approved identity digests with the job, outside the delivery directory.
2. Select the required [frame and mix targets](profiles.blood) independently. A frame belongs to one part, shot, instant and extent. The time is relative to the part. At a cut, the new shot owns the boundary. The frame digest includes the manifest and decoded pixels. A mix covers all parts in order, including its channel layout, sample count and exact float32 bytes.
3. Call `verify_evidence` with the approved profile, PNG bytes, decoded PCM and original little-endian PCM bytes. Require `passed` and inspect the separate media results for diagnostics. A missing, extra or substituted file fails the job. A media match cannot override a failed scene check.

[File inspection](evidence.blood) alone measures quality. It cannot establish a relationship to an approved job. A digest supplied by the same party as the candidate proves neither approval nor rights. The [CLI guide](../cli/README.md#verify-against-a-trusted-job) shows the versioned job format.

Use the [ABBA benchmark guide](../../docs/benchmark.md) to review repeated measurements on one host. The offline checks bind build and workload pins, complete movie, interactive or asset evidence, resource intervals and independent review. Synthetic runs cannot establish a speedup.

The [desktop comparison](abba_desktop.blood) accepts 32,404 individual intervals for a 180-second 60 Hz run. Supply every measured stage and frame, including the final simulation tail. [Bounded decoding](abba_json.blood) checks vector lengths before allocation. [Native fixtures](abba_desktop_tests.blood) exercise the largest supported leg, full-width clock values and malformed records.

For [Rainlight frame comparisons](../../docs/benchmark.md#rainlight-frame-comparison), freeze the [frame records](abba_rainlight.blood) from independently approved images. Use `.Rainlight` with `.FrameRender { samples_per_pixel: 128 }` for a 128-sample study. Push each complete leg through `AbbaAudit`. The `.RenderReadback` metric sums the application intervals for the exact planned indices, including completed readback. Full movie, presentation and release checks remain separate. Run the [frame fixtures](abba_rainlight_tests.blood) with `blood --frozen test pkg/verify/abba_rainlight_tests.blood --engine native`.

Run `blood --frozen test pkg/verify` to exercise the CPU reference cameras, cut boundaries, PCM duration, channel swaps, offline Tide Tower package admission ([desktop.blood](desktop.blood), [tide_sound.blood](tide_sound.blood), [steam_package.blood](steam_package.blood)) and policy checks. Both leaf program roots (`pkg/cli` and `pkg/desktop`) share these verification modules directly without depending on each other.

## Physics case plans and evidence

Use [torture_case](torture_plan.blood) for one exact ID or `torture_catalog()` for all 160 recipes in order. The families cover cloth, tetrahedral solids, ocean and vessel coupling, vehicles, 2D islands, rigid piles and effects. Each row specifies the setup and drive, lattice dimensions, contact group count, clock and first event window. Ticks start at one. Both ends of the window are inclusive. The release tick marks removal of the drive. The [catalog tests](torture_plan_tests.blood) check the family boundaries and the largest workloads.

Freeze the initial mesh or state bytes, contact assignments, solver parameters, independent reference and build before collection. Bind their digests in `TorturePlan`. Keep the SHA-256 of the canonical Blood JSON from `plan.digest()` with the approving party. A matching recipe does not establish that a solver ran. The position and depth ceilings scale with lattice pitch and use millimetres. Strain and relative errors are fractions. Check convergence independently before approving a reference.

Use the [independent geometry checks](torture_metrics.blood) on linearly moving primitives in a common metre frame within 10 km of the origin. Filter adjacent primitives and permitted contacts separately. The swept tests conservatively count touches, including coplanar contact, with a 0.1 nanometre separation margin. An unresolved interval fails verification. Use `swept_clearance_m` for moving point pairs. For sphere contact evaluate `sphere_face_clearance_m` on every candidate triangle at the sampled instant and convert its signed gap with `penetration_mm`. A clear vertex does not rule out face penetration. Use `signed_volume_m3` with original world coordinates to preserve tetrahedron orientation. The [controls](torture_metrics_tests.blood) include clear endpoints with an intervening crossing.

Collect one column per entry of `torture_metrics(family)` in order. Each column has one value per tick. The wheel order is front left, front right, rear left, rear right. Each wheel has signed longitudinal and lateral forces in newtons, a longitudinal slip ratio, a lateral slip angle in radians, load in newtons and a stop error count. Supply an independent `TortureBand` for each column. Discrete counts and tick values must match exactly. Other errors may reach the approved absolute bound in the metric's units plus the case relative fraction times the reference magnitude. The position ceiling also caps the absolute error of displacement, recovery and drift in millimetres. Pin drift and silhouette error are themselves residuals, so both measured and expected values must fit that ceiling. Zero references remain in the absolute distribution only. Quantiles use nearest ranks.

The [receipt API](torture_receipt.blood) checks one case and backend at a time.

1. Prepare `TortureReference` from independent evidence. Pin the exact per-tick counts, topology, event, seam, byte length, metric bands and optional bit-exact state hashes. The event field marks the first occurrence once. A tear needs a changed topology at that tick and a separate no-tear control. For device paths pin the complete kernel schedule, group count, sentinel input and independently expected output. Use `reference.digest()` as the plan's reference pin.
2. Call `TortureAudit.new(plan, approved_sha256, reference)`. For each attempt start a fresh `TortureTrace`. Feed each decoded tick and its corresponding raw state slice into `trace.push(tick, state)`. Concatenate slices in tick order for `state.bin`. The trace hash covers canonical Blood JSON for each tick followed by a single LF, including the last tick. Preserve this framing in `trace.bin`. Hash the canonical array of columns for `quality.json`.
3. Record cold preparation and warm-up before the measured ticks on a monotonic host clock in nanoseconds. CPU ticks must fit CPU solve spans. Device ticks use submission and completion times, with the readback tied to the exact state bytes. Record upload, wait and readback separately. Only calibrated counters may produce device spans. An unavailable clock leaves that distribution absent. Verification, rendering and encoding have separate stages. Full wall time includes cold preparation and warm-up.
4. Bind the independent `review.json` to `run.digest()` for the canonical `run.json`. Check the reviewer and control artifacts through a trusted channel. Call `audit.push(run, move trace, quality, review)` in ordinal order starting at zero. Retain every failed attempt and its failure count. A failed series cannot yield statistics. Call `TortureAudit.finish(move audit)` after all planned repeats. The report includes raw stage distributions, memory peaks and error distributions per attempt.
5. Use `check_torture_matrix` on all 480 accepted reports to check unique coverage and matching geometry and parameters across backends. A digest binds data but cannot authenticate a collector or prove kernel coverage. Inspect the captured operations, raw states and independent controls before approval. The [receipt tests](torture_receipt_tests.blood) exercise the schema offline. They supply no device measurements or comparative speed claims.

## Deterministic CPU/GPU frame profiler

[FrameProfiler](profiler.blood) records hierarchical per-lane scopes (`CpuMain`, `CpuWorker(u32)`, `GpuGraphics`, `GpuAsyncCompute`, `GpuCopy`) with nanosecond timestamps, exact exclusive self-time vs inclusive-time accounting, fail-closed validation on mismatched or unclosed zones, GPU pass queue-latency correlation (`record_gpu_pass`), and memory/VRAM counters (`ProfileCounter`).

Completed frames are stored in a bounded ring buffer (`FrameProfileSnapshot`) supporting exact nearest-rank percentile summaries (`min`, `p50`, `p95`, `p99`, `max`, `mean` via `zone_stats` and `frame_stats`), frame-budget violation detection against 120 FPS (`8.33 ms`), 60 FPS (`16.67 ms`) or per-zone limits (`detect_budget_violations`), and canonical Chrome Trace Event Format JSON export (`export_chrome_trace_json`) for `chrome://tracing` and Perfetto.

Run `blood --frozen test pkg/verify/profiler_tests.blood` to verify nested self-time invariants, stack error rejection, percentile accuracy, budget alerts, ring-buffer wraparound and Chrome Trace JSON decoding.
