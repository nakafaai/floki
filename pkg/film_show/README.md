# Film direction

`floki_film_show` defines the interface between an authored film and its runtime. A show provides a [FilmShow](show.blood) layer. Its only dependencies are the [film contract](../film/README.md), [core clocks](../core/README.md), [audio](../audio/README.md) and [color](../color/README.md). The package has empty capabilities and no native interface.

| Module | Responsibility |
| --- | --- |
| [show.blood](show.blood) | Shot cards, exposure data, proof inputs and findings, and the seven operations of `FilmShow`. |
| [plan.blood](plan.blood) | `FilmPlan.load`, borrowed shot and scene data, shot cache keys and on-demand `FilmFramePlan` values. |
| [selection.blood](selection.blood) | Shot and reel lookup, contiguous frame ranges and deterministic shards. |
| [validation.blood](validation.blood) | Validation of reel assignments and scene cards, plus indexed findings from `FilmPlan.lint`. |
| `params.blood` | `FilmParams` schema 1: samples (default 32), optional explicit strata, seed (default 12743127), `FilmStock` (default `.Natural`), denoise flag, display view (default `srgb`), preview width (960) and preview samples (8). Validation, canonical SHA-256 digest and `--set key=value` rules. |
| `clock.blood` | `FilmClock` and `FilmInstant`: exact rational frame rate, 240 Hz tick and 48 kHz sample projection, centered shutter window `open=(360000-angle)/720000`, `close=(360000+angle)/720000`, per-phase midpoint `open+(2k+1)*(close-open)/(2n)`, and deterministic exposure and print seed derivation. |

## Plan a film without a device

Within a `FilmShow` layer, call `floki_film_show.FilmPlan.load(preset, overrides, backend)`. The backend is a cache label supplied by the caller. It opens no device. Loading checks the spec, rate, frame count, reels, scene cards, parameters, ordered overrides and per-shot sample counts. `FilmPlan.lint` uses the same checks and reports indexed findings. Neither operation requests exposure, audio or proof.

```blood
let film = floki_film_show.FilmPlan.load("main", [], "dxr")?
let shot = film.shot_plan(0)?
let selection = film.select_frames(shot.first_frame, shot.frames)?
let first = film.frame_plan(selection.first_frame)?
assert first.shot == shot.shot
```

The plan retains shots, reels and cards. `spec()`, `reel_plan()`, `params()` and `shot_plan(index)` borrow their data. `scenes()` and `shot_plans()` return slices. A report that needs ownership can consume the plan with `into_catalog()`.

Loading uses the verified reel plan digest for every shot key. Each frame request finds the last shot starting at or before that frame by binary search. The incoming shot owns the cut, and a request at or beyond `total_frames()` returns `.OutOfRange`. Lookup takes O(log shots) and allocates no index. The returned frame owns a copy of the shot key with frame scope and the requested sample count and strata. The backend and both digests stay fixed, even for a preview override. Load a new plan when the show or its parameters change.

Use `select_film()`, `select_shot(id_or_index)`, `select_reel(id_or_index)`, `select_frames(first, count)` or `select_shard(index, count)`. IDs take precedence over zero-based decimal indices. Iterate `selection.first_frame..selection.end_frame()` and call `frame_plan(frame)` only for frames you need. Ranges stay compact regardless of duration. Each frame carries absolute tick and sample intervals, shutter strata, deterministic seeds and a cache key. `frame_plan_at` accepts a different sample budget and optional strata for a still.

### Select a cut for two formats

Call `film.select_paired(other, start, end, samples)` with two loaded plans for distinct raster sizes. Both must describe the same film ID, ordered shot IDs and lengths, rational frame rate and channel count. The returned `FilmSelection` applies to both plans.

Pass absolute `floki_core.RationalTime` endpoints on frame boundaries and the expected half-open `floki_core.IndexRange` in 48 kHz sample frames. The exclusive end may equal the source end. A shifted interval fails even if the sample count matches. At 30000/1001 fps, [frames 3 through 5](plan_tests.blood) occupy samples `[4804, 9609)` because each absolute boundary rounds down independently. This checks timing before rendering. The show and host still verify the actual audio and picture.

## Describe motion and overlays

The [film host](../film_host/README.md#lint-before-rendering) visits each exact shutter instant during `--lint`. The [exposure contract](show.blood) accepts the following data alongside the scene.

- Set `entities` to the subjects evaluated by the same blocking and simulation that built the scene. Give each `FilmEntity` a stable numeric `id`, a position in metres, a forward direction, velocity in metres per second and a bounding `diameter` in metres. Include visibility and opacity in the range 0 to 1. An omitted subject becomes hidden. A change of triangle order has no effect on identity.
- Supply visible `FilmOverlay` pairs in `overlays`. Use the foreground and background sRGB display colours after compositing, each with three channels from 0 to 1. Set `large_or_ui` only for large text and UI components.
- Set `luminance` to the scene's linear luminance relative to white before the shutter. An entity can supply its own linear `luminance` and multiplicative `exposure` gain.

The arrays default to empty. Existing shows still get camera and scene checks. The host cannot recover actor identities or text colours from a triangle stream. Check the report's sample counts for coverage. `FilmPlan.inspect` returns the plan and indexed admission diagnostics from one resolution without sampling the show.

## Write a show

1. Return a `floki_film.FilmSpec`, contiguous reel assignments and one scene card per shot.
2. Select sampling, stock and display parameters with `FilmParams`.
3. Produce a `floki_film.FilmScene` for the supplied `FilmInstant`. Use the same time and seed for a repeated request. Fetching files or opening a device is outside this service.
4. Return 48 kHz PCM for the requested half-open sample span. Use absolute sample positions for cuts and resumed renders.
5. Check the completed frame ledger with `proof`. The [film host](../film_host/README.md) owns device submission and delivery.

Run `blood --frozen test pkg/film_show` in the Floki workspace. A generated show lives in `show/direction.blood`, with its own `show/package.blood`. Check the direction package independently with `blood --frozen check show` from the generated project after locking and fetching dependencies. A separate full binary build checks the device path.
