# Floki film contract

`floki_film` is the zero-host-capability (`caps: []`) Pure Blood library for the generic Floki film pipeline. It defines the show-neutral film specification, validation rules, frame schedule, reel bindings, receipts, delivery manifest and frame digest ledger that host commands and consumer film binaries share. Film content stays in Blood packages; JSON is only a generated plan and receipt encoding, never the authoring source.

## Scope in this milestone

This slice contains the stable contract foundation:

- **FilmSpec, ShotSpec, DeliverySpec (`spec.blood`):** schema version, film identity, delivery raster and rational frame rate, audio channel count, and ordered half-open shot ranges with shutter settings.
- **Validation (`FilmSpec.validate`):** returns typed `FilmIssue` records for schema, identity, rate, extent, channel count, shot order, duplicate shot IDs, overflow, and shutter limits. No file, device, or host access.
- **Plan digest (`FilmSpec.plan_digest`):** canonical SHA-256 hex digest of the JSON encoding so every later stage can pin the exact film contract.
- **Schedule (`schedule.blood`):** exact frame to 240 Hz tick and 48 kHz sample partitions through `floki_core.RationalRate`, plus shot lookup and checked frame access.
- **Reel bindings (`reel.blood`):** show-neutral provider and source handles with typed validation and canonical SHA-256 digest.
- **Receipts (`receipt.blood`):** generic exposure, frame, shot, and delivery receipts with backend strings, plan and manifest pins, exact clock ranges, sample counts, and deterministic fields.
- **Delivery verification (`deliver.blood`):** delivery manifest, ordered frame digest ledger, rollup digests, receipt agreement checks, and typed delivery issues.

Host commands (`floki film new/check/build/preview/render/deliver`), rendering, media encoding, and long-form reels are separate layers that consume this package. This package deliberately does not import GPU, render, verify, show, or file-system packages.

## Exports

### `reel.blood`

- `REEL_SCHEMA = 1`, `REEL_MAX_KEY = 256`.
- `ReelKind`: `.Procedural`, `.Scene`, `.Footage`, `.Audio`; `ReelKind.is_provider()` is true for procedural and scene reels and false for footage and audio reels.
- `ReelBinding { schema, id, kind, key, sha256 }`: `key` is the provider key for procedural and scene reels, or the source key for footage and audio reels. `sha256` pins provider parameters or source content. No file is opened and no show name is embedded.
- `ReelIssueKind`: `.Schema`, `.EmptyId`, `.EmptyKey`, `.BadKey`, `.BadDigest`, `.DuplicateId`; `ReelIssueKind.field()` returns stable dotted names. `ReelIssue { kind, index }` uses the maximum u64 index for standalone binding issues.
- `ReelBinding.validate()`, `ReelBinding.check()`, `ReelBinding.digest()`, and `validate_reels(bindings)` for list validation with duplicate ID detection and binding indexes.

### `receipt.blood`

- `RECEIPT_SCHEMA = 1`, `RECEIPT_MAX_SAMPLES = 65536`, `RECEIPT_MAX_STRATA = 16`, `RECEIPT_MAX_BACKEND = 64`.
- `valid_sha256_hex(value)`: true only for exactly 64 lowercase hexadecimal digits.
- `ReceiptRange { start, end }` with `ReceiptRange.from_index(floki_core.IndexRange)`. Ranges are half-open and must satisfy `start < end`.
- `ReceiptField` with `ReceiptField.name()` stable dotted names; `ReceiptIssueKind`: `.Schema`, `.Missing`, `.Format`, `.Digest`, `.Range`, `.Order`, `.SampleCount`, `.Stratum`; `ReceiptIssue { kind, field }`.
- `ExposureReceipt { schema, backend, plan_sha256, frame, stratum, strata, ticks, samples, sample_count, seed, pixel_sha256 }`: one shutter exposure stratum. `seed` is the deterministic sampling seed.
- `FrameReceipt { schema, backend, plan_sha256, frame, ticks, samples, sample_count, pixel_sha256, audio_sha256 }`: one completed frame.
- `ShotReceipt { schema, backend, plan_sha256, shot_id, first_frame, frames, ticks, samples, sample_count, pixel_sha256, audio_sha256 }`: one completed shot over a half-open frame range.
- `DeliveryReceipt { schema, backend, plan_sha256, manifest_sha256, first_frame, frames, ticks, samples, sample_count, pixel_sha256, audio_sha256 }`: one delivered range pinned to its manifest digest.
- Each receipt exposes `validate()`, `check()`, and `digest()`. `sample_count` is the per-pixel sample count. Receipts contain no device types and no wall-clock timestamps.

### `deliver.blood`

- `DELIVERY_SCHEMA = 1`.
- `DeliveryManifest { schema, film_id, plan_sha256, first_frame, frames, sample_count, pixel_sha256, audio_sha256 }`: declared delivery range. Its pixel and audio digests are order-sensitive rollups of the frame ledger digests.
- `FrameDigestEntry { frame, pixel_sha256, audio_sha256 }` and `FrameDigestLedger { schema, entries }`.
- `DeliveryIssueKind`: `.Schema`, `.EmptyFilmId`, `.BadDigest`, `.BadRange`, `.BadSampleCount`, `.EmptyLedger`, `.DuplicateFrame`, `.NonContiguous`, `.Incomplete`, `.DigestMismatch`, `.ReceiptMismatch`; `DeliveryIssueKind.field()` returns stable dotted names; `DeliveryIssue { kind, frame }` names the offending frame for ledger issues.
- `DeliveryManifest.validate()`, `DeliveryManifest.digest()`, `FrameDigestLedger.validate()`, `FrameDigestLedger.digest()`, `FrameDigestLedger.pixel_sha256()`, `FrameDigestLedger.audio_sha256()`, `verify_delivery(manifest, ledger, receipt)`, and `check_delivery(manifest, ledger, receipt)`.

Canonical digests use deterministic `std.json.encode` field order followed by `std.crypto.sha256`. The ledger pixel and audio rollups hash the JSON array of per-frame digest strings in ledger order. `verify_delivery` checks manifest and ledger fields, unique contiguous frames, completeness against the manifest range, both rollups, and receipt agreement with the manifest and its canonical digest.

## Example

```blood
let film = floki_film.FilmSpec {
    id: "kopi-malam",
    title: "Kopi Malam",
    delivery: floki_film.DeliverySpec { width: 1920, height: 1080, fps_num: 24 },
    shots: [
        floki_film.ShotSpec { id: "SC01", first_frame: 0, frames: 48 },
    ],
}
assert film.validate().is_empty()
let digest = film.plan_digest()

let binding = floki_film.ReelBinding {
    id: "reel-main",
    kind: .Procedural,
    key: "provider.main",
    sha256: film.plan_digest(),
}
assert binding.validate().is_empty()
let binding_digest = binding.digest()

let ledger = floki_film.FrameDigestLedger {
    entries: [
        floki_film.FrameDigestEntry {
            frame: 0,
            pixel_sha256: binding.sha256.clone(),
            audio_sha256: binding.sha256.clone(),
        },
    ],
}
let manifest = floki_film.DeliveryManifest {
    film_id: film.id.clone(),
    plan_sha256: film.plan_digest(),
    frames: 1,
    sample_count: 32,
    pixel_sha256: ledger.pixel_sha256(),
    audio_sha256: ledger.audio_sha256(),
}
let receipt = floki_film.DeliveryReceipt {
    backend: "cpu-reference",
    plan_sha256: film.plan_digest(),
    manifest_sha256: manifest.digest(),
    first_frame: 0,
    frames: 1,
    ticks: floki_film.ReceiptRange { start: 0, end: 8 },
    samples: floki_film.ReceiptRange { start: 0, end: 1600 },
    sample_count: 32,
    pixel_sha256: manifest.pixel_sha256.clone(),
    audio_sha256: manifest.audio_sha256.clone(),
}
assert receipt.validate().is_empty()
assert floki_film.verify_delivery(manifest, ledger, receipt).is_empty()
```

## Provenance

The contract types and validators are written from scratch in Pure Blood 0.0.26 with no FFI, no third-party libraries, no file access, no device access, and no clock reads. Deterministic JSON uses `std.json`; digests use `std.crypto.sha256` and `std.enc.hex_32`. These modules are contract and verification logic only. They do not render frames, capture GPU exposures, encode or mux media, read or write files, or execute a backend; host layers own all I/O and device work and produce the values recorded in these structs.

## Limits

- The delivery extents must be positive, even, and no larger than 8192 pixels per side.
- Shutter angles are 1 through 360000 millidegrees and shutter samples are 1 through 16.
- Shots must be nonempty, uniquely named, ordered, contiguous from frame zero, and free of u64 overflow.
- Schedules are pure functions of the film rate and frame index; they never read wall-clock time or a device.
- Reel IDs must be non-blank and unique within `validate_reels`. Reel keys are 1 through 256 printable ASCII bytes with no whitespace or control bytes. Digests are exactly 64 lowercase hexadecimal digits.
- Receipt backends are 1 through 64 printable ASCII bytes with no whitespace or control bytes. Shot IDs must be non-blank. Sample counts are 1 through 65536. Exposure strata are 1 through 16 with `stratum < strata`.
- Receipt tick and sample ranges must be nonempty with `start < end`. Shot and delivery frame ranges require `frames > 0` and must not overflow u64 when added to `first_frame`.
- Delivery manifest ranges require `frames > 0` and must not overflow u64. Ledger entries must be strictly ascending, unique, and contiguous from the first entry; verification also requires completeness over the manifest range and matching pixel and audio rollups.
- Digest checks validate format and equality only. An all-zero 64-character lowercase hex string passes format validation. No signature, provenance, or content verification is performed by this package.
- Receipts are not cross-checked against `FilmSpec` clock partitions in this milestone; hosts derive tick and sample ranges from the schedule before constructing a receipt.
