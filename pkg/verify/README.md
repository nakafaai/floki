# Media verification

Verification reads files and reports findings using `.Fs` and `.Stdio`. Its [manifest](package.blood) forwards `allow_ffi` through the render dependency to the GPU driver. The verifier declares no native symbols.

The verifier declares file and terminal access in its [manifest](package.blood). File operations read evidence and publish validated outputs. Command reports use the terminal. The [film direction package](../film_show/README.md) has neither capability and does not depend on this verifier.

The [room check](preflight.blood) runs [`floki_graph.world.build_room`](../graph/README.md#build-a-room) twice, compares the results and reports the texture, prop and decal counts from the geometry audit.

[Audit both camera movies](../../docs/mux.md#require-independent-evidence) through the last decoded picture and sample before accepting a pair. Keep the approved `MuxJob` outside staging. Pin each camera request, decoder build and settings, complete MOV, decoded YUV and float PCM in that job.

Open each closed MOV for reading and pass the decoder's handle to [`MuxAudit.new(job, camera, fd, tracks)`](mux.blood). The audit borrows the handle, verifies the container against pinned 64 KiB blocks and checks every picture and PCM callback. It retains track tables, stamps and block digests. Close the handle after finishing or abandoning the audit. A rejected callback requires a fresh attempt.

Pass the two ordered proofs and staged paths to [`mux_commit`](mux_commit.blood). Call `commit.verify` again with the active job and paths immediately before promotion. Each call reopens and hashes the files one at a time. After a restart, `MuxCommit.reopen` requires fresh proofs and the exact version 2 receipt. The host owns the final storage transaction.

Use [preflight](preflight.blood) to inspect a scene before producing media. The current editorial policy requires no tension cues per part. Preflight evaluates the shot clock, rooms, poses, framing and every authored audio cue. A missing measurement is distinct from a pass.

Use [After Rain](../../docs/after-rain.md#check-the-take-and-a-later-delivery) to check solver drift, missing presentation intervals and differences from the continuous stereo reference.

## Check continuity before rendering

The [film host lint pass](../film_host/README.md#lint-before-rendering) runs on the CPU. For a direct check, create one [`floki_verify.kinematic.Track`](kinematic/continuity.blood) per stable entity and shutter phase with its ID and display rate in frames per second. Feed `step` consecutive absolute frame numbers, including hidden samples. Each callback receives the ID, frame, defect, measurement and threshold. Resolve `code.name()` and `code.fix()` when writing the report.

The four-slot ring compares positions in metres, forward directions on the unit sphere and effective opacity. A shot cut belongs to its incoming frame and restarts the motion history. Invalid inputs and gaps discard stale history. The following limits are editorial defaults.

| Finding | Measurement and trigger |
| --- | --- |
| `PopIn`, `PopOut` | Effective opacity goes between zero and at least 0.95 in one frame outside a cut. |
| `FadeCut` | A partial fade changes at a cut or jumps by more than 0.5 in a frame. |
| `Teleport` | Speed exceeds 120 m/s. |
| `Jump` | Constant-acceleration prediction misses by more than a quarter of the larger adjacent bounding diameter plus 120 m/s³ times the cubed frame duration. |
| `Snap` | The forward-vector angle exceeds π/3 radians in one frame. |
| `Jiggle` | Successive displacements reverse twice and all three lengths exceed both 1 mm and 1% of the larger adjacent diameter. |
| `ShutterStrobe` | Three alternating brightness changes of at least 0.10 from a darker level below 0.80 span a cycle of at least 3 Hz. Holds count toward the period. Rapid cuts can also flash. |
| `NonFinite`, `InvalidSample` | A non-finite value or invalid input domain counts as one error against a zero allowance. |
| `WcagContrast` | The [overlay check](kinematic/wcag.blood) linearizes display sRGB and compares the unrounded [WCAG 2.1 ratio](https://www.w3.org/TR/WCAG21/#contrast-minimum) against 4.5 for normal text or 3 for large text and UI. |

The flash check screens authored luminance. It cannot certify final pixels, flashing area or red flashes. The [native tests](kinematic/continuity_tests.blood) cover cuts, exact thresholds, generated trajectories and a zero-allocation budget for ring steps and overlay checks.

The host also applies [`AudioGate`](verify.blood) to the complete [BS.1770-4 meter](../audio/meter.blood) result. The inclusive limits are -24 through -12 LUFS, at most -1 dBTP and zero clipped samples. The [signal checks](../audio/signal/breaks.blood) inspect a continuous 10 ms RMS envelope for breaks and silence holes.

## Check the edit clock

Run `blood --frozen --read-only-store test pkg/verify/clock_properties_tests.blood` after the workspace check. The [clock properties](clock_properties_tests.blood) use the upstream `verify` test dependency. They compare 30000/1001 fps against exact 48 kHz sample boundaries, join adjacent partitions at fractional rates and recover sample offsets from Rainlight's speed ramps. Each test has a fixed seed and 512 trials.

## Bind a job to its output

1. At production time, call [capture_frame](identity.blood) on the render request and its top-down RGBA8 readback. Call `capture_mix` on the complete interleaved 48 kHz mono or stereo program. Keep the approved identity digests with the job, outside the delivery directory.
2. Select the required [frame and mix targets](profiles.blood) independently. A frame belongs to one part, shot, instant and extent. The time is relative to the part. At a cut, the new shot owns the boundary. The frame digest includes the manifest and decoded pixels. A mix covers all parts in order, including its channel layout, sample count and exact float32 bytes.
3. Call `verify_evidence` with the approved `EvidenceProfile` targets, PNG bytes, decoded PCM and original little-endian PCM bytes. Require `passed` and inspect the separate media results for diagnostics. A missing, extra or substituted file fails the job. A media match cannot override a failed scene check.

[File inspection](evidence.blood) alone measures quality. It cannot establish a relationship to an approved job. A digest supplied by the same party as the candidate proves neither approval nor rights. The [CLI guide](../cli/README.md#verify-against-a-trusted-job) shows the versioned job format.

Use the [ABBA benchmark guide](../../docs/benchmark.md) to review repeated measurements on one host. The offline checks bind build and workload pins, complete movie, interactive or asset evidence, resource intervals and independent review. Synthetic runs cannot establish a speedup.

The [desktop comparison](abba_desktop.blood) accepts 32,404 individual intervals for a 180-second 60 Hz run. Supply every measured stage and frame, including the final simulation tail. [Bounded decoding](abba_json.blood) checks vector lengths before allocation. [Native fixtures](abba_desktop_tests.blood) exercise the largest supported leg, full-width clock values and malformed records.

For [Rainlight frame comparisons](../../docs/benchmark.md#rainlight-frame-comparison), freeze the [frame records](abba_rainlight.blood) from independently approved images. Use `.Rainlight` with `.FrameRender { samples_per_pixel: 128 }` for a 128-sample study. Push each complete leg through `AbbaAudit`. The `.RenderReadback` metric sums the application intervals for the exact planned indices, including completed readback. Full movie, presentation and release checks remain separate. Run the [frame fixtures](abba_rainlight_tests.blood) with `blood --frozen test pkg/verify/abba_rainlight_tests.blood --engine native`.

Run `blood --frozen test pkg/verify` to exercise the CPU reference cameras, cut boundaries, PCM duration, channel swaps, offline Steam package/client checks ([steam_package.blood](steam_package.blood), [steam_pipe.blood](steam_pipe.blood), [steam_client.blood](steam_client.blood)), title-independent game parity and roofline benchmarks ([game/parity.blood](game/parity.blood), [game/route.blood](game/route.blood), [game/bundle.blood](game/bundle.blood), [game/roofline.blood](game/roofline.blood)), and policy checks.

## Physics case plans and evidence

Use [torture_case](torture_plan.blood) for one exact ID or `torture_catalog()` for all 160 recipes in order. The families cover cloth, tetrahedral solids, ocean and vessel coupling, vehicles, 2D islands, rigid piles and effects. Each row specifies the setup and drive, lattice dimensions, contact group count, clock and first event window. Ticks start at one. Both ends of the window are inclusive. The release tick marks removal of the drive. The [catalog tests](torture_plan_tests.blood) check the family boundaries and the largest workloads.

Freeze the initial mesh or state bytes, contact assignments, solver parameters, independent reference and build before collection. Bind their digests in `TorturePlan`. Approve a distinct digest for each `TortureControls` role before capture. The clear and injected-defect digests stay in their respective review fields. Only tear plans include the third, no-tear twin digest. Keep the SHA-256 of the canonical Blood JSON from `plan.digest()` with the approving party. A matching recipe does not establish that a solver ran. The position and depth ceilings scale with lattice pitch and use millimetres. Strain and relative errors are fractions. Check convergence independently before approving a reference.

Use the [independent geometry checks](torture_metrics.blood) on linearly moving primitives in a common metre frame within 10 km of the origin. Filter adjacent primitives and permitted contacts separately. The swept tests conservatively count touches, including coplanar contact, with a 0.1 nanometre separation margin. An unresolved interval fails verification. Use `swept_clearance_m` for moving point pairs. For sphere contact evaluate `sphere_face_clearance_m` on every candidate triangle at the sampled instant and convert its signed gap with `penetration_mm`. A clear vertex does not rule out face penetration. Use `signed_volume_m3` with original world coordinates to preserve tetrahedron orientation. The [controls](torture_metrics_tests.blood) include clear endpoints with an intervening crossing.

Collect one column per entry of `torture_metrics(family)` in order. Each column has one value per tick. The wheel order is front left, front right, rear left, rear right. Each wheel has signed longitudinal and lateral forces in newtons, a longitudinal slip ratio, a lateral slip angle in radians, load in newtons and a stop error count. Supply an independent `TortureBand` for each column. Discrete counts and tick values must match exactly. Other errors may reach the approved absolute bound in the metric's units plus the case relative fraction times the reference magnitude. The position ceiling also caps the absolute error of displacement, recovery and drift in millimetres. Pin drift and silhouette error are themselves residuals, so both measured and expected values must fit that ceiling. Zero references remain in the absolute distribution only. Quantiles use nearest ranks.

Each `TortureIdentity.points` starts at the recipe count. Effects keep the site count fixed. Their live `Particles` column starts from zero before tick one and accounts for `emitted` then `retired` on each tick. For fracture and debris, count pre-existing shards once. Record newly created bodies as `fragments_added` only at or after the first event, with a matching topology change. `ImpactTick` stays zero until the first impact, then repeats its one-based tick. In impact recipes it must agree with the marked event. Particle impact requires a live or newly emitted particle before retirement. The last particle may hit and retire in the same tick.

For islands, `TimeOfImpactS` records the first new impact in each tick in seconds from simulation start. Add the tick start and elapsed substeps to the solver's local impact offset. Zero means no new impact. For one-based tick `k` at rate `hz`, a positive sample must lie in `[(k - 1) / hz, k / hz]`. Assign a boundary contact to the tick reporting it. For I06 and I07 the first positive sample must coincide with the marked impact. Tolerance cannot turn a missed impact into a match or move a sample outside its tick.

For a tear, group endpoint records in `splits` by seam in append order. Each `TortureSplit` gives a seam ID in the unsigned 32-bit range, the original endpoints `a` and `b` and the new vertex indices `duplicate_a` and `duplicate_b`. A cut through both ends appends two vertices. An endpoint already split on an adjacent seam may omit its duplicate. Every split adds at least one vertex.

The progressive panels C44 through C51 can leave a shared crack tip. Start with edge zero and omit `duplicate_b` until the last row. Each new edge must start at the preceding tip on the same material column. Append `duplicate_a` at every step and `duplicate_b` only at the boundary. A crack can stop at an interior vertex. The [history check](torture_receipt.blood) rejects skipped rows and changes of direction. Each tick with splits must have a new topology digest, distinct from every previous mesh. Mark the first split with `event` only once, then keep recording later splits. C50 requires splits on at least two ticks.

The [receipt API](torture_receipt.blood) checks one case and backend at a time.

1. Prepare `TortureReference` from independent evidence. Pin the exact per-tick counts, topology, event, seam, byte length, metric bands and optional bit-exact state hashes. The event field marks the first occurrence once. A tear needs a changed topology at that tick and a separate no-tear control. For device paths pin the complete kernel schedule, group count, sentinel input and independently expected output. Use `reference.digest()` as the plan's reference pin.
2. Call `TortureAudit.new(plan, approved_sha256, reference)`. For each attempt start a fresh `TortureTrace`. Feed each decoded tick and its corresponding raw state slice into `trace.push(tick, state)`. Concatenate slices in tick order for `state.bin`. The trace hash covers canonical Blood JSON for each tick followed by a single LF, including the last tick. Preserve this framing in `trace.bin`. Hash the canonical array of columns for `quality.json`.
3. Record cold preparation and warm-up before the measured ticks on a monotonic host clock in nanoseconds. CPU ticks must fit CPU solve spans. Device ticks use submission and completion times, with the readback tied to the exact state bytes. Record upload, wait and readback separately. Each submission batch has one nonzero fence. Ticks sharing that fence must agree on submission time, completion time and completed counter. A completion counter can cover several submitted fences. It must never regress or equal `u64.MAX`, the device removal sentinel. Each batch must have been submitted before the first observation covering its fence. A grouped wait may include command submission and must overlap outstanding work. Each readback must follow completion of at least one batch covered by its wait. The final readback must follow all completions. With calibrated counters, attach exactly one `TortureSpan` of stage `.Device` per batch in fence order. Its `fence` must match that batch, and its interval must start at or after submission and end by the earliest covering observation. Other stages omit `fence`. Without calibrated clocks, omit every `.Device` span and leave the distribution absent. Verification, rendering and encoding have separate stages. Full wall time includes cold preparation and warm-up.
4. Bind the independent `review.json` to `run.digest()` for the canonical `run.json`. Check the reviewer and control artifacts through a trusted channel. Call `audit.push(run, move trace, quality, review)` in ordinal order starting at zero. Retain every failed attempt and its failure count. A failed series cannot yield statistics. Call `TortureAudit.finish(move audit)` after all planned repeats. The report includes raw stage distributions, memory peaks and error distributions per attempt.
5. Give `check_torture_matrix(release, reports)` a separately approved `TortureRelease` and all 480 accepted reports. Freeze its revision, source tree, lock digest and one `TorturePairPin` per case and backend before capture. Keep `release.digest()` with the approving party. Match the private audit identity to each planned digest. Across the three backends, `reference.physical_digest()` binds the geometry, parameters, event sequence, counts, topology and metric bands. Kernel schedules, state encoding, bit-exact state hashes, compiler, binary, driver and adapter may differ by target and remain pinned by each plan. A digest binds data but cannot authenticate a collector or prove kernel coverage. Inspect the captured operations, raw states and independent controls before approval. The [receipt tests](torture_receipt_tests.blood) exercise the schema offline. They supply no device measurements or comparative speed claims.

## Viewport properties

[Generated cases](viewport_properties_tests.blood) use Blood verify to vary binary payloads, chunk boundaries, epoch limits and rotated crops. They compare pixel centres with an independent doubled-coordinate calculation. The [companion properties](../companion/viewport_properties_tests.blood) exercise the release queue, signed grant scopes and capability ceilings without adding host permissions to this package.

Run `blood --frozen test pkg/verify/viewport_properties_tests.blood pkg/companion/viewport_properties_tests.blood --engine native` to reproduce the fixed seeds. No graphics device is required.

## Deterministic CPU/GPU frame profiler

[FrameProfiler](profiler.blood) records hierarchical per-lane scopes (`CpuMain`, `CpuWorker(u32)`, `GpuGraphics`, `GpuAsyncCompute`, `GpuCopy`) with nanosecond timestamps, exact exclusive self-time vs inclusive-time accounting, fail-closed validation on mismatched or unclosed zones, GPU pass queue-latency correlation (`record_gpu_pass`), and memory/VRAM counters (`ProfileCounter`).

Supply CPU and GPU timestamps on a common calibrated nanosecond clock. `record_gpu_pass` requires `cpu_submit_ns <= gpu_start_ns <= gpu_end_ns` before it opens a zone. The caller handles device counter wrap and clock calibration.

The bounded frame history (`FrameProfileSnapshot`) supports exact integer nearest-rank percentiles and floating-point means via `zone_stats` and `frame_stats`. Use `detect_budget_violations` for 120 FPS, 60 FPS or per-zone limits. `export_chrome_trace_json` writes Chrome Trace Event Format JSON with a `u64` thread ID so worker IDs plus one remain distinct from the main thread (zero).

Run `blood --frozen test pkg/verify/profiler_tests.blood` to verify nested self-time invariants, stack error rejection, percentile accuracy, budget alerts, ring-buffer wraparound and Chrome Trace JSON decoding. Gate, pose, preflight, profile, frame and mix tests construct `floki_graph.calibration_studio()` directly in memory without reading host fixture files.

## Game benchmarks and title-independent parity

The `pkg/verify/game/` subfolder owns title-independent game performance, hardware physics roofline, and full 180-second parity verification while staying within `pkg/verify`'s folder ceiling.

- **H02 ABBA game benchmark harness and hardware physics roofline** ([bench.blood](game/bench.blood), [roofline.blood](game/roofline.blood), [workloads.blood](game/workloads.blood), [bench_tests.blood](game/bench_tests.blood), [roofline_tests.blood](game/roofline_tests.blood)): Implements PresentMon/FrameView-style nearest-rank frametime percentiles (`first_frame_ns`, `p50_ns`, `p95_ns`, `p99_ns`, `max_ns`), memory footprints (`ram_bytes`, `vram_bytes`), streaming hitches (`load_hitch_ns`), edit-to-play latency (`edit_to_play_ns`), hot-path allocation and buffer-copy counters, theoretical hardware physics bounds (`HardwareBound`, `RooflineMetrics`, `GameAbbaRooflineReport` covering 240 Hz 4,166,667 ns tick, 120 Hz 8,333,333 ns frame, 60 Hz 16,666,667 ns frame, memory bandwidth utilization, bytes per tick, cycles per entity, and strict zero-allocation `@budget(max_heap_allocs: 0)` checks), and strict `A1-B1-B2-A2` ABBA drift/regression evaluation across the three H01 gameplay archetypes (`Grid2D`, `RoomDoor3D`, `Fleet32`), 48 kHz stereo audio mixing (`AudioMix48k`), and cooked asset streaming (`CookedAssetStream`). CPU runs report `vram_bytes = 0` explicitly and touch no GPU device.
- **E04 title-independent parity suite** ([parity.blood](game/parity.blood), [route.blood](game/route.blood), [bundle.blood](game/bundle.blood), [parity_tests.blood](game/parity_tests.blood)): Verifies every functional contract previously tied to Tide Tower without referencing any Tide title, map, recording or executable: two-player authority/replica ordering, epoch/seat/host-only rejection and convergence, schema-2 `IdentitySnapshot` save round-trip and tamper/forged-state/version/cross-title rejection, focus/resize/controller/pause/device-loss (`DeviceLost` and `DeviceRestored`) and reload control-release transitions, full 180-second (43,200 ticks at 240 Hz and 8,640,000 stereo sample frames at 48 kHz) cadence-invariant route/frame/PCM digests across uniform, irregular, 144 Hz and NTSC 30000/1001 pumps with zero-alloc tick/audio hot-path budgets, and distribution bundle launch identity plus fail-safe five-phase atomic update/rollback cycles.

Run `blood --frozen --read-only-store test pkg/verify/game --engine native` for CPU-only verification. Hardware GPU ABBA measurements remain separate.
