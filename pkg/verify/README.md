# Media verification

`floki_verify` audits containers, audio loudness, kinematic continuity, physics torture evidence, ABBA benchmarks, Steam bundles, and title-independent game parity using `.Fs` and `.Stdio` with zero FFI symbols, zero `allow_ffi` edges, and zero dependency on `floki_render` or `floki_gpu`.

- **Capabilities (`package.blood`):** `caps: [.Fs, .Stdio]` (`test_caps: [.Env]`, `test_deps: [verify]`). Declares no native symbols and forwards no `allow_ffi` edges. The [film direction package](../film_show/README.md) declares neither capability and does not depend on `floki_verify`.
- **Dependencies:** `floki_core`, `floki_math`, `floki_graph`, `floki_cinema`, `floki_audio`, `floki_interop`.

## Module layout (100% pure render-free verification)

`pkg/verify` has zero `floki_render` dependency and zero `allow_ffi` grants. All folders form a strictly acyclic folder DAG:

| Seam | Modules | Purpose |
| --- | --- | --- |
| Core gates | [`proof.blood`](proof.blood), [`gates.blood`](gates.blood), [`pack_files.blood`](pack_files.blood), [`pcm.blood`](pcm.blood), [`profiler.blood`](profiler.blood) | `AudioGate`, proof gates, pack/PCM checks, calibrated CPU/GPU `FrameProfiler` (Chrome Trace JSON) |
| Domain verifiers | [`abba/harness.blood`](abba/harness.blood), [`game/bench.blood`](game/bench.blood), [`kinematic/continuity.blood`](kinematic/continuity.blood), [`mux/audit.blood`](mux/audit.blood), [`steam/release.blood`](steam/release.blood), [`torture/plan.blood`](torture/plan.blood) | ABBA benchmarks, game parity/roofline, continuity/WCAG lint, MOV audit/commit, Steam offline checks, 160-case torture audit |
| Pure scene & studies | [`scene/chest.blood`](scene/chest.blood), [`scene/evidence.blood`](scene/evidence.blood), [`scene/identity.blood`](scene/identity.blood), [`scene/preflight_types.blood`](scene/preflight_types.blood), [`scene/profiles.blood`](scene/profiles.blood), [`studies/after_rain/preflight.blood`](studies/after_rain/preflight.blood) | Pure report records, `capture_frame_snapshot` / `capture_frame_with_digest`, `capture_mix`, job identity binding, After Rain conform/foley/PCM checks |

Render-coupled anatomy, capture-request validation, and After Rain lighting/history checks live in [`pkg/render/verify/`](../render/verify/anatomy.blood), while full scene `preflight` and `verify_evidence` orchestration live in [`pkg/cli/verify/`](../cli/verify/preflight.blood).

## Media audits, preflight, and job binding

- **MOV mux audit and commit ([`mux/audit.blood`](mux/audit.blood), [`mux/commit.blood`](mux/commit.blood)):** Keep the approved `MuxJob` outside staging, verify every 64 KiB block, picture, and float PCM callback through `MuxAudit.new(job, camera, fd, tracks)`, pass ordered proofs to `mux_commit`, and re-run `commit.verify` before host promotion ([mux guide](../../docs/mux.md#require-independent-evidence)).
- **Preflight and job binding ([`../cli/verify/preflight.blood`](../cli/verify/preflight.blood), [`scene/identity.blood`](scene/identity.blood), [`scene/profiles.blood`](scene/profiles.blood)):** CLI `preflight` checks clock, rooms, poses, framing, and audio cues (missing measurement != pass; see [After Rain guide](../../docs/after-rain.md#check-the-take-and-a-later-delivery)). Validate render requests with `floki_render.validate_capture_request`, bind digests via `capture_frame_snapshot`/`capture_frame_with_digest`/`capture_mix` outside delivery, and run `apply_media_evidence` or CLI `verify_evidence`; missing, extra, or substituted files fail the job ([CLI job format](../cli/README.md#verify-against-a-trusted-job)).
- **ABBA and profiler ([`abba/desktop.blood`](abba/desktop.blood), [`abba/rainlight.blood`](abba/rainlight.blood), [`profiler.blood`](profiler.blood)):** Enforces bounded JSON decoding, 32,404 intervals for 180 s 60 Hz desktop runs, frozen Rainlight `.RenderReadback` legs ([ABBA guide](../../docs/benchmark.md)), and monotonic nanosecond `FrameProfiler` spans (`cpu_submit_ns <= gpu_start_ns <= gpu_end_ns`).

## Check continuity before rendering

The [film host lint pass](../film_host/README.md#lint-before-rendering) runs [`floki_verify.kinematic.Track`](kinematic/continuity.blood) on the CPU per stable entity and shutter phase over consecutive absolute frames (cuts belong to the incoming frame and reset the four-slot ring):

| Finding | Editorial default trigger |
| --- | --- |
| `PopIn`, `PopOut` | Opacity transitions between `0` and `>= 0.95` in one frame outside a cut. |
| `FadeCut` | Partial fade changes across a cut or jumps `> 0.5` in one frame. |
| `Teleport` | Speed `> 120 m/s`. |
| `Jump` | Constant-acceleration miss `> 0.25 * max_diameter + 120 m/s^3 * dt^3`. |
| `Snap` | Forward vector rotates `> pi/3` rad in one frame. |
| `Jiggle` | Successive displacements reverse twice with all three `> 1 mm` and `> 1%` of max diameter. |
| `ShutterStrobe` | Three alternating authored-luminance flips `>= 0.10` from `< 0.80` at `>= 3 Hz` (authored luminance only). |
| `NonFinite`, `InvalidSample` | Any non-finite value or invalid domain (zero allowance). |
| `WcagContrast` | [`kinematic/wcag.blood`](kinematic/wcag.blood) linearized sRGB ratio `< 4.5` (normal text) or `< 3.0` (large text/UI). |

[`AudioGate`](proof.blood) enforces the complete [BS.1770-4 meter](../audio/meter.blood) (`-24` to `-12 LUFS`, `<= -1 dBTP`, zero clips) plus 10 ms RMS envelope checks in [`../audio/signal/breaks.blood`](../audio/signal/breaks.blood).

## Physics case plans and evidence

[`torture/plan.blood`](torture/plan.blood) catalogs 160 ordered torture recipes (`torture_case`, `torture_catalog()`) across cloth, tet solids, ocean, vehicles, 2D islands, rigid piles, and effects. [`torture/metrics.blood`](torture/metrics.blood) enforces a 0.1 nm swept margin within 10 km of origin, exact discrete counts/impact ticks/topologies, `TortureBand` absolute + relative error bounds, and append-ordered `TortureSplit` tear histories (`C44..C51`).

Receipt audit workflow ([`torture/reference.blood`](torture/reference.blood), [`torture/trace.blood`](torture/trace.blood), [`torture/audit.blood`](torture/audit.blood)):

1. Freeze initial inputs, `TortureControls`, and independent `TortureReference` digests in `TorturePlan` (`plan.digest()`, `reference.digest()`).
2. Stream decoded ticks and raw state slices into `TortureTrace.push(tick, state)` inside `TortureAudit.new(plan, approved_sha256, reference)` (canonical Blood JSON + LF per tick).
3. Record cold prep, warm-up, upload, wait, and readback on a monotonic nanosecond clock; each GPU batch carries one nonzero non-regressing fence (never `u64.MAX`), with `.Device` spans attached only when calibrated counters exist.
4. Bind independent review evidence to `run.digest()`, call `audit.push(run, move trace, quality, review)` in ordinal order, and finalize with `TortureAudit.finish(move audit)`. Prose labels `quality.json`, `review.json`, and `run.json` refer to canonical `std.json`-encoded records of `Vec<TortureSeries>`, `TortureReview`, and `TortureRun`, not hardcoded filenames.
5. Pass all 480 accepted reports and a separately approved `TortureRelease` (with per-case `TorturePairPin`s and cross-backend `reference.physical_digest()`) to `check_torture_matrix`.

## Game benchmarks and title-independent parity

`pkg/verify/game/` owns title-independent performance, physics roofline, and 180-second parity verification:

- **ABBA benchmarks and physics roofline ([`game/bench.blood`](game/bench.blood), [`game/roofline.blood`](game/roofline.blood), [`game/workloads.blood`](game/workloads.blood)):** Measures nearest-rank frametime percentiles (`first_frame_ns`, `p50_ns`, `p95_ns`, `p99_ns`, `max_ns`), RAM/VRAM (`vram_bytes = 0` on CPU), hitches, CPU rebuild latency (`measure_edit_to_play_cpu`), and `HardwareBound`/`RooflineMetrics` ceilings (240 Hz `4,166,667 ns`, 120 Hz `8,333,333 ns`, 60 Hz `16,666,667 ns`, bandwidth, bytes/tick, cycles/entity, `@budget(max_heap_allocs: 0)`). Evaluates `A1-B1-B2-A2` drift across `Grid2D`, `RoomDoor3D`, `Fleet32`, `AudioMix48k`, and `CookedAssetStream` (use `run_cpu_abba_compare` with distinct arm executors/build pins for comparisons; `run_cpu_abba_suite` checks repeatability only).
- **Title-independent parity ([`game/parity.blood`](game/parity.blood), [`game/route.blood`](game/route.blood), [`game/bundle.blood`](game/bundle.blood)):** Parameterized by `title_id` and `seed`, verifying two-player authority/replica convergence, schema-2 `IdentitySnapshot` tamper/cross-title rejection, `DeviceLost`/`DeviceRestored` transitions, 180-second cadence-invariant determinism (43,200 ticks at 240 Hz, 8,640,000 stereo 48 kHz frames across uniform/irregular/144 Hz/30000:1001 pumps), and crash-safe atomic `active-bundle.json` swap/recovery (`parity_recover_active_bundle`). `verify_parity_bundle_cycle` reports `live_process_launched: false`; hosts inject process runs via `verify_parity_bundle_cycle_with`. See [ADR 0007](../../docs/adr/0007-game-pipeline.md) and [Steam guide](../../docs/steam.md).

## Verification

```sh
blood --frozen test pkg/verify
blood --frozen --read-only-store test pkg/verify/game --engine native
blood --frozen --read-only-store test pkg/verify/clock_properties_tests.blood
blood --frozen test pkg/verify/viewport_properties_tests.blood pkg/companion/viewport_properties_tests.blood --engine native
blood --frozen test pkg/verify/abba/rainlight_tests.blood --engine native
```
