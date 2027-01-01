# Film direction

`floki_film_show` defines the interface between an authored film and its runtime. A show provides a [FilmShow](show.blood) layer. Its only dependencies are the [film contract](../film/README.md), [core clocks](../core/README.md), [audio](../audio/README.md) and [color](../color/README.md). The package has empty capabilities and no native interface.

| Module | Responsibility |
| --- | --- |
| [show.blood](show.blood) | Shot cards, exposure data, proof inputs and findings, and the seven operations of `FilmShow`. |
| `params.blood` | `FilmParams` schema 1: samples (default 32), optional explicit strata, seed (default 12743127), `FilmStock` (default `.Natural`), denoise flag, display view (default `srgb`), preview width (960) and preview samples (8). Validation, canonical SHA-256 digest and `--set key=value` rules. |
| `clock.blood` | `FilmClock` and `FilmInstant`: exact rational frame rate, 240 Hz tick and 48 kHz sample projection, centered shutter window `open=(360000-angle)/720000`, `close=(360000+angle)/720000`, per-phase midpoint `open+(2k+1)*(close-open)/(2n)`, and deterministic exposure and print seed derivation. |

## Write a show

1. Return a `floki_film.FilmSpec`, contiguous reel assignments and one scene card per shot.
2. Select sampling, stock and display parameters with `FilmParams`.
3. Produce a `floki_film.FilmScene` for the supplied `FilmInstant`. Use the same time and seed for a repeated request. Fetching files or opening a device is outside this service.
4. Return 48 kHz PCM for the requested half-open sample span. Use absolute sample positions for cuts and resumed renders.
5. Check the completed frame ledger with `proof`. The [film host](../film_host/README.md) owns device submission and delivery.

Run `blood --frozen test pkg/film_show` in the Floki workspace. A generated show lives in `show/direction.blood`, with its own `show/package.blood`. Check the direction package independently with `blood --frozen check show` from the generated project after locking and fetching dependencies. A separate full binary build checks the device path.
