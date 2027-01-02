# Shard two cameras over a frozen timeline

The package-private `ShardRun` helpers in [shard.blood](../pkg/cli/shard/core.blood) split one timeline across workers inside `floki_cli`. They serve in-package code and tests; external Blood packages cannot call them. A lease owns a half-open frame range, both camera records for every frame and one shared sample interval. A worker can read earlier poses for motion history. It must leave those frames out of its result.

The layer is in memory inside `floki_cli`. A single coordinator serializes writes. The host supplies worker identities, transport, storage and monotonic time. The helpers make no network, device or media calls.

## Try two workers

Put this example in a test file in `pkg/cli`. It submits the later frame first and reads both frames back in order. The camera records contain two different integer observations of the same state.

```blood
namespace floki_cli

test "two workers share one timeline" {
    let inputs = ShardInputs {
        stage: std.bytes.of_str("counter"), profile: std.bytes.of_str("u8 v1"),
        cameras: [ShardAsset { id: 1, bytes: [2] }, ShardAsset { id: 2, bytes: [3] }],
        dependencies: [ShardAsset { id: 1, bytes: [1] }],
        states: [[10], [11], [12]],
    }
    let manifest = shard_manifest_freeze(inputs, [11, 23])?
    let spec = PlannerSpec {
        job: PlannerJob {
            job_id: 1, revision: 1, inputs_sha256: shard_manifest_digest(manifest),
            seed: floki_core.Seed { state: 42 }, frames: 2, shards: 2,
        },
        limits: PlannerLimits {
            max_live: 2, max_bytes: 8192, max_attempts: 2,
            frame_budget: 4, output_budget: 8192, lease_ns: 1000,
        },
    }
    let run = shard_run_new(spec, manifest)?
    let local = shard_run_new(spec, shard_manifest_freeze(inputs, [11, 23])?)?
    let cache = Map.new<str, ShardChunk>()
    let delivery: [u64; 2] = [1, 0]
    for index in delivery {
        let id = shard_run_worker(run, index, 1)?
        let ticket = shard_run_claim(mut run, index, id, 10, 4096)?
        let key = shard_run_assignment(local, id, ticket)?
        let f = ticket.shard.first.frame
        let x = inputs.states[f][0]
        let pair = ShardFrame {
            first: shard_run_cut(local, f)?, end: shard_run_cut(local, f + 1)?,
            views: [ShardView { camera: 1, bytes: [2 * x] }, ShardView { camera: 2, bytes: [3 * x] }],
        }
        let chunk = ShardChunk { key, frames: [pair] }
        assert shard_run_submit(mut run, mut cache, id, 10, ticket, chunk)? == .Published
    }
    let order = planner_outputs(shard_run_planner(run))?
    let frames = shard_run_assemble(run, cache, order.view_of())?
    assert frames[0].views[0].bytes[0] == 20 && frames[1].views[1].bytes[0] == 33
    assert frames[0].end == frames[1].first && frames[1].end.at.sample == 3200
}
```

## Pin the inputs

Freeze the actual nonempty stage and profile bytes, two distinct camera IDs with their configuration bytes, and the complete dependency table. Supply at least one dependency, with IDs in strictly increasing order and nonempty bytes for each entry. Use the profile to identify the producer version, sampling policy, pass and output format. Include every asset and setting that can change the result. A hash cannot detect an omitted dependency.

Supply a nonempty state record at every absolute frame boundary, including the exclusive end. The first state corresponds to `job.first_frame`. For 240 frames this takes 241 states. For a changing simulation, solve or bake once before scheduling. For state that must be produced sequentially, use the [serial planner](agent-session.md#coordinate-work-from-blood).

`shard_manifest_freeze` hashes the bytes and binds 1 to 4,096 positive worker IDs in strictly increasing order. `shard_manifest_digest` returns the value for `PlannerJob.inputs_sha256`. Give workers the trusted `PlannerSpec` separately. Each worker freezes its own inputs and calls `shard_run_new` with that spec. A changed input or roster fails the digest check. `shard_run_assignment` verifies the ticket's plan, owner and exact interval against the worker's local run and returns the expected range key.

The range key binds content, revision, seed, reduced frame rate, timeline origin and both absolute endpoints. It excludes job ID, worker, lease, retry count and slot number. An identical range can therefore move between hosts or slot numbers. An overlapping range with even one different endpoint needs its own record.

## Dispatch and verify

1. Choose a fresh job ID. Use the [planner limits](../pkg/cli/planner/core.blood) to bound concurrent reservations, attempts, frames, encoded output bytes, dispatch spacing and retry delays. Use `serial: false`, the default.
2. Select the owner with `shard_run_worker(run, index, attempt)`. Attempts start at one. The first owner is the worker at `index % worker_count`. Each retry advances one position, wrapping at the end. Call `shard_run_claim` with the authenticated worker ID. Save the checkpoint before handing out a lease. `shard_run_renew` replaces the old ticket. `shard_run_release` or reaching the exclusive expiry ends its authority.
3. Build the camera pair for each absolute frame in increasing order. Use `shard_run_cut(run, f)` and `shard_run_cut(run, f + 1)` for the two state identities and for the 240 Hz tick and 48 kHz sample boundaries. Both clocks project directly from the absolute [frame rate](../pkg/core/clock.blood). Keep the camera order fixed and both byte records nonempty.
4. Check the producer's observations before calling `shard_run_submit`. It validates the ticket, range key, frame count, both state anchors, three clocks and camera IDs. A byte-identical retry of a live ticket returns `.Duplicate`. A different well-formed result on that ticket returns `.Quarantined` and preserves the first proof. Expired and revoked tickets fail even when the worker ID is reused.
5. Read `planner_outputs(shard_run_planner(run))` and pass the ordered proofs to `shard_run_assemble`. Missing, reordered, repeated or disputed ranges block assembly. The [cache checks](../pkg/cli/shard/cache.blood) revalidate every object against its proof. For a reference run, pass an independently computed `Vec<ShardFrame>` to `shard_run_verify_serial`. It checks exact equality and returns the SHA-256 of the canonical typed frame sequence. Scheduling metadata stays out of that comparison.

## Recover after interruption

Keep each `ShardChunk` under its proof's `output_sha256`. Persist exactly `std.json.encode(chunk)`. The next-state proof covers the encoded closing `ShardCut`. Use small records such as numeric observations or references to immutable objects. Bound incoming message sizes before decoding. Validate external objects separately when a record contains a reference.

Persist new objects before acknowledging their checkpoint. Keep the trusted spec, frozen inputs, minimum committed generation and monotonic time outside the [versioned planner checkpoint](../pkg/cli/planner/checkpoint.blood). The host must prevent concurrent writers and rollback. On restart call `shard_run_recover(spec, manifest, bytes, min_generation, now_ns)`. It checks the stored roster assignments and closing states, preserves prior charges and revokes pre-crash leases. Save its new generation before dispatching.

Call `shard_run_reconcile(run, cache)` for one status per slot in ascending order.

| Status | Host action |
| --- | --- |
| `Pending` | Check the planner slot for a live lease or retry eligibility. Ignore uncommitted objects. |
| `Ready` | Keep the verified bytes. A new job can call `shard_run_reuse` with a fresh lease and a complete, undisputed source run for the same range. The claim still costs frames. |
| `Missing` or `Corrupt` | Restore the chunk from a replica or recompute it. Call `shard_run_repair(run, mut cache, index, bytes)` with its raw encoded bytes. The original proof checks the length and digest before decoding. Use the same call to populate an empty cache on restart. |
| `Disputed` | Stop publication. Preserve the evidence, investigate the differing result and start a fresh run after resolving the cause. |

If a repair cannot reproduce the accepted object, the existing run remains incomplete for assembly. A checksum detects damage. The host still owns authentication and the correctness of the submitted observations.

## Run the CPU checks

Use Blood 0.0.30 and the workspace lock. After fetching dependencies, run the focused tests from the workspace root.

```sh
blood --frozen test pkg/cli/shard/core_tests.blood pkg/cli/shard/leases_tests.blood pkg/cli/shard/cache_tests.blood pkg/cli/shard/recovery_tests.blood pkg/cli/shard/station_tests.blood --engine vm --timeout 180
```

The [Kestrel test](../pkg/cli/shard/station_tests.blood) compares all 240 frames against a sequential pass over solved body states, both optical samples and each sample interval. Frame 120 begins at tick 960 and sample 192000. The [integer trajectory test](../pkg/cli/shard/core_tests.blood) checks a second 300-frame clock with a change at frame 210, tick 1680 and sample 336000. It also checks a nonzero 30000/1001 fps interval across every possible partition count for 17 frames.

The [After Rain test](../pkg/cli/shard/rain_tests.blood) uses the actual 300-frame take. It checks both camera projections, the reset of motion history at the shot change and all 480000 pairs of the continuous Foley mix. It rejects a previous-shot donor at the cut. Run it natively with `blood --frozen test pkg/cli/shard/rain_tests.blood --engine native --timeout 90`.

These tests use local CPU data. They establish no network throughput, physical host coordination, device parity or rendered image and sound quality.
