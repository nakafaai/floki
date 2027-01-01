# Floki title contract

`floki_title` is the zero-host-capability (`caps: []`) Pure Blood library for the generic Floki game title pipeline. It defines the title-neutral plan specification, validation rules, 240 Hz tick and 48 kHz audio sample schedule, content ledger, run and replay receipts, bundle manifest, digest ledger, package receipt, and verification helpers that host commands and game consumers share. Title content stays in Blood packages. The compiled title emits a bounded binary plan for offline inspection.

## Scope in this milestone

- **TitleSpec, LevelSpec, TargetSpec (`spec.blood`):** schema version, title identity, tick rate, audio channel count, ordered levels with world key, world SHA-256, seed and tick budget, target slugs with profiles and memory budgets, and content bindings.
- **Content ledger (`content.blood`):** typed content kinds, bindings, ledger digest, and binding validation with duplicate ID detection.
- **Title validation and plan digest (`check.blood`):** `TitleSpec.validate` returns typed `TitleIssue` records for header, level, target, and content problems with element indexes; `TitleSpec.plan_digest` pins the canonical binary SHA-256; `TitleSpec.level_at` resolves level indexes; `check_title` aliases validation.
- **Schedule (`schedule.blood`):** exact tick to 48 kHz sample mapping with overflow checks, half-open tick range to sample range conversion, and exact frame to tick projection through `floki_core.RationalRate` with no floating point.
- **Run and replay receipts (`receipt.blood`):** backend strings, plan, input log, world geometry and state digests, exact tick and audio sample ranges, optional render and build recipe digests, replay convergence, typed issue records, and canonical SHA-256 digests.
- **Bundle delivery verification (`deliver.blood`):** bundle manifest, ordered bundle digest ledger, packaging receipt, payload rollup digest, typed bundle issues, and cross-agreement verification.

Host commands (`floki game new/check/plan/preview/build`), simulation sessions, rendering, packaging, store VDF emission, and file-system work are separate layers that consume this package. This package deliberately does not import GPU, render, verify, steam, game, or file-system packages and performs no file, device, network, or clock access.

## Exports

### `input/actions.blood`

Give each title action a nonzero `u32` ID. Record changes with
`log.record(floki_title.ActionEvent { tick, action, value })?` in ascending
order of tick and then ID. Values are signed 32-bit integers. Use
`log.next_tick(tick)?` once per simulation tick to borrow its actions.
Skipping pending events or repeating a tick fails without advancing the cursor.
Use `log.rewind()` to restart playback or `log.at(tick)` for independent reads.

Create a recording with `floki_title.ActionLog.new(simulation)`. The 32-byte
simulation identity must cover the rules, initial world, bindings and tick rate.
Pass the same identity to `floki_title.ActionLog.decode(log.encode(), simulation)?`.
The FACT binary format has a 48-byte header, up to 1,048,576 fixed-size 16-byte
events and a trailing BLAKE3 checksum. The checksum detects corruption.
It does not authenticate the sender.

### `spec.blood`

- `TITLE_SCHEMA = 1`, `TITLE_TICK_HZ = 240`, `TITLE_AUDIO_HZ = 48000`, `SAMPLES_PER_TICK = 200`.
- `LevelSpec { id, world_key, world_sha256, seed = 0, ticks = 2400 }`: one level bound to a world key and SHA-256 digest with a deterministic seed and positive tick budget.
- `TargetSpec { slug, profile, budget_mib = 0 }`: one build or packaging target and optional memory budget in MiB.
- `TitleSpec { schema = TITLE_SCHEMA, id, title, tick_hz = TITLE_TICK_HZ, audio_channels = 2, levels, targets, content }`: the complete title plan.
- `TitleIssueKind`: `.Schema`, `.EmptyId`, `.EmptyTitle`, `.BadTickHz`, `.BadChannels`, `.NoLevels`, `.EmptyLevelId`, `.DuplicateLevelId`, `.EmptyWorldKey`, `.BadWorldDigest`, `.ZeroLevelTicks`, `.EmptyTargetSlug`, `.DuplicateTargetSlug`, `.EmptyProfile`, `.EmptyContentId`, `.DuplicateContentId`, `.EmptyContentKey`, `.BadContentDigest`.
- `TitleIssue { kind, index = std.u64.MAX }`: `index` is the element position in levels, targets, or content, or the maximum u64 for header issues.

### `content.blood`

- `ContentKind`: `.World`, `.Mesh`, `.Texture`, `.Audio`, `.Script`, `.Save`, `.Shader`.
- `ContentBinding { id, kind, key, sha256 }`: logical content ID, kind, lookup key, and SHA-256 content pin.
- `ContentLedger { schema = TITLE_SCHEMA, entries }`: ordered content bindings with canonical digest.
- `validate_content(bindings)`: rejects blank IDs, duplicate nonblank IDs, blank keys, and invalid SHA-256 values; each issue carries the binding index.
- `ContentLedger.digest()` hashes `FLKCONT1`, the schema and the ordered binary bindings with SHA-256.

### `schedule.blood`

- `tick_samples(tick)`: half-open 48 kHz sample range `[tick * 200, tick * 200 + 200)`; fails `.OutOfRange` on u64 overflow.
- `TitleSpec.sample_range(first_tick, ticks)`: half-open sample range covering `ticks` ticks from `first_tick`. Fails `.Invalid { field: "title.schedule" }` when `tick_hz != 240` or `ticks == 0`, and `.OutOfRange` when the tick range or sample range overflows u64.
- `TitleSpec.ticks_for_frames(fps_num, fps_den, frames)`: exact tick count at 240 Hz via `floki_core.RationalRate.new(fps_num, fps_den)` and `partition(0, frames, TickRate.Hz240.rational())`, returning the range end. Fails `.Invalid { field: "title.schedule" }` for a non-240 Hz spec, `.Invalid { field: "clock.rate" }` for a zero rate, and `.OutOfRange` on overflow.

### `receipt.blood`

- `RECEIPT_SCHEMA = 1`, `RECEIPT_MAX_BACKEND = 64`.
- `valid_sha256_hex(value)`: true only for exactly 64 lowercase hexadecimal digits.
- `ReceiptRange { start, end }` with `ReceiptRange.from_index(floki_core.IndexRange)`.
- `RunReceipt { schema, title_id, plan_sha256, level_id, first_tick, ticks, audio_samples, seed, input_log_sha256, world_geometry_sha256, state_sha256, render_sha256 = .None, backend, build_recipe_sha256 = .None }`.
- `ReplayReceipt { schema, run_sha256, replayed_state_sha256, converged, backend }`.
- `ReceiptIssueKind`: `.Schema`, `.EmptyField`, `.BadDigest`, `.BadRange`, `.BadBackend`, `.NotConverged`, `.Mismatch`; `ReceiptIssue { kind, field }` names the offending field with a stable dotted string.
- `RunReceipt.validate()`, `RunReceipt.digest()`, `ReplayReceipt.validate()`, `ReplayReceipt.digest()`, and `ReplayReceipt.check(receipt, run)`.
- `ReplayReceipt.check` validates the replay receipt, requires `run_sha256 == run.digest()`, `replayed_state_sha256 == run.state_sha256`, and matching backends, and reports `NotConverged` when `converged` is false.

### `deliver.blood`

- `DELIVERY_SCHEMA = 1`.
- `BundleEntry { path, bytes, sha256, kind }`: one bundle file with a positive byte count and SHA-256 digest.
- `BundleManifest { schema, title_id, plan_sha256, target, build_recipe_sha256, entries, payload_sha256 }`: declared bundle pinned to its plan and payload digests.
- `BundleDigestLedger { schema, entries }`: ordered entries recorded by a packer.
- `PackageReceipt { schema, title_id, plan_sha256, manifest_sha256, target, store, vdf_sha256, verified }`: packaging receipt.
- `BundleIssueKind`: `.Schema`, `.EmptyField`, `.BadDigest`, `.BadEntry`, `.DuplicatePath`, `.Unsorted`, `.Rollup`, `.ReceiptMismatch`, `.NotVerified`.
- `BundleIssue { kind, path = "" }`: `path` is the offending entry path, or a stable dotted field token for manifest, ledger, and receipt fields.
- `bundle_entries_digest(entries)`: SHA-256 of canonical `std.json.encode(entries)` in entry order.
- `BundleManifest.validate()`, `BundleManifest.digest()`, `BundleDigestLedger.validate()`, `BundleDigestLedger.digest()`, and `verify_bundle(manifest, ledger, receipt)`.

### `check.blood`

- `TitleSpec.validate()`: returns all header, level, target, and content issues. Header checks: schema, trimmed nonblank ID and title, `tick_hz == 240`, `audio_channels` in 1 through 2. Level checks: nonempty list, nonblank unique IDs, nonblank world keys, valid world SHA-256, positive ticks. Target checks: nonblank unique slugs, nonblank profiles. Content checks come from `validate_content`.
- `TitleSpec.plan_digest()` hashes `spec.encode_plan()` with SHA-256. `TitleSpec.decode_plan(bytes)?` accepts one complete `FLKPLAN1` record up to 16 MiB. The schema is a little-endian `u32`. Lengths and counts are little-endian `u64` values. Validate the decoded title before use.
- `TitleSpec.level_at(id)`: index of the level with the exact ID, or `.None`.
- `check_title(spec)`: alias of `TitleSpec.validate`.

Canonical digests use deterministic `std.json.encode` field order followed by `std.crypto.sha256` and `std.enc.hex_32`. JSON for enums uses the variant name (`"Mesh"`, `"Script"`), and `Option<str>` encodes as `null` or the string value.

## Example

```blood
// Inside a function or test body, where ? is available.
let zero = "0000000000000000000000000000000000000000000000000000000000000000"
let spec = floki_title.TitleSpec {
    id: "kerajaan-api",
    title: "Kerajaan Api",
    levels: [
        floki_title.LevelSpec {
            id: "pier",
            world_key: "world.pier",
            world_sha256: zero.clone(),
        },
    ],
    targets: [
        floki_title.TargetSpec { slug: "windows-x64", profile: "windows-x64" },
    ],
    content: [
        floki_title.ContentBinding {
            id: "hero",
            kind: .Mesh,
            key: "mesh.hero",
            sha256: zero.clone(),
        },
    ],
}
assert spec.validate().is_empty()
let plan_sha256 = spec.plan_digest()
let level_index = spec.level_at("pier") ?? 0
let ticks = spec.levels[level_index].ticks
let samples = spec.sample_range(0, ticks)?
assert samples == floki_core.IndexRange { start: 0, end: 480000 }
assert spec.ticks_for_frames(30, 1, 150)? == 1200

let run = floki_title.RunReceipt {
    title_id: spec.id.clone(),
    plan_sha256: plan_sha256.clone(),
    level_id: "pier",
    first_tick: 0,
    ticks: ticks,
    audio_samples: floki_title.ReceiptRange.from_index(samples),
    seed: 0,
    input_log_sha256: zero.clone(),
    world_geometry_sha256: zero.clone(),
    state_sha256: zero.clone(),
    backend: "cpu-headless",
}
assert run.validate().is_empty()
let replay = floki_title.ReplayReceipt {
    run_sha256: run.digest(),
    replayed_state_sha256: zero.clone(),
    converged: true,
    backend: "cpu-headless",
}
assert floki_title.ReplayReceipt.check(replay, run).is_empty()

let entries = Vec.new<floki_title.BundleEntry>()
entries.push(floki_title.BundleEntry {
    path: "game.exe",
    bytes: 8192,
    sha256: zero.clone(),
    kind: "binary",
})
let manifest = floki_title.BundleManifest {
    title_id: spec.id.clone(),
    plan_sha256: plan_sha256.clone(),
    target: "windows-x64",
    build_recipe_sha256: zero.clone(),
    entries: entries.clone(),
    payload_sha256: floki_title.bundle_entries_digest(entries),
}
let ledger = floki_title.BundleDigestLedger { entries: entries.clone() }
let package_receipt = floki_title.PackageReceipt {
    title_id: spec.id.clone(),
    plan_sha256: plan_sha256.clone(),
    manifest_sha256: manifest.digest(),
    target: "windows-x64",
    store: "steam-depot-1",
    vdf_sha256: zero.clone(),
    verified: true,
}
assert floki_title.verify_bundle(manifest, ledger, package_receipt).is_empty()
```

## Limits and contract notes

- The package has no host capabilities (`caps: []`): no file reads or writes, no network, no process launch, no device access, and no wall-clock reads. Host layers own all I/O and produce the digests recorded in these structs.
- The schedule is tick-native: 240 Hz simulation ticks, 48 kHz audio, and 200 audio samples per tick. `sample_range` requires `tick_hz == 240` and `ticks > 0`; `ticks_for_frames` requires `tick_hz == 240` and positive `fps_num` and `fps_den`, with `frames == 0` yielding zero ticks. Both fail `.OutOfRange` on u64 overflow.
- Title identity strings (title ID, title name, level IDs, world keys, target slugs, profiles, and content IDs and keys) are checked after trimming. Duplicate IDs and slugs are reported only for nonblank values. `audio_channels` is 1 or 2; `levels` must be nonempty; `targets` and `content` may be empty. `budget_mib` and `seed` are not range-limited beyond u64. `level_at` performs an exact, case-sensitive string match.
- Content validation reports blank ID (`.EmptyContentId`), duplicate nonblank ID (`.DuplicateContentId`), blank key (`.EmptyContentKey`), and invalid digest (`.BadContentDigest`) with the binding index.
- Run receipt fields: `title_id` and `level_id` must be nonblank; `backend` must be nonblank and at most 64 printable ASCII bytes with no whitespace or control bytes (blank is `.EmptyField`, malformed or overlong is `.BadBackend`); `plan_sha256`, `input_log_sha256`, `world_geometry_sha256`, and `state_sha256` must be valid SHA-256 hex; `ticks` must be positive; `audio_samples.start < audio_samples.end`; `render_sha256` and `build_recipe_sha256` must be valid SHA-256 hex when `.Some`. `first_tick` is not cross-checked against `audio_samples` in this milestone; hosts derive the sample range from the schedule. Issue field tokens are `receipt.schema`, `receipt.title_id`, `receipt.level_id`, `receipt.backend`, `receipt.plan_sha256`, `receipt.input_log_sha256`, `receipt.world_geometry_sha256`, `receipt.state_sha256`, `receipt.ticks`, `receipt.audio_samples`, `receipt.render_sha256`, and `receipt.build_recipe_sha256`.
- Replay receipts require valid SHA-256 `run_sha256` and `replayed_state_sha256`, a valid backend, and `converged == true` in `validate()`; issue tokens are `replay.schema`, `replay.run_sha256`, `replay.replayed_state_sha256`, `replay.backend`, and `replay.converged`. `ReplayReceipt.check` adds `.Mismatch` issues on `replay.run_sha256`, `replay.replayed_state_sha256`, and `replay.backend` when the receipt disagrees with the supplied run. `run_sha256` is the canonical `RunReceipt.digest()` of the run being replayed.
- Bundle manifest fields: `title_id`, `target`, and `build_recipe_sha256` must be nonblank; `plan_sha256` and `payload_sha256` must be valid SHA-256 hex; `entries` must be nonempty. `build_recipe_sha256` is validated as a nonempty pin in the manifest (run receipts require it to be a full SHA-256 when present). Each entry requires a nonblank path, `bytes > 0`, a valid SHA-256, and a nonblank kind. Paths must be unique and strictly sorted byte-wise lexically; an equal adjacent path reports only `.DuplicatePath`. Empty or malformed entries report `.BadEntry` or `.BadDigest` with the entry path. `payload_sha256` must equal `bundle_entries_digest(entries)` or the manifest reports `.Rollup`.
- Bundle ledger validation mirrors entry validation and requires a nonempty entry list. `verify_bundle` appends manifest and ledger issues, reports `.Rollup` on `ledger.entries` when the ledger entries differ from the manifest entries in order or content, and validates the package receipt. Receipt mismatches: empty `title_id` or `target` is `.EmptyField`; nonblank disagreement with the manifest is `.ReceiptMismatch`; empty `plan_sha256` or `manifest_sha256` or non-hex value is `.BadDigest`; valid but disagreeing digest is `.ReceiptMismatch`; empty `store` is `.EmptyField`; `vdf_sha256` may be empty or a valid SHA-256 (otherwise `.BadDigest`); `verified == false` is `.NotVerified`. Header field tokens are `bundle.schema`, `manifest.title_id`, `manifest.plan_sha256`, `manifest.target`, `manifest.build_recipe_sha256`, `manifest.entries`, `manifest.payload_sha256`, `ledger.schema`, `ledger.entries`, `receipt.schema`, `receipt.title_id`, `receipt.plan_sha256`, `receipt.manifest_sha256`, `receipt.target`, `receipt.store`, `receipt.vdf_sha256`, and `receipt.verified`.
- Digest validation checks lowercase hex format and equality only. An all-zero 64-character hex string passes format validation. No signature, provenance, or on-disk content verification is performed by this package. Receipts and bundle ledgers are claims validated for shape and cross-agreement; producers own the truth of recorded digests.
- Consumer boundary: the host CLI generates plan, manifest, and receipt JSON and may write or read files. Game simulation and runtime binaries consume `TitleSpec`, `LevelSpec`, `TargetSpec`, and `ContentBinding`, derive schedules with `sample_range` and `ticks_for_frames`, and emit `RunReceipt` and `ReplayReceipt` values. Packaging layers emit `BundleManifest`, `BundleDigestLedger`, and `PackageReceipt` and call `verify_bundle` before publishing.

## Verification commands

Run from the repository root:

```sh
blood --frozen check pkg/title
blood --frozen test pkg/title --engine native
```

The test suite covers title validation and plan digest stability, content validation and ledger digest, tick and sample schedule boundaries and overflow, exact rational frame to tick projection, run and replay receipt validation and mismatch detection, bundle manifest, ledger, and receipt verification, tamper and order failures, and pinned canonical digests.

## Scene, prefab, and transition format (`scene.blood`)

[`scene.blood`](scene.blood) defines the level, prefab, component, scene-stack, and runtime-load contract:

- **Stable IDs:** `EntityId` is a 128-bit stable identifier with canonical lowercase hex, nonzero validation, `named`, `from_stable`, `to_stable`, `instantiate`, and interoperability with `floki_core.StableId`.
- **Components:** `Transform3` (checked millimetre composition), `Collider`, `TriggerVolume`, `InteractProp`, `SpawnPoint`, and `ScriptHook`.
- **Prefabs:** `PrefabEntity`, `Prefab`, `validate_prefab`, `decode_prefab`, `Prefab.digest`, and `merge_prefabs` (stable-ID union, identical-entity dedupe, sorted output, conflict detection, invalid-input rejection).
- **Levels and cooking:** `LevelDocument` with prefab instances and a scene stack, `validate_level`, `decode_level`, `LevelDocument.cook`, `CookedLevel.validate`, `decode_cooked`, `matches_source`, and deterministic digests.
- **Transitions:** `SceneTransition` operations `Push`, `Pop`, and `Replace` applied by `apply_transition` and `apply_transitions` with duplicate, underflow, and overflow rejection; runtime `SceneRuntime` applies transitions atomically.
- **Sparse runtime storage:** generic `EntityTable<T>` keyed by `EntityId` and `SceneRuntime` component accessors. Runtime tables never enter canonical JSON.

## Golden frames and visual regression (`frame.blood`)

[`frame.blood`](frame.blood) defines `FrameCaptureSpec` (scene revision, tick, camera digest, backend, adapter, extent), `GoldenFrame`, `FrameApprovalSubject`, `GoldenCorpus`, `FrameIssue`, `approve_golden_frame`, `frame_approval_digest`, corpus validation, and `compare_rgba_frames`.

- Golden frames require an explicit reviewer approval pin derived from the immutable capture subject plus reviewer; editing pixels, threshold, or metadata invalidates the pin.
- `compare_rgba_frames` returns normalized mean and max channel error, changed pixel count/fraction, pass/fail against a threshold, and a diverging RGBA diff image. The CLI `floki verify frame-diff` decodes RGBA8 PNGs, verifies corpus pins, writes an optional diff PNG, and never approves frames itself.

## Asset receipts, ledgers, and SPDX decisions (`asset.blood`)

[`asset.blood`](asset.blood) defines the pure asset pipeline contract consumed by `floki game cook` and `floki game import`:

- `AssetFormat` (`.Glb`, `.Ktx2`, `.Wav`, `.Exr`, `.Png`), `asset_format_from_path`, `BcRoute` (`auto`, `bc7`, `bc5`, `bc3`), `bc_route_name`, `bc_route_from_name`, and `bc_payload_bytes`.
- `LicenseStatus`, `LicenseDecision` (`declared`, `unspecified`, `validate`), and `spdx_valid` for bounded SPDX expression syntax. `import` requires a declared license; `cook` may record an unspecified decision.
- `AssetLoss`, `AssetReceipt`, `AssetManifestEntry`, `AssetManifest`, `AssetLedger`, `AssetPackageReceipt`, `AssetIssueKind`, `AssetIssue`, `verify_asset_package`, and canonical `.digest()` helpers.
- Path and pipeline validation helpers (`valid_asset_relative_path`, `valid_asset_pipeline`, `valid_asset_kind`) keep cooked asset paths relative, bounded, and sorted.

The host `pkg/cli/game/cook.blood` and `pkg/cli/game/import_cmd.blood` layers perform the actual bounded file reads, codec validation and canonical re-encoding, `.fpak` packing, readback verification, ledger emission, and dev reload digest comparison. The pure package performs no file I/O.

## Current-schema policy

Every title decoder and runtime reader requires an explicit current `schema` field. `json_schema_current` and `json_u32_field_current` reject missing, older, or newer values, and `decode_prefab`, `decode_level`, and `decode_cooked` fail closed before returning data. There is no legacy reader or automatic fallback; any future migration must be a separate explicit offline tool.

Run the package tests with `blood --frozen test pkg/title --engine native`.
