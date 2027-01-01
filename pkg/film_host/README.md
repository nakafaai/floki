# Film host runtime

`floki_film_host` is the Pure Blood generic runtime for Blood-authored films. It owns `FilmParams`, exact rational shutter clocks, the `FilmShow` service seam, `FilmHost` validation and selection, the DXR `Painter` and capture path, offline layout reports, still and frame rendering, frame directory verification and the film binary CLI. It carries no show names, show data or authored plan JSON; a show package supplies one `FilmShow` layer and compiles with the host into one binary.

## Modules

| Module | Responsibility |
| --- | --- |
| `params.blood` | `FilmParams` schema 1: samples (default 32), optional explicit strata, seed (default 12743127), `FilmStock` (default `.Natural`), denoise flag, display view (default `srgb`), preview width (960) and preview samples (8). Validation, canonical SHA-256 digest and `--set key=value` rules. |
| `clock.blood` | `FilmClock` and `FilmInstant`: exact rational frame rate, 240 Hz tick and 48 kHz sample projection, centered shutter window `open=(360000-angle)/720000`, `close=(360000+angle)/720000`, per-phase midpoint `open+(2k+1)*(close-open)/(2n)`, and deterministic exposure and print seed derivation. |
| `show.blood` | `FilmShow` service, the `FilmDevice` native seam and show-facing types: `FilmSceneCard`, `FilmExposure`, `FilmExposureRecord`, `FilmProofInput` and `FilmProofIssue`. |
| `host.blood` | `FilmHost.load(preset, overrides)` validation order, `FilmShotPlan`, `FilmFramePlan`, reel lookup and contiguous selections for film, shot, reel, frame range and shard. |
| `layout.blood` | CPU-only `--lint`, `--params` and `--dump-layout` reports with scene cards, frame plans, cache keys and `FilmScene.transfer` lower bounds. |
| `painter.blood` | `Painter` concrete `impl floki_gpu.FilmSequence`: precomputed per-phase scenes, strip validation, weighted sensor accumulation, optional CPU `floki_render.resolve_film` and GPU `FilmDevelopment` print. |
| `capture.blood` | Offline optics admission, Windows DXR `expose_shutter_windows` capture, development receipt, PNG write with immediate decode readback. |
| `still.blood` | `--still`, `--stills`, `--preview`, `--crop` and `--pick` operations and report types. |
| `render.blood` | `--render` contiguous frame output, frame digest ledger, master 24-bit WAV, validated on-disk cache with resume, and honest unsupported delivery report. |
| `verify.blood` | Offline `--verify --frames DIR`: ledger, receipt, PNG decode, clock, seed, development schedule and `FilmShow.proof` checks. |
| `cli.blood` | Film binary argv parser, dispatch, JSON reports and exit codes 0 success, 1 findings or failure, 2 usage. |

## Show boundary

A show package implements `floki_film_host.FilmShow` with a Blood layer and provides it at the binary root:

```blood
priv layer Film(state: ShowState): floki_film_host.FilmShow {
    fn spec(preset: str) -> floki_film.FilmSpec fails { floki_core.FlokiError } { .. }
    fn reels(spec: floki_film.FilmSpec) -> Vec<floki_film.ReelAssignment> fails { floki_core.FlokiError } { .. }
    fn scenes(spec: floki_film.FilmSpec) -> Vec<floki_film_host.FilmSceneCard> fails { floki_core.FlokiError } { .. }
    fn params(spec: floki_film.FilmSpec) -> floki_film_host.FilmParams fails { floki_core.FlokiError } { .. }
    fn exposure(at: floki_film_host.FilmInstant) -> floki_film_host.FilmExposure fails { floki_core.FlokiError } { .. }
    fn audio(spec: floki_film.FilmSpec, span: floki_core.IndexRange) -> floki_audio.Pcm fails { floki_core.FlokiError } { .. }
    fn proof(input: floki_film_host.FilmProofInput) -> Vec<floki_film_host.FilmProofIssue> fails { floki_core.FlokiError } { .. }
}

priv layer FilmDeviceLive: floki_film_host.FilmDevice needs { std.Unsafe, floki_gpu.GpuHost } {
    fn expose(request: floki_gpu.DxQueryRequest, first: floki_gpu.FilmStrip, phases: u32,
        mut painter: floki_film_host.Painter, reflection: [u8], module: [u8])
        fails { floki_core.FlokiError } {
        floki_gpu.expose_shutter_windows(request, first, phases, mut painter,
            reflection, module) catch {
            error => fail .Unsupported { feature: "DXR film $error" },
        }
    }
    fn print(request: floki_gpu.DxQueryRequest, settings: floki_gpu.FilmDevelopment,
        pixels: [floki_core.LinearRgb], moments: [floki_gpu.FilmMoments],
        modules: [floki_gpu.DxComputeModule]) -> floki_gpu.DxComputeReport
        fails { floki_core.FlokiError } {
        let plan = settings.plan(pixels, moments, request.budget) catch {
            error => fail .Invalid { field: "film.negative.$error" },
        }
        floki_gpu.compute_windows(request, move plan, modules) catch {
            error => fail .Unsupported { feature: "film.develop.$error" },
        }
    }
}

pub fn main() -> u8 {
    provide { std.Unsafe, std.sys.Host, floki_gpu.GpuHost, Film(ShowState {}), FilmDeviceLive } {
        floki_film_host.run(std.os.args().view_of())
    }
}
```

Blood forbids fetched external packages from holding `std.Unsafe`, so the consumer root package owns this small `FilmDeviceLive` layer that forwards the two admitted GPU calls (`expose_shutter_windows` and `compute_windows`). The host library owns all scene precomputation, shutter ordering, sensor accumulation, receipts, PNG readback, cache identity and verification without raw-memory access.

`FilmHost.load` resolves the preset spec, rate, total frames, reels and reel plan, scene cards, show parameters, ordered `--set` overrides and per-shot samples and strata consistency. The effective strata are the explicit `FilmParams.strata` value when set, otherwise the shot's `shutter_samples`. Each frame plan pins the shot, exact tick and sample ranges, strata, per-stratum sample count, exposure seed, print seed, parameter digest and schema 2 `floki_film.CacheKey` with `params_sha256`.

## Film binary CLI

The film binary owns all runtime commands. Exit codes are 0 success, 1 findings or failure, and 2 usage.

- `--lint [--preset P] [--set K=V ...]`: CPU only; validates the show contract and prints a JSON lint report.
- `--params [--preset P] [--set K=V ...]`: effective parameters and digests. Valid keys are `samples`, `strata` (`auto` or 1..16), `seed`, `stock`, `denoise`, `view`, `preview_width` and `preview_samples`. Invalid keys or values exit 2.
- `--dump-layout [--preset P] [--set K=V ...]`: scene cards, shot and frame plans, cache keys and `FilmScene.transfer` lower bounds per shot exposure.
- `--still FRAME [--width W] [--out FILE] [--optics DIR] --enable-hardware INDEX`: persist one PNG at the delivery aspect plus a sibling receipt JSON and print a still report. The sample budget comes from `--set samples`.
- `--stills FIRST COUNT --out DIR [--width W] [--optics DIR] --enable-hardware INDEX`: persist `frame-NNNNNN.png`, `frame-NNNNNN.json` and `ledger.json` for a contiguous range. The sample budget comes from `--set samples`.
- `--preview [FRAME] [--out FILE] [--optics DIR] --enable-hardware INDEX`: render one preview using the parameter preview width and preview sample budget.
- `--crop FRAME --x X --y Y --width W --height H [--out FILE] [--optics DIR] --enable-hardware INDEX`: render the full delivery frame and persist one cropped PNG.
- `--pick [FRAME] [--x X] [--y Y] [--optics DIR] --enable-hardware INDEX`: report the linear sensor sample, display RGBA sample, frame digests and exact clock ranges without writing an image.
- `--render [--out DIR] [--shot ID|INDEX] [--reel ID|INDEX] [--frames FIRST COUNT] [--shard I/N] [--cache DIR] [--resume] [--list] [--optics DIR] --enable-hardware INDEX`: render a contiguous selection, write per-frame PNG and receipt JSON, `ledger.json` and `master.wav`. `--list` prints the selection without a device. Cache entries live under `<cache>/<plan_sha256>/<shot_id>/frame-<frame>/<cache_key_digest>/` and are revalidated before resume.
- `--verify --frames DIR [--preset P] [--set K=V ...]`: offline verification of ledger, receipts, PNG decoding, exact clock and seed values, development schedule and show proof. Exits 0 or 1.
- `--verify --deliver DIR`: reports the honest unsupported delivery state in this pass and exits 1.
- `--deliver --from DIR --out NEW_DIR [--codec h264|hevc|both] [--gop N] [--qp N]`: returns `status: "unsupported"` and `error: "film.deliver.unsupported"` with exit 1. Video encoding and movie mux are not implemented in this pass.

Device commands fail with `error: "film.device.opt_in"` and exit 1 when `--enable-hardware INDEX` is missing, before loading optics or opening a device. Device capture requires an `optics` directory holding the offline-compiled `film.slang`, `film.dxil.json`, `film.dxil` and the four development kernel artifacts (`film-reconstruct`, `film-pool`, `film-spread`, `film-display`) admitted by `floki_gpu.inspect_film` and `DxComputeKernel.inspect`. Generate them with `floki shader-plan film dxil` and `floki study shaders` as described in [docs/film-studies.md](../../docs/film-studies.md). macOS Metal capture is a later wave; only the Windows DXR path is implemented here.

## Starter project and wrapper

`floki film new DIR [--rev REV] [--id ID] [--title T]` writes a Blood 0.0.29 consumer workspace at the requested Floki revision: `workspace.blood`, `film/package.blood`, `film/main.blood`, `film/show.blood` and `README.md`. No plan JSON is generated. `floki film check DIR [--binary PATH]` scans the project structure and prints a JSON report; when the built binary exists it runs `--lint` and includes the captured output and exit code. `floki film build DIR` writes `DIR/film.build.json` with the exact `blood --frozen build film.main ...` recipe, project source digest, `executed: false` and `spawned_compiler: false`; it never runs the compiler. `floki film verify|render|deliver DIR ...` spawns `DIR/out/film.exe` on Windows, `DIR/out/film` elsewhere, or `--binary PATH`, maps the long command flag, forwards standard streams and returns the binary exit status.

## Cache identity

`floki_film` cache schema 2 pins `params_sha256` in `RenderSettings`, `CacheKey` and `CacheEntry` in addition to the film plan digest, shot, scope, backend, sample count and strata. Changing any `--set` value changes the parameter digest and therefore the shot and frame cache keys, so a parameter set cannot reuse a stale cached frame. `CacheEntry.validate_for` reports a changed plan as `cache.stale` and any other key change including `params_sha256` as `cache.mismatch`.

## Verification

Run focused CPU checks from the repository root:

```text
blood --frozen test pkg/film_host/params_tests.blood pkg/film_host/clock_tests.blood pkg/film_host/host_tests.blood pkg/film_host/cli_tests.blood
blood --frozen test pkg/film/cache_tests.blood
blood --frozen test pkg/cli/film/commands_tests.blood pkg/cli/film/build_tests.blood
```

The host tests cover frame rates 24, 25, 30, 24000/1001 and 30000/1001, shutter angles 180000 and 360000, strata 1, 2, 4 and 16, exact tick and sample projection, parameter validation and overrides, host validation order, selections, cached mismatch detection, offline lint/params/layout reports and CLI exit codes. Device still, render and verification paths need explicit hardware opt-in and compiled optics artifacts.
