# Floki film contract

`floki_film` is Floki's zero-host-capability (`caps: []`) Pure Blood contract library for the film pipeline. Its [package manifest](package.blood) depends only on `floki_core`, with zero FFI, zero file or device access, and zero clock reads; it excludes GPU, render, verify, show, and host packages ([source-boundary.md](../../docs/source-boundary.md)).

**Authoring vs. generated-artifact boundary:** Authored show direction, shot scripts, and scene graphs live in Pure Blood packages ([`floki_film_show`](../film_show/README.md)). Canonical `std.json` encodes only generated contract artifacts (plans, schedules, manifests, reference records, and receipts), hashed with `std.crypto.sha256` and formatted as 64 lowercase hex digits via `std.enc.hex_32`. Host CLI commands (`floki film new/check/build/verify/render/deliver/remux`), [`pkg/film_host`](../film_host/README.md), rendering, and media encoding consume this layer.

## Module map

| Modules | Schema / scope | Responsibility |
| --- | --- | --- |
| [`spec.blood`](spec.blood), [`schedule.blood`](schedule.blood) | `FILM_SCHEMA = 1`, 240 Hz / 48 kHz | `FilmSpec`, `DeliverySpec`, `ShotSpec`, `validate()`, `plan_digest()`, `total_frames()`, `RationalRate` partitions, `shot_at()` |
| [`scene.blood`](scene.blood), [`material.blood`](material.blood) | Pure scene data | `FilmScene`, `FilmLens`, geometry, `FilmVolume`, emitters, `FilmLighting`/`FilmStock`, `FilmSurface`, `FilmFinish`, `FilmRelief`/`FilmRest` |
| [`reel.blood`](reel.blood), [`preset.blood`](preset.blood), [`shard.blood`](shard.blood) | `REEL_* = 1`, `PRESET_SCHEMA = 1`, `RENDER_PLAN_SCHEMA = 1` | `ReelBinding`/`ReelPlan`, `DeliveryTarget`/`DeliveryPreset`, `RenderShardPlan` (`<= 4096` shards) |
| [`cache.blood`](cache.blood) | `CACHE_SCHEMA = 2` | `RenderSettings` (required `params_sha256`), `CacheKey`, `CacheEntry`, `shot_cache_key()`, `frame_cache_key()` |
| [`receipt.blood`](receipt.blood), [`deliver.blood`](deliver.blood) | `RECEIPT_SCHEMA = 1`, `DELIVERY_SCHEMA = 1` | Exposure/frame/shot/delivery receipts, `DeliveryManifest`, `FrameDigestLedger`, `verify_delivery()`, `check_delivery()` |
| [`parity.blood`](parity.blood), [`linear.blood`](linear.blood) | `PARITY_SCHEMA = 1`, `LINEAR_REFERENCE_SCHEMA = 2` | Pinned `CanonicalManifest`, streaming `CanonicalParity`, `Rgba8Frame`, `ParityReport`, `LinearReference`, `LinearChartInputs` |
| [`benchmark.blood`](benchmark.blood) | `BENCHMARK_SCHEMA = 1`, 5 scenes | Deterministic `BenchmarkPlan`, host-measured `BenchmarkTiming`, `BenchmarkReceipt` |

## Author a physical scene

Build a [`FilmScene`](scene.blood) per shutter instant with no device or FFI:

- Set `FilmLens` (orthonormal basis, focus distance, aperture radius in metres) and three `FilmVertex` entries per `FilmTriangle` (outward unit normals, linear colour).
- Pick a [`FilmSurface`](material.blood) with one-based finish and neighbour indices (`0` = unbound), layering `FilmFinish`, vertex `FilmContact`, `FilmWeather`, and `FilmRelief` over `FilmRest`.
- Fill `FilmVolume` in X-fastest order (three radiance channels + extinction/m), add sun, `FilmSky`, and local `FilmLamp` emitters, and select `FilmLighting` (`FilmStock` is chosen by the host for print).

Call `scene.valid()` to check physical inputs and references. The [GPU transfer check](../gpu/film/host/camera.blood) enforces lamp capacity, strip dimensions, sample limits, and memory budget; see [`scene_tests.blood`](scene_tests.blood).

## Contract workflows

- **Reels, presets, and shards:** `reel.blood` binds provider/source keys (`.Procedural`, `.Scene`, `.Footage`, `.Audio`) with SHA-256 pins and resolves contiguous shot spans via `FilmSpec.reel_plan()`. `preset.blood` validates delivery targets and optional codec/container tokens without naming an encoder. `shard.blood` splits validated films into half-open shards with exact frame, 240 Hz tick, and 48 kHz sample boundaries.
- **Cache keys (`CACHE_SCHEMA = 2`):** `RenderSettings` pins `backend`, `sample_count` (`32`), `strata` (`1`), and `params_sha256` (`EMPTY_PARAMS_SHA256`; no v1 path) so `--set` overrides never collide. `CacheEntry.validate_for` separates `.StalePlan` from `.Mismatch`. Reuse a [`FilmPlan`](../film_show/README.md#plan-a-film-without-a-device) for repeated show lookups.
- **Receipts and delivery:** Receipts pin backend tokens, plan/manifest digests, and half-open `ReceiptRange` clocks with no device handles or wall-clock times. `verify_delivery` validates manifest and ledger fields, unique contiguous frames covering the manifest range, order-sensitive JSON-array SHA-256 pixel/audio rollups, and receipt agreement.
- **Canonical RGBA8 parity:** Start `let run = floki_film.CanonicalParity.start(manifest_bytes, reviewed_sha256)?` with an independently reviewed raw-JSON pin, then stream frames with a decode callback (such as the [host PNG decoder](../interop/png.blood)):

```blood
run.push(tick, file, png, candidate, { bytes =>
    let img = (floki_interop.PngCodec {}).decode(bytes)?
    floki_film.Rgba8Frame { width: img.extent.width, height: img.extent.height, pixels: img.pixels }
})?
```

`CanonicalParity` checks tick, label, and encoded digest before decoding, verifies reference digest and layout, and compares all four RGBA channels at `ParityBound.exact()` (`max_lsb = 0`). Finish with `run.finish()?` and require `report.passed()` ([`parity_tests.blood`](parity_tests.blood)).
- **Linear reference manifest:** Schema-2 [`LinearReference`](linear.blood) is shared by [CPU reference writers](../film_host/reference.blood) and the [offline comparator](../cli/linear/comparison.blood). Its required `subject` is `Workload { scene }` ([coated glass exporter](../film_host/README.md#publish-a-coated-glass-cpu-reference)) or `Calibration { slot, inputs_sha256 }` (binding `LinearChartInputs.digest()` to RGB). Both require an independent pin; schema 1 and missing subjects fail.

### `benchmark.blood`

Defines the deterministic five-scene benchmark contract (`BENCHMARK_SCHEMA = 1`, `BENCHMARK_RECEIPT_SCHEMA = 1`, `BENCHMARK_SCENE_COUNT = 5`):

- **Workloads (`BenchmarkScene`):** `.CoatedGlass` (`coated-glass`), `.SkinWax` (`skin-wax`), `.MacroHair` (`macro-hair`), `.SimulationVolume` (`simulation-volume`), and `.EditorialRoundTrip` (`editorial-round-trip`).
- **Plan (`benchmark_plan()`):** fixes all five scenes at `1920x1080`, `30 fps`, frame `12`, tick `96` (`240 Hz`). Render scenes use `64` spp against `4096`-sample references with fixed seeds; editorial uses `0` spp. `BenchmarkPlan` exposes `validate()`, `check()`, `digest()`, and `scene(kind)`.
- **Timing and receipts:** `BenchmarkTiming` (`setup_ns`, `work_ns`, `readback_ns`, `resolve_ns`, `total_ns`) holds monotonic host-measured spans whose checked stage sum cannot exceed `total_ns`. `BenchmarkReceipt.validate_for` / `check_for` enforce plan digest, backend token, scene/sample match, `output_sha256 == replay_sha256`, timing order, and positive `peak_memory_bytes`. This package never executes scenes or timers.

## Limits

- Delivery: positive even extents `<= 8192`; audio channels `1..=2`; shutter `1..=360000` mdeg and `1..=16` samples; nonempty uniquely named contiguous shots from frame `0` without `u64` overflow.
- Tokens and digests: 64 lowercase hex digits; backend/codec/container/cache labels `1..=64` and reel keys or canonical filenames `1..=256` printable ASCII (no whitespace/controls; filenames forbid slashes and dot-only names).
- Budgets: samples `1..=65536`; strata `1..=16` (`stratum < strata`); shards `1..=4096`; half-open ranges require `start < end` and `frames > 0`; RGBA8 frames require positive extents `<= 8192` and `width * height * 4` bytes.
- Boundary: hosts own trusted pins, image decoders, timers, and schedule-derived receipt clock ranges (receipts are not cross-checked against `FilmSpec` partitions here).

## Verification

```sh
blood --frozen test pkg/film
```
