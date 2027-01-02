# Floki film contract

`floki_film` is the zero-host-capability (`caps: []`) Pure Blood library for the generic Floki film pipeline. It defines the show-neutral film specification, validation rules, frame schedule, reel bindings, receipts, delivery manifest, and frame digest ledger shared by host commands and compiled film binaries. Film direction and scene graphs live in Blood packages; canonical JSON encodes generated plans, manifests, and receipts.

## Author a physical scene

Build a [`FilmScene`](scene.blood) for each shutter instant. The [package](package.blood) depends only on `floki_core` and grants no host capabilities. Scene construction and validation need no device or FFI.

- Set `FilmLens` with an orthonormal basis, focus distance and aperture radius in metres. Supply three `FilmVertex` values per `FilmTriangle`, with outward unit normals and linear colour.
- Choose a [`FilmSurface`](material.blood) and use one-based finish and neighbouring face indices. Zero leaves the reference unbound. The shared `FilmFinish` catalog, vertex `FilmContact` fractions and `FilmWeather` describe surface layers. For a patterned surface, `FilmRelief` can follow the original coordinates in `FilmRest`.
- Fill `FilmVolume` in X-fastest order with three radiance channels and extinction per metre. Set the sun, sky and local `FilmLamp` sources. Use `FilmSky` for cloud cover.
- Select `FilmLighting` on the scene. The host chooses `FilmStock` separately for the print.

Call `scene.valid()` to check the physical inputs and references. The [GPU transfer check](../gpu/film.blood) also checks the camera's lamp capacity, strip dimensions, sample limits and memory budget. The [scene tests](scene_tests.blood) construct a complete exposure and exercise invalid inputs and numeric codes.

## Film contract

- **FilmSpec, ShotSpec, DeliverySpec (`spec.blood`):** schema version, film identity, delivery raster and rational frame rate, audio channel count, and ordered half-open shot ranges with shutter settings.
- **Validation (`FilmSpec.validate`):** returns typed `FilmIssue` records for schema, identity, rate, extent, channel count, shot order, duplicate shot IDs, overflow, and shutter limits. No file, device, or host access.
- **Plan digest (`FilmSpec.plan_digest`):** canonical SHA-256 hex digest of the JSON encoding so every later stage can pin the exact film contract.
- **Schedule (`schedule.blood`):** exact frame to 240 Hz tick and 48 kHz sample partitions through `floki_core.RationalRate`, plus shot lookup and checked frame access.
- **Reel bindings (`reel.blood`):** show-neutral provider and source handles with typed validation and canonical SHA-256 digest.
- **Receipts (`receipt.blood`):** generic exposure, frame, shot, and delivery receipts with backend strings, plan and manifest pins, exact clock ranges, sample counts, and deterministic fields.
- **Delivery verification (`deliver.blood`):** delivery manifest, ordered frame digest ledger, rollup digests, receipt agreement checks, and typed delivery issues.
- **Canonical RGBA8 parity harness (`parity.blood`):** pinned frame manifests, candidate result decoding, channel-wise RGBA8 comparison with a default zero-LSB bound, and deterministic SHA-256 parity reports.
- **Five-scene benchmark contract (`benchmark.blood`):** deterministic five-scene plan with fixed raster, clock, sample budgets, and seeds, plus one-scene timing receipt validation.

Host commands (`floki film new/check/build/verify/render/deliver/remux`), the one-binary film runtime in [`pkg/film_host`](../film_host/README.md), rendering, media encoding, and long-form reels are separate layers that consume this package. This package deliberately does not import GPU, render, verify, show, or file-system packages.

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

Canonical digests use the byte order of `std.json.encode`. The ledger feeds one entry at a time into SHA-256. Its pixel and audio rollups hash JSON arrays of digest strings in frame order using the same reusable buffer. The ledger still owns all entries. For valid inputs, hashing and validation need no additional storage proportional to frame count. A discontinuity requires tracking distinct frames outside the contiguous prefix to report duplicates.

`verify_delivery` checks manifest and ledger fields, unique contiguous frames, completeness against the manifest range, both rollups, and receipt agreement with the manifest and its canonical digest.

### `cache.blood`

- `CACHE_SCHEMA = 2`, `CACHE_MAX_LABEL = 64`, `EMPTY_PARAMS_SHA256` (64 zero hex digits).
- `RenderSettings { backend, sample_count = 32, strata = 1, params_sha256 = EMPTY_PARAMS_SHA256 }` pins the backend label token, per-pixel sample count, exposure strata and the canonical render parameter digest. `RenderSettings.validate()` and `RenderSettings.check()` return typed issues for backend, sample count, strata and params digest.
- `CacheKey { schema, plan_sha256, shot_id, first_frame, frames, scope, backend, sample_count, strata, params_sha256 }` is the identity of one reusable shot or frame result. `FilmSpec.shot_cache_key(spec, shot_index, settings)` and `FilmSpec.frame_cache_key(spec, frame, settings)` derive keys from a validated film and settings, copying `params_sha256` from the settings. A changed `params_sha256` produces a different key digest so a `--set` or parameter change can never reuse a cached result from another parameter set.
- `CacheEntry { schema, key, pixel_sha256, audio_sha256 }` is a cached result bound to its exact key. `CacheEntry.validate_for(entry, expected)` distinguishes a changed film plan (`.StalePlan`) from any other key difference including backend, samples, strata or `params_sha256` (`.Mismatch`), and validates both digests.
- `CacheIssueKind` adds `.ParamsDigest` with field name `cache.params_sha256`. Schema version 2 requires `params_sha256` on `RenderSettings`, `CacheKey` and `CacheEntry`; there is no v1 compatibility path.

Both key methods on `FilmSpec` validate the current spec on every call and compute its digest for each successful lookup. Use them for a single request or after editing a spec. For repeated frame requests in a show, load a [FilmPlan](../film_show/README.md#plan-a-film-without-a-device) once and reuse it.

### `parity.blood`

- `PARITY_SCHEMA = 1`, `CANONICAL_FILE_MAX = 256`.
- `bytes_sha256(bytes)` returns the lowercase SHA-256 hex digest of raw bytes.
- `CanonicalFrame { file, png_sha256, rgba_sha256 }` pins one encoded file and its decoded RGBA8 pixels. `CanonicalManifest { tick, frames }` is the ordered frame set shared by baseline manifests and candidate results. Its JSON shape is `{"tick":...,"frames":[{"file":...,"png_sha256":...,"rgba_sha256":...}]}`.
- `CanonicalManifest.validate()` returns `CanonicalIssue` entries for an empty set, invalid or duplicate labels and malformed digests. `check()` fails on the first issue. `digest()` hashes the ordered JSON encoding.
- `CanonicalManifest.decode(bytes)` decodes and validates a manifest or candidate result JSON document. `CanonicalManifest.decode_pinned(bytes, expected_sha256)` checks the raw byte pin before decoding, so a pin is never inferred from the manifest.
- `Rgba8Frame { width, height, pixels }` is one tightly packed top-down RGBA8 frame. `Rgba8Frame.check()` validates positive extents up to 8192 and the exact pixel byte length; `Rgba8Frame.digest()` hashes the raw pixel bytes.
- `ParityBound { max_lsb }` defaults to zero, exact RGBA8 parity; `ParityBound.exact()` returns that default. `FrameDiff { bound_lsb, max_lsb, changed_pixels, changed_samples, first_pixel, first_channel }` and `FrameDiff.passed()` report one channel-wise comparison, including alpha.
- `compare_rgba8(reference, candidate)` and `compare_rgba8_at(reference, candidate, bound)` compare two RGBA8 frames. `compare_canonical_frames(manifest, reference, candidate)` and `compare_canonical_frames_at(manifest, reference, candidate, bound)` compare manifest-bound frame sets and require reference frames to match the manifest `rgba_sha256` digests.
- `FrameParity` is one manifest-bound frame row with both digests, observed difference counts, first differing pixel and channel, and pass state. `ParityReport { schema, tick, manifest_sha256, bound_lsb, frames }` exposes `ParityReport.passed()` and `ParityReport.digest()`.

#### Verify rendered frames one at a time

Start with `let run = floki_film.CanonicalParity.start(manifest_bytes, reviewed_sha256)?`. Supply the independently reviewed pin for the original JSON bytes. The report's `manifest_sha256` identifies the canonical JSON encoding, which can differ from the original whitespace.

For each rendered frame, pass its actual tick and filename from the render schedule, the reference PNG bytes and the candidate `Rgba8Frame`. The [host PNG decoder](../interop/png.blood) can supply the reference pixels in a callback.

```blood
run.push(tick, file, png, candidate, { bytes =>
    let codec = floki_interop.PngCodec {}
    let image = codec.decode(bytes)?
    floki_film.Rgba8Frame {
        width: image.extent.width, height: image.extent.height, pixels: image.pixels,
    }
})?
```

The [verifier](parity.blood) checks the tick, next label and encoded digest before decoding. It checks the decoded reference digest, both layouts and matching dimensions, then compares every RGBA sample at zero LSB. Release the images after each call. A malformed input, decoder failure or extra frame invalidates the run. A pixel difference records a failed row so the remaining frames can still be measured.

Call `let report = run.finish()?` after the last frame. Missing frames fail here. Require `report.passed()` for exact parity and inspect the [tests](parity_tests.blood) for the diagnostic fields. The batch functions above accept already decoded, positionally ordered inputs and cannot verify encoded bytes or candidate labels.

### `benchmark.blood`

- `BENCHMARK_SCHEMA = 1`, `BENCHMARK_RECEIPT_SCHEMA = 1`, `BENCHMARK_SCENE_COUNT = 5`.
- `BenchmarkScene` lists `.CoatedGlass`, `.SkinWax`, `.MacroHair`, `.SimulationVolume`, and `.EditorialRoundTrip`; `BenchmarkScene.id()` returns the stable lower-kebab identifier.
- `BenchmarkSceneSpec { kind, id, width, height, fps_num, fps_den, frame, tick, samples_per_pixel, reference_samples, seed }` pins one deterministic scene. `benchmark_plan()` returns the five scenes at 1920x1080, 30 fps, frame 12, tick 96: the four rendering scenes use 64 samples per pixel against 4096-sample references with fixed seeds, and the editorial round trip uses zero samples.
- `BenchmarkPlan { schema, scenes }` exposes `validate()`, `check()`, `digest()`, and `scene(kind)`. `BenchmarkIssueKind` with stable dotted field names; `BenchmarkIssue { kind, index }` names the offending scene or the expected canonical scene order position for a missing scene, and uses the maximum u64 for schema, count and receipt issues.
- `BenchmarkTiming { setup_ns, work_ns, readback_ns, resolve_ns, total_ns }` holds monotonic host-measured spans; stage values are zero when unused, their checked sum cannot exceed `total_ns`, and no wall-clock date or device handle is stored.
- `BenchmarkReceipt { schema, plan_sha256, backend, scene, samples_per_pixel, output_sha256, replay_sha256, timing, peak_memory_bytes }` is one scene measurement pinned to a plan. `BenchmarkReceipt.validate_for(receipt, plan)`, `check_for(receipt, plan)`, and `digest()` validate schema, plan digest, backend label token, scene and sample agreement, digest format, deterministic replay equality, timing order, and positive peak memory. The contract never runs a scene, opens a timer, or creates a receipt.

### Linear reference manifest

The [schema 2 LinearReference](linear.blood) is shared by the [CPU reference writers](../film_host/reference.blood) and the [offline comparator](../cli/linear/comparison.blood). Its required `subject` is either `Workload { scene }` or `Calibration { slot, inputs_sha256 }`. The [glass exporter](../film_host/README.md#publish-a-coated-glass-cpu-reference) identifies the coated prism as a workload and returns its reviewed input pin alongside the manifest digest. A calibration borrows the slot's clock and sample budget and binds the reviewed [LinearChartInputs](linear.blood) digest to the RGB plane. Both require an independent manifest pin. The comparator rejects schema 1 and missing subjects.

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

The contract types and validators are written from scratch in Pure Blood 0.0.30 with no FFI, no third-party libraries, no file access, no device access, and no clock reads. Deterministic JSON uses `std.json`; digests hash with `std.crypto.sha256` and render as lowercase hex through `std.enc.hex_32`. These modules are contract and verification logic only. They do not render frames, capture GPU exposures, decode images, time work, encode or mux media, read or write files, or execute a backend; host layers own all I/O, image decoding, device work, and measurement and produce the values recorded in these structs.

## Limits

- The delivery extents must be positive, even, and no larger than 8192 pixels per side.
- Shutter angles are 1 through 360000 millidegrees and shutter samples are 1 through 16.
- Shots must be nonempty, uniquely named, ordered, contiguous from frame zero, and free of u64 overflow.
- Schedules are pure functions of the film rate and frame index; they never read wall-clock time or a device.
- Reel IDs must be non-blank and unique within `validate_reels`. Reel keys are 1 through 256 printable ASCII bytes with no whitespace or control bytes. Digests are exactly 64 lowercase hexadecimal digits.
- Receipt backends are 1 through 64 printable ASCII bytes with no whitespace or control bytes. Shot IDs must be non-blank. Sample counts are 1 through 65536. Exposure strata are 1 through 16 with `stratum < strata`.
- Receipt tick and sample ranges must be nonempty with `start < end`. Shot and delivery frame ranges require `frames > 0` and must not overflow u64 when added to `first_frame`.
- Delivery manifest ranges require `frames > 0` and must not overflow u64. Ledger entries must be strictly ascending, unique, and contiguous from the first entry; verification also requires completeness over the manifest range and matching pixel and audio rollups.
- Digest format checks accept any 64 lowercase hexadecimal digits. Canonical verification hashes the supplied bytes against the pins. The host owns the trusted source of those pins and the image decoder.
- Receipts are not cross-checked against `FilmSpec` clock partitions in this milestone; hosts derive tick and sample ranges from the schedule before constructing a receipt.
- Canonical manifest file labels are 1 through 256 printable ASCII bytes with no whitespace, slash, backslash, or dot-only name. RGBA8 frames allow positive extents up to 8192 and require exactly `width * height * 4` pixel bytes. Parity compares all four channels including alpha; a nonzero bound must be supplied explicitly and cannot be inferred from digest equality.
- Benchmark plans require exactly five scenes, each kind once, matching deterministic IDs, even positive extents up to 8192, a consistent rate and 240 Hz tick, and sample budgets within receipt limits. Receipts pin the plan digest and require equal output and replay digests; timing values are supplied by a host and never measured by this package.
