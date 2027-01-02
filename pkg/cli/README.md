# Floki CLI

For a Windows Blood host with a drained encoder report, [`mux_windows`](io/mux_pair.blood) combines the two streams with their stereo mixes; it adapts `DxEncodedStream` metadata to `floki_interop.MovieMix` and calls the generic `floki_interop.mux_movie` helper. Inside `floki_cli`, the package-private `mux_apple` helper does the same for Apple encoder reports. Neither opens a device. The [paired movie guide](../../docs/mux.md#consume-a-paired-encoder-report) describes the shared inputs.

Build [the CLI](../../README.md#get-started) once from the workspace root. Use `./floki` on Unix or `.\floki.exe` in PowerShell. Run commands from the repository root unless a section specifies another working directory.

The [Blood APIs](../../README.md#author-a-shot-in-blood) construct procedural geometry, materials and solver inputs. A world JSON file is a serialized input to a subset of commands. It carries the ABI 1 fields and cannot express every typed solver binding. MCP sessions edit validated fields of a loaded world. See [ADR 0001](../../docs/adr/0001-coupled-pure-blood-cinema-architecture.md), the [Floki agent skill](../../skills/floki/SKILL.md), [measured benchmarks](../../docs/benchmarks.md), and [current limits](../../docs/limits.md).

The [room catalog](io/inspect.blood) uses [`floki_graph.world`](../graph/README.md#build-a-room) to build the geometry behind each prop ID and decal count. Existing scene JSON and CLI arguments stay the same.

The [OpenXR host](../xr/README.md) organizes its ABI, session tracking, and D3D11 runtime owner under `pkg/xr/openxr/`, `pkg/xr/session/`, and `pkg/xr/runtime/`, retiring the `pkg/xr` module ceilings from [the source limits table](standards/limits.blood).

## Scaffold, check and build a Blood film project

A film project has one Blood package, `show`. It owns direction and tests with `caps: []`. Its four Git dependencies are `floki_core`, `floki_film`, `floki_audio` and `floki_film_show`. The workspace has no grants. The [starter](film/scaffold.blood) constructs its lens, triangle and volume in a [`floki_film.FilmScene`](../film/scene.blood) and supplies a `FilmExposure` for each sample.

The [SDK builder](film/sdk.blood) creates the executable entry and local host manifest and binds the SDK's device services in a temporary SDK workspace. The resulting binary owns rendering, verification and delivery. For an independent Apple silicon application that renders a compiled canvas and reads back the result, use the [Metal film API](../film_metal/README.md).

### Windows build from a clean directory

Put the Floki CLI, Blood 0.0.30 with its matching standard library and native toolchain, and Git with [`clone --revision` support](https://git-scm.com/docs/git-clone) on `PATH`. No local Floki checkout is required. Run the following in a directory outside an engine workspace.

```sh
floki film new starter
cd starter
blood pkg lock
blood pkg fetch
blood --frozen check show
blood --frozen test show --engine native
floki film check .
floki film build .
out/film.exe --lint
```

`film new DIR [--id ID] [--title T]` works offline. Its `rev` field identifies the commit used for all four Git dependencies in `show/package.blood`. Commit the lock alongside the generated files. For direction-only development, `--rev SHA` can scaffold a different full lowercase commit for `blood --frozen check show`. Both `film check` and `film build` require the [CLI's own `FILM_SDK_REV` pin](film/scaffold.blood) (`93febfa89735ca615375d70cc3b49de3c0d44a0c`).

Use the CLI that created the project to reproduce a build. To adopt a newer SDK, create a fresh starter with the new CLI, copy only the authored show sources and tests into `show/`, then generate a new lock and run the checks above. The show keeps `caps: []` and has no FFI grants.

### Build with the platform film host

The default SDK pin still uses the original Windows device interface. To use the platform host, supply this checkout as the SDK. Keep the starter's show manifest and lock unchanged. From the project directory on Apple Silicon, use a real absolute checkout path with no symlink parents.

```sh
floki film build . --sdk-dir /absolute/path/to/floki --target macos-arm64
out/film --still 0 --out still.png --enable-hardware 0
out/film --render --frames 1 6 --out frames --enable-hardware 0
out/film --verify --frames frames
out/film --deliver --frames 1 6 --out direct --codec both --enable-hardware 0
out/film --deliver --from frames --out upload --codec both --enable-hardware 0
out/film --verify --deliver direct
out/film --verify --deliver upload
```

Metal uses the default device at index 0 and compiles the radiance pipeline locally. Direct delivery passes Metal surfaces to VideoToolbox through IOSurface. With `--from`, the host verifies the render and uploads its decoded frames. On Windows x64, DXR stills and sequences use the admitted optics directory. NVENC streams authored frames directly when `--from` is absent and reads verified PNGs when it is present. Use the same preset and overrides for capture, delivery and verification.

The pinned host supports [streaming MOV delivery](../../docs/mux.md#stream-a-camera). During [offline verification](../film_host/README.md), it releases the decoded frame ledger before reading `delivery.json` and checks both movies against the same per-frame audio digests. The 64 MiB limit applies to each JSON file.

Keep `workspace.blood` and `show/package.blood` unchanged. The starter provides one 150-frame, 30 fps, 1920 by 1080 shot with one tracked foreground subject (`id: 1`) and silent stereo placeholder audio. Running `--lint` on the fresh silent starter passes scene and subject coverage (`tracked_entities: 1`, `coverage_complete: true`) and intentionally exits `1` on the strict BS.1770-4 programme audio gate (`LoudnessUnavailable`, `PeakUnavailable`, and `SilenceHole`) until recorded programme audio is supplied. Edit `show/direction.blood` and add Blood files under `show/` with portable filenames. A legacy `film/` directory, extra host sources, nested manifests, links or capability changes fail project validation. Run only trusted projects and binaries.

Both commands validate the project and run `blood --frozen check show` against its lock before downloading anything. SDK resolution is owned by [the local SDK cache](film/sdk_cache.blood) in three deterministic modes:

1. Explicit `--sdk-dir PATH` override: validates a local clean Floki checkout (`workspace.blood`, `package.lock`, `pkg/film_host/package.blood`, `pkg/gpu/package.blood`, with no `show/` or `film/` collision) and materializes it into a private staging workspace without touching the network or mutating `PATH`.
2. Verified default content-addressed local cache: resolves `$FLOKI_SDK_CACHE/<rev>`, `$XDG_CACHE_HOME/floki/sdk/<rev>`, `$HOME/.cache/floki/sdk/<rev>`, or `$LOCALAPPDATA/floki/sdk/<rev>`. On a cache miss, it clones the pinned commit from `https://github.com/nakafaai/floki.git` over HTTPS into a sibling staging directory, verifies the origin and HEAD, removes `.git`, writes an atomic `.floki-sdk-manifest.json` SHA-256 receipt covering `workspace.blood`, `package.lock`, host manifests, and every file in the snapshot, and publishes the entry via atomic rename. On repeat `floki film check`, `build`, or `run` invocations for the same pinned commit, a verified cache hit materializes locally with zero GitHub re-clone. If a cache entry is partial, tampered, missing its receipt, or contains a symbolic link, verification detects the mismatch, cleans only that corrupt `<rev>` entry safely, and fails with a `"fix"` hint without using corrupted data.
3. Scratch fallback: when no cache environment variable is configured, it clones into the per-run staging directory and removes it on exit.

Blood 0.0.30 [restricts raw memory operations](https://github.com/anomalyco/blood/blob/v0.0.30/compiler/check/provide/policy.blood#L372-L385) to trusted local FFI packages. The temporary compiler workspace contains the native SDK and the stock entry point. The CLI copies direction sources into the capability-free `show` package. Files ending in `_tests.blood` stay in the authored project and remain part of its source digest. The executable runs without the checkout.

`film check DIR|FILE.blood [--binary PATH] [--sdk-dir PATH] [--entry MEMBER]` checks the staged film and runs `--lint` if a binary exists. An explicit binary must exist. The schema 2 report lists completed steps in order under `checks` (`show`, `fetch`, `sdk`, optional `lint`; or `fetch`, `show`, `sdk`, optional `lint` for a 1-file quick film) with each exit code, both output streams, and `sdk_source` (`sdk_dir`, `cache_hit`, `cache_miss`, or `scratch`). A failure stops the sequence.

`floki film --lint [DIR] [--binary PATH] [--preset P] [--set K=V ...]` runs the built film's own offline checks and forwards its JSON and exit status. The directory defaults to the current project. Use a film built with the [schema 2 host](../film_host/README.md#lint-before-rendering) for motion, contrast and programme audio checks. Older SDK binaries only report plan checks. A silent starter needs an audible mix to pass schema 2.

`film build DIR|FILE.blood [--target windows-x64|macos-arm64|linux-x64] [--opt z|3] [--lto full|thin] [--out DIR] [--sdk-dir PATH] [--entry MEMBER]` runs `blood --frozen build film.main` in the staged workspace. Defaults are the host platform, `--opt 3`, `--lto full` and `--out out`. Choose a relative output directory outside the source packages. On success the CLI publishes `out/film.exe` on Windows or `out/film` on macOS and Linux and reports the path, byte count and SHA-256 digest of the Blood sources and project lock. Failed builds preserve the previous executable.

### Single-file quick films

For rapid iteration without hand-authoring `workspace.blood`, `show/package.blood`, or `package.lock`, [quick film mode](film/quick.blood) accepts a single `namespace show` `.blood` file directly:

```sh
floki film check my_short.blood [--sdk-dir PATH]
floki film build my_short.blood [--target ...] [--opt z|3] [--lto full|thin] [--out DIR] [--sdk-dir PATH]
floki film run my_short.blood [--sdk-dir PATH] [--opt z|3] [--lto full|thin] [-- binary options]
```

The file must be a regular UTF-8 `.blood` source declaring `namespace show`, `pub struct State`, and `pub layer Film(state: State): floki_film_show.FilmShow` with no `std.Unsafe`, `floki_gpu`, or `floki_film_host` references. The CLI validates the source statically (reporting structured issues with `"fix"` hints on invalid paths, syntax markers, or forbidden references), fingerprints the resolved SDK tree digest, SDK `package.lock`, host wrapper template, compiler identity (`blood --version` and toolchain env), target/opt/lto flags, and show source digest before declaring any cache hit, synthesizes a content-hashed scratch workspace wired to the verified local SDK cache or `--sdk-dir` while keeping `show` capability-free (`caps: []`), and compiles `film.main`. `floki film run FILE.blood` verifies its schema 2 `quick-build.json` receipt (including SDK tree, lock, compiler, source, and binary digests) so in-place `--sdk-dir` edits, cache tampering, compiler upgrades, or source edits automatically trigger a clean rebuild; unchanged runs reuse the cached binary and forward extra arguments directly (defaulting to `--lint`). `floki film run DIR` verifies the same project, SDK, compiler, and flag fingerprint against `out/.floki-run-receipt.json`, rebuilding automatically whenever project files, `--sdk-dir`, flags, or compiler identity change.

`film verify|render|deliver|serve|watch DIR ...` (and direct `film --serve [DIR] ...` / `film --watch [DIR] [PATH ...]`) spawns the built film binary at `DIR/out/film.exe` on Windows, `DIR/out/film` elsewhere, or `--binary PATH`, maps `verify`/`render`/`deliver`/`serve`/`watch` to `--verify`/`--render`/`--deliver`/`--serve`/`--watch`, strips `--binary`, forwards standard streams and returns its exit code. The film binary runs `--lint`, `--params`, `--set K=V`, `--dump-layout`, `--still`, `--stills`, `--preview`, `--crop`, `--pick`, `--render`, `--verify`, `--deliver`, `--serve` and `--watch`. Every device command requires `--enable-hardware INDEX`. Delivery verifies the movies and records before publishing a new directory. `--verify --deliver DIR` verifies a delivery directory offline. The workspace [DAG check](dag.blood) enforces 227 direct package grants across all 50 packages, including `floki_runtime` (`pkg/runtime`) and `floki_film_host`'s typed Metal grants (`visibility`, `ink`, `pass`, `mtl`, `metal`, `film_pass`, `film_metal`). See [pkg/film_host/README.md](../film_host/README.md) for the runtime contract, delivery output schema, error fields, exact clock arithmetic, cache identity, reports and current gaps, and see [ADR 0008](../../docs/adr/0008-film-runtime-show-boundary.md). The old `film plan` and `film preview` wrapper commands and authored `film.plan.json` files are superseded.


### Multi-package show workspace staging

[`film/workspace_stage.blood`](film/workspace_stage.blood) is wired directly into `floki film check DIR` and `floki film build DIR` ([`film/commands.blood`](film/commands.blood), [`film/sdk.blood`](film/sdk.blood), [`film/build.blood`](film/build.blood)) so multi-package pure-Blood show workspaces stage seamlessly alongside `--sdk-dir` or the verified local SDK cache while preserving single-package starter compatibility. Pass `--entry MEMBER` to select one show package from a multi-show workspace (or omit it when a single member declares `floki_film_show.FilmShow`). Before staging, the CLI validates the transitive pure closure (`caps: []`, zero `ffi:`, zero `allow_ffi: true`, zero `allow_callbacks`, zero `std.Unsafe`, zero native Floki GPU deps, consistent 40-hex Floki Git SHA under `--sdk-dir` or exact `FILM_SDK_REV` under cached SDK), runs `blood --frozen check <entry_package>`, rewrites pure `floki_*` Git deps to local SDK members, omits `*_tests.blood` and unrelated host CLI tools, and generates `film/main.blood` wiring `floki_film_gpu.FilmInkDeviceWindows` and `floki_film_gpu.FilmPassDeviceWindows` (plus macOS `floki_film_metal.FilmInkDeviceMetal` and `floki_film_metal.FilmPassDeviceMetal` dispatch when present in the staged SDK). Run `blood --frozen test pkg/cli/film/workspace_stage_tests.blood pkg/cli/film/sdk_tests.blood pkg/cli/film/build_tests.blood --engine native` to verify both starter and multi-package flows offline.

## Make a fast-start MP4 from an approved MOV

Run [`film remux`](film/remux.blood) directly with the complete lowercase SHA-256 from the approved input receipt. Keep the receipt separate from the candidate. Replace `SHA256` with that digest. This offline command needs neither the film project nor a device.

```sh
floki film remux h264.mov --input-sha256 SHA256 --out clip.mp4
floki film remux hevc.mov --input-sha256 SHA256 --out clip_hevc.mp4 --codec hevc
floki film remux delivery/delivery.json --input-sha256 SHA256 --out clip.mp4 --codec auto
floki film remux stream.h265 --input-sha256 SHA256 --out clip.mp4 --codec auto --fps 24000/1001
```

`--codec auto|h264|hevc` defaults to `auto`, detecting AVC (`avc1`) or HEVC (`hvc1`/`hev1`) from the pinned input MOV, MP4, raw Annex-B stream, or `delivery.json` manifest (for a dual-codec `delivery.json`, pass `--codec h264` or `--codec hevc`). `--fps RATE` accepts integer rates (`24`, `25`, `30`, `48`, `60`) or exact rational cinema rates (`24000/1001`, `30000/1001`, `60000/1001`, or generalized `NUM/DEN`); for raw Annex-B inputs without `--fps`, VUI timing in the SPS is used when present, and for container inputs an explicit `--fps` verifies exact rate equality. Integer rates preserve `timescale = fps * 1000` and `sample_delta = 1000`; fractional rates preserve exact `timescale = fps_num` and `sample_delta = fps_den` with 64-bit `co64` chunk offsets beyond 4 GiB. HEVC outputs carry `hvc1` in `ftyp` compatible brands (`isom`, `iso2`, `hvc1`, `mp41`), an ISO/IEC 14496-15 `hvcC` configuration box, `moov` before `mdat` (fast-start), and accurate `stss` sync entries for IDR, CRA, and BLA keyframes; `hev1` inputs with in-band parameter sets are normalized to `hvc1` on the fly.

Use a regular, single-link input file and a new output name in an existing, trusted directory. Both paths must be free of symbolic links. The CLI keeps one input handle open, streams the [verified video and 48 kHz stereo mix](../../docs/mux.md#make-a-fast-start-mp4) into `clip.mp4.partial` through a 1 MiB write buffer (reusing the two-pass zero-allocation AAC-LC path for MOV inputs), syncs and closes it, then reopens it and checks the complete byte count and SHA-256. It checks the source identity and end of file again before creating the final name with a hard link. The output filesystem must support hard links. An occupied final or staging name stops the command. Cleanup removes only names that still identify this run's file.

Exit 0 prints one schema 1 `film_remux` JSON record. Compare `source_sha256`, `video_sha256` and `pcm_sha256` with the approved master. Use `file_bytes` and `sha256` to check the published MP4. The record also gives `output`, `codec` (`"h264"` or `"hevc"`), `width`, `height`, `fps`, `fps_num`, `fps_den`, `timescale`, `sample_delta`, `frames`, `stereo_pairs` and `aac_packets`. The pair count excludes AAC priming and padding. Review decoded playback before release.

Exit 2 indicates invalid arguments. Exit 1 indicates a media, file or reporting error. If writing the report fails after publication, the verified MP4 remains in place. After an interruption inspect any existing files before retrying with a fresh name.

The underlying [floki_interop container stack](../interop/README.md) unifies MOV and MP4 ISO-BMFF handling under `pkg/interop/container/`, preserves exact AAC packet durations and edit lists on MP4 passthrough, and satisfies the regular 25-module folder ceiling without a `pkg/interop` exception in [standards/limits.blood](standards/limits.blood).

## Inspect, check and map an edit list

The CPU edit commands read canonical `floki_cinema` edit-list JSON without a GPU, media file or world file:

```sh
./floki edit inspect cut.json
./floki edit check cut.json
./floki edit check cut.json --reel take-7.reel.json
./floki edit frame cut.json --frame 1
./floki edit frame cut.json --frame 1 --reel take-7.reel.json
./floki edit roundtrip cut.json
```

`cut.json` is the exact canonical JSON string from `floki_cinema.EditTimeline.encode` (an `EditList` with version, rational frame rate, frames, channels, tracks, clips, mapping and markers). The canonical form is strict: extra whitespace or a trailing newline makes the input noncanonical, and `EditTimeline.restore` rejects it too. `REEL.json` is the canonical offline record string from `floki_cinema.EditReel.record()`.

`edit inspect` decodes and validates the list and prints a deterministic JSON report with schema and kind, `canonical`, `roundtrip` and `stable` codec status, the canonical encoding SHA-256 (`sha256`), input SHA-256 and byte count, version, rate, frame and channel counts, track, video-track, audio-track, clip, marker and distinct reel counts, exact `duration_ticks` at 240 Hz, exact `audio_samples` at 48 kHz, honest limits and typed issues. `edit check` prints `ok`, canonical digest, frame, track and clip counts, `reel_handles_checked`, `reel_records` and typed issues. Both exit 0 when valid, 1 on missing, malformed, noncanonical or invalid input, and 2 on bad usage. Issues are `{kind, field, track, clip}` records using `Unsupported`, `Invalid` or `OutOfRange` and the `floki_cinema` field codes (`edit.version`, `edit.format`, `edit.track.id`, `edit.clip.id`, `edit.bounds`, `edit.overlap`, `edit.level`, `edit.unreduced`, `edit.marker`, `edit.reel.ref`, `edit.reel.version`, `clock.rate`, `clock.time`, `edit.map`, `edit.json`, `edit.noncanonical`, and handle or reel errors from full compile).

Offline validation checks version 1, a reduced rational frame rate from 1 through 240 fps, nonzero frames, at most 8 channels, unique nonzero track and clip ids, clip bounds and ordering, dissolve overlap, track level and audio blend, mapping reduction, nonzero denominators and speeds, mapping overflow, marker bounds and labels, and reel reference identity (nonzero id, 64 lowercase hex fingerprint, one fingerprint per reel id). It does not check reel handles, media availability, source ordinals or PTS holes. Supplying repeatable `--reel FILE` flags on `check` loads offline reel records with `EditReel.offline` and runs the full `EditTimeline.restore` compile, so reel identity and video and audio handles are checked and `reel_handles_checked` becomes true.

`edit frame EDITLIST.json --frame N` requires one strict unsigned decimal frame number. It prints the exact 240 Hz `ticks` and 48 kHz `samples` half-open ranges from `RationalRate.frame` and lists every active (nonzero-level) track clip overlapping the frame window in track order. Each segment reports track id, kind, clip id, reel reference, record range, exact source rational start and end from `EditMap.at`, speed and dissolve. Frames without clips report empty segments, and a frame at or beyond the list length exits 1 with `error: "edit.frame.range"`. Without `--reel`, the report has `conform: false` and maps decisions only. With `--reel FILE` flags, the command runs `EditTimeline.restore` and `EditTimeline.frame` in `.Master` mode, sets `conform: true`, reports resolved picture and sound counts, and lists `missing` entries with reason, record range and optional source ordinal range. Offline reel records carry no media bindings, so their uses appear as `Offline` missing entries and no media is read.

`edit roundtrip` decodes and re-encodes the canonical JSON without writing any file and reports `canonical`, `equal`, `stable`, input and canonical SHA-256 values, byte counts and issues; it exits 0 only when the input is canonical JSON. Structural validation belongs to `check`.

All four commands are pure CPU and deterministic. They never decode or encode media, render pixels, write files, open a GPU device or spawn a process. Unknown subcommands, extra arguments, unknown flags, duplicate `--frame` values and missing flag values exit 2 with usage; a missing file exits 1 with a diagnostic.

## Measure an editorial round trip

Run the fifth [ADR 0006](../../docs/adr/0006-cinema-core-pure-blood.md) workload from the workspace root with Blood 0.0.30 and its matching standard library.

```sh
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store build floki_cli.main --dev -o floki
./floki edit benchmark
```

The [CPU benchmark](edit/benchmark.blood) builds an 18-frame, 1920×1080 index at 30 fps. The serialized index is the fixture content. The offline reel carries no media bindings. Three six-frame clips play source frames 12–17, 6–11 and 0–5 in that order, with linked stereo sound at 48 kHz. Each pass compiles the edit, encodes canonical JSON, checks the decoded decisions, restores the timeline against the offline reel and checks all 18 frame partitions and source ranges. At the second cut, frame 12 covers ticks [96, 104) and samples [19200, 20800). It selects source frame 0 and samples [0, 1600).

On success stdout contains one validated [BenchmarkReceipt](../film/README.md#benchmarkblood). Compare `output_sha256` and `replay_sha256` for the two independently reconstructed, re-encoded decision lists. The monotonic `work_ns` measures the first pass. Subtract it from `total_ns` for the contiguous replay span. Both include fixture construction through hashing and exclude plan checks, receipt validation and printing. `peak_memory_bytes` is the process peak resident set through replay, including CLI startup. Timings and memory vary between runs.

The command takes no arguments. A failed check, unavailable peak RSS or nonpositive span exits 1. Extra arguments exit 2. This measures offline editing with zero path samples. It does not decode media, render a frame or measure director preview latency. Run the [cut and failure tests](edit/benchmark_tests.blood) with `blood --frozen --read-only-store test --engine native pkg/cli/edit`.

## Compare a linear film frame

Use the [offline comparator](linear/comparison.blood) once per rendering scene in the [ADR 0006 plan](../film/benchmark.blood). Get the SHA-256 of the approved CPU reference manifest from the reviewer and the SHA-256 of the original frame receipt from the capture host. Supply both lowercase hex pins through trusted channels. Hashing whatever arrived in the comparison directory would defeat the check.

```sh
./floki linear-compare coated-glass captures/glass --reference-sha256 "$referencePin" --receipt-sha256 "$receiptPin"
```

For `coated-glass`, use the [glass CPU exporter](../film_host/README.md#publish-a-coated-glass-cpu-reference) with independently reviewed prism inputs. The comparator reconstructs the offline DXR plan and checks the canonical scene and path digests, backend, four shutter intervals and full AOV order. Even a matching pair of digests from a different scene or camera fails. The workload command takes the approved manifest pin. Keep the reviewed glass input pin and source revision with the export record.

For [skin-wax](../../docs/skin-wax.md), the comparator also checks the two solids, lights, camera and reviewed shader. Add `--benchmark-sha256 HEX` to verify the optional timing, replay and peak process memory receipt against this exact capture.

For `macro-hair`, use the [hair CPU exporter](../film_host/README.md#publish-a-macro-hair-cpu-reference). The same comparison checks bind the canonical ribbons, fiber optics, lighting, camera, shader and four shutter periods. A calibration that borrows this slot remains a separate subject.

```sh
./floki linear-compare macro-hair captures/hair --reference-sha256 "$referencePin" --receipt-sha256 "$receiptPin"
```

For `simulation-volume`, use the [volume exporter](../film_host/README.md#publish-a-simulation-volume-cpu-reference). The comparator rebuilds the tick-96 plume and checks the scene, camera, DXR plan, reviewed shader, shutter intervals and AOV order even when both input files agree. Pass `simulation-volume` in place of `macro-hair` above.

Each scene needs its own capture, CPU reference and pins. The plan fixes frame 12 at tick 96, 1920 × 1080 at 30 fps, 64 candidate samples and 4096 CPU samples per pixel. Seeds in scene order are 1101, 1102, 1103 and 1104. The editorial scene has a [separate measurement](#measure-an-editorial-round-trip).

Use the [film host exporter](../film_host/README.md#export-a-raw-linear-candidate) to publish the three candidate files in a new directory. Add the two approved reference files there. Both JSON files use Blood 0.0.30 `std.json.encode` in declaration order, without a trailing newline. Keep the three planes in the same scene-linear RGB space and exposure, in raster order with no headers, row padding, tags, view transform or denoising. Each pixel has three little-endian binary32 values, so each file is exactly 24,883,200 bytes.

| File | Source |
| --- | --- |
| `reference.json` | [LinearReference](../film/linear.blood), up to 2 KiB. Fields in order are `schema` (2), `plan_sha256` (`floki_film.benchmark_plan().digest()`), `subject` (`Workload { scene }` or `Calibration { slot, inputs_sha256 }`), `scene_sha256`, `path_plan_sha256`, `frame`, `tick`, `width`, `height`, `seed`, `samples` (4096) and `rgb_sha256` (SHA-256 of the complete CPU plane). |
| `reference.f32` | Independent high-sample CPU RGB means. Approve the scene, camera, shutter and color conventions before collecting the candidate. Freeze `scene_digest` and `plan_digest` from the intended [offline candidate plan](../gpu/film_path/plan.blood) as `scene_sha256` and `path_plan_sha256`. The latter binds the candidate backend and its 64-sample schedule. |
| `receipt.json` | The original [FilmPathReport](../gpu/film_path/contract.blood) field `receipt` alone, up to 16 KiB. Keep its full ordered stratum and AOV records. |
| `beauty.f32` | From the same raw report, write `aovs.beauty` in R, G, B order. Emit each component with `bytes.push_u32_le(std.f32.to_bits(value))`. |
| `moments.f32` | From `aovs.moments`, emit luminance mean, mean squared luminance and defocus radius in that order. Use the aggregated frame before any denoise hook. |

The reader checks the plan and coverage, then streams up to 4096 pixels per plane at once. It reconstructs both [FilmPath plane digests](../gpu/film_path/aov.blood) and checks the CPU digest over the same bytes used for measurement. Invalid metadata, mismatched pins, wrong lengths, non-finite values or invalid readback ranges fail with exit 1. Usage errors exit 2.

On success stdout contains one JSON measurement. `rgb_mae`, `rgb_rmse` and `rgb_max_abs` use all RGB components at equal weight. `luminance_variance` averages the [denoiser variance estimate](../denoise/aov.blood) across pixels. Its square root is `luminance_noise_rms`. These pooled moments measure noise in the fixed-budget mean. Temporal variance, cross-backend parity and scene approval require separate evidence.

For an emissive chart from the [CPU chart writer](../film_host/README.md#publish-a-cpu-calibration-reference), use the explicit calibration command. Obtain the third pin from the reviewer's original [LinearChartInputs](../film/linear.blood) record before rendering.

```sh
./floki linear-compare calibration captures/chart --reference-sha256 "$chartManifestPin" --receipt-sha256 "$chartReceiptPin" --inputs-sha256 "$chartInputsPin"
```

The comparator reconstructs the chart input digest from the plan, schedule slot, scene and path digests and the pinned transport conventions. It requires equality with both the manifest field and the reviewer input pin. The schema 2 JSON measurement identifies its `target` as `Calibration` with that pin or `Workload` with the selected scene ID. The nested reference preserves the subject. Neither command accepts the other subject or an older manifest. A calibration result counts only for the chart.

Run the [CPU tests](linear/comparison_tests.blood) with `blood --frozen --read-only-store test --engine native pkg/cli/linear` after the workspace check.

## Inspect color views, check color files and bake a LUT

The CPU color commands read no world file, open no device and spawn no process:

```sh
./floki color views
./floki color inspect
./floki color config-check pipeline.conf
./floki color lut-check print.cube
./floki color lut-check curve.spi1d --format spi1d
./floki color bake view.cube --space acescg --view srgb --size 17
```

`color views` prints a JSON report listing the nine built-in display views from `floki_color.View.name` in default order: `srgb`, `rec709`, `aces-filmic-preview`, `agx`, `agx-punchy`, `aces-fitted-srgb`, `display-p3`, `rec2020-hlg` and `rec2020-pq`. Every view consumes scene-linear ACEScg (AP1) RGB and returns encoded display RGB clamped to `[0, 1]`.

`color config-check FILE` reads UTF-8 text from `FILE`, validates it through `floki_color.parse_color_config` and writes no files. On success it prints a deterministic JSON report with `ok: true`, `schema: 1`, `kind: "color_config_check"`, `file`, `version`, `counts` (`colorspaces`, `roles`, `displays`, `views`, `looks`, `chains`), `views` and `displays` name lists in declaration order, and empty `error` and `message`. Invalid configuration text exits 1 with `ok: false`, zeroed counts and empty name lists, the stable `color.config.*` field in `error`, a diagnostic in `message` and on standard error, and no file writes. An unreadable or non-UTF-8 file exits 1 with `error: "color.config.read"`. Bad arguments exit 2 with usage.

`color lut-check FILE [--format cube|spi1d]` reads LUT text and validates it through the pure `floki_color` codecs. The format comes from a case-insensitive `.cube` or `.spi1d` extension unless `--format` overrides it. `.cube` files are tried as 3D lattices with `cube3d_read` and fall back to `cube1d_read` when the header declares `LUT_1D_SIZE`; `.spi1d` files use `spi1d_read` (V1, single component). The command writes no files. On success it prints a deterministic JSON report with `ok: true`, `schema: 1`, `kind: "color_lut_check"`, `file`, `format` (`cube` or `spi1d`), `codec` (`cube-3d`, `cube-1d` or `spi1d-v1`), `sha256` and `bytes` of the input text, `size`, `dimensions` (`[n]` for 1D and `.spi1d`, `[n, n, n]` for 3D `.cube`), `entries` (`n` or `n^3`), and empty `error` and `message`. Invalid LUT text exits 1 with `ok: false`, an empty `codec`, zeroed `size` and `entries`, empty `dimensions`, the input `sha256` and `bytes` still set, and the stable `color.lut.*` field in `error` plus `message` and standard error text. An unreadable or non-UTF-8 file exits 1 with `error: "color.lut.read"`. Unknown formats, unknown or duplicate flags, missing values, extra arguments and paths without a `.cube` or `.spi1d` extension and no `--format` exit 2 with usage.

`color inspect` prints a JSON capability report without file I/O or file writes: the six linear color spaces with their white chromaticities, the four transfer curves (`srgb`, `rec709`, `pq`, `hlg`), the built-in views, the gamut hull and OKLCH compression API identifiers (`32` bisection steps), lattice and curve digest versions, and explicit limits. The report adds `config` and `lut` capability blocks: `config` reports `parse_apis` (`floki_color.parse_color_config`), `evaluate_apis` (the library transform, chain, look and role APIs), `parses_color_config: true`, `resolves_lut_references: false`, `version`, `max_bytes`, `max_lines` and `max_depth`; `lut` reports `parse_apis`, `write_apis`, `formats` (`cube-1d`, `cube-3d`, `spi1d-v1`), `parses_lut_files: true`, `min_size`, `max_size` and `max_text_bytes`. In the existing `bake` block, `parses_lut_files` is now true because the color CLI and library parse existing LUT files, and `evaluates_lut_files: false` records that `color bake` never reads or applies existing LUT files. Existing fields and `schema: 1` are unchanged; only these fields were added or clarified.

The CLI checks and validates color configuration and LUT text, and the library can evaluate closed-form configuration transforms. No CLI command executes configuration transforms, resolves `lut1d` or `lut3d` references, applies parsed LUT samples to pixels, renders images, or uses a GPU, device or external process. The configuration parser covers a strict YAML-like subset only, and the LUT codecs cover strict ASCII `.cube` 1D and 3D and single-component `.spi1d` V1 text only; `.clf`, ICC profiles, binary LUTs and display calibration are out of scope.

`color bake OUTPUT.cube --space SPACE --view VIEW [--size N] [--low F] [--high F]` bakes a deterministic 3D view LUT with `floki_color.Lattice` and writes canonical `.cube` text to `OUTPUT.cube`. `SPACE` is the scene-linear input working space (`srgb`, `rec709`, `display-p3-d65`, `rec2020`, `acescg` or `aces2065-1`); each lattice vertex is converted to ACEScg, passed through the selected built-in view and clamped to `[0, 1]`. `--size` defaults to `17` and accepts `2` through `65`; the LUT contains `size^3` entries ordered with red varying fastest, then green, then blue. `--low` and `--high` define a shared per-channel domain with default `0` through `1`, finite bounds in `-1000000` through `1000000` and `low < high`. The file begins with `TITLE`, `LUT_3D_SIZE`, `DOMAIN_MIN` and `DOMAIN_MAX`, prints sample channels to six decimal places, and ends with a newline. The JSON report includes `ok`, `schema`, `format`, `output`, `sha256`, `bytes`, `size`, `dimensions`, `entries`, `space`, `view`, `low`, `high`, `revision`, `lattice_digest`, `renders_pixels: false`, `uses_device: false`, `parses_color_config: false` and `error`. The bake command uses built-in transforms only: it does not read color configuration files or apply existing LUT files.

Unknown subcommands, extra arguments, unknown or duplicate flags, missing values, bad enum values and invalid output paths exit 2 with usage. Out-of-range sizes or domains exit 1 with an error report and write no file; an unwritable output path exits 1 with a diagnostic. All color commands are deterministic CPU calculations and never open a device or spawn a process.

## Plan, run, replay and package a game scaffold

Use a **trusted** title workspace. The CLI invokes Blood 0.0.30 from `PATH`, executes the title's plan entry point and launches its executable. Inspect the sources and dependency revision first. Checksums detect changes but cannot make untrusted code safe.

### Create and play a title

Run this example from a writable directory outside the engine checkout. Put `floki` and the native Blood 0.0.30 executable on `PATH`. Choose a new directory for the starter.

```sh
floki game new starter
cd starter
blood pkg lock
blood pkg fetch
blood --frozen test rules playable bridge
floki game check .
floki game plan .
floki game play .
```

The [starter](game/scaffold.blood) pins all Floki dependencies to the default `GAME_NEW_DEFAULT_REV` commit (`93febfa89735ca615375d70cc3b49de3c0d44a0c`) and prints it as `revision`. To select another reviewed commit with compatible title and player APIs, use `floki game new DIR --floki-rev COMMIT`. Supply the full 40-character lowercase hexadecimal commit ID. Branches, tags and abbreviated IDs are rejected. Review and commit the generated `package.lock`.

At the text prompt, type `1 1` to move right or `1 -1` to move left. An empty line advances one tick without an action. Type `quit` or send EOF to stop.

For a desktop [file resource](../player/README.md), put the file in
`out/assets/` and declare a content binding with a key such as
`assets/ui/palette.r8`. Pin the SHA-256 of its exact bytes. The generated
plan command checks the file under `out`. At launch the player reads it
beside the executable and passes the verified bytes to `playable.create`.
Read resources by ID. Keep embedded resources in `rules.resources()`.
Use embedded resources for WASI and mobile libraries. With desktop files
the native bridge test checks that no handle is issued and that a rejected
frame copy leaves its destination untouched. An embedded title exercises
the complete native handle lifecycle. When updating a generated workspace,
use the matching player revision, `playable` session entry and both
`bridge` files from the same generator. Keep your authored rules and assets.

After a file edit update its digest, run `game play` to regenerate the plan
and rebuild, then record new input. A stale digest fails before play.

Try changing the wall cell in `rules.LOBBY` from 11 to 4 in `rules/src/level.blood`. Rebuild and start the lobby with seed 0. Three right steps bring the player into contact with the wall. A fourth leaves the player at cell 3. The same wall position determines collision, the picture and the level digest. Record fresh input after changing the world.

The generated tests cover three parts of the title.

| Package | What to check |
| --- | --- |
| `rules` | Movement stops at contact and can reverse. Keep the starter wall between cells 2 and 13. |
| `playable` | Two wall placements produce different contact ticks. Each recording reproduces its picture sequence and state trace, and the other world rejects it. |
| `bridge` | The [native entry points](game/native/bridge.blood) require complete frame delivery and reject busy or released handles. |

Edit `Session.bindings` and `Session.present` in `playable/session.blood` to change the controls, [picture, HUD and stereo samples](../player/README.md#drive-a-host). The adapter in `game/main.blood` uses the same session for terminal play and replay. After building, run `floki game agent .` and send `frame`, `step_frame 1 1` and `quit` on separate lines. The initial picture covers zero samples. Each subsequent 240 Hz tick covers 200 stereo frames at 48 kHz. The starter supplies silence.

### Check and build a title

The [source check](game/source.blood) hashes relative paths and exact bytes of Blood files and the root `package.lock`. It excludes `.git` and `.blood` and rejects workspace sources under `out`, `out-wasi`, `out-android`, `out-ios` and `out-ios-sim`. Keep links, native sources, foreign declarations, device packages (`floki_gpu`, `floki_metal`, `ui`) and JSON files out of the project. Game project, package, asset and Deck paths reject JSON-family and glTF names, including compressed documents. The Steam VDF command applies this rule to file and directory arguments. Descriptions and exclusion patterns can still name excluded formats. The scanner checks local paths and Blood tokens, including expressions inside interpolated strings. It does not sandbox a program, evaluate computed filenames or audit fetched dependency implementations.

| Command | What it does |
| --- | --- |
| `floki game check DIR` | Runs `blood --frozen check` in the title directory and reports `source_sha256`, `modules_sha256` and `lock_sha256`. |
| `floki game plan DIR` | Executes `blood --frozen run game.main -- --emit-plan`, then reads and validates the newly emitted binary `DIR/game.plan` and requires a declared target. |
| `floki game build DIR [--target SLUG] [--opt 3\|z] [--lto full\|thin] [--subsystem windows\|console]` | Regenerates the plan and builds the selected entry. Desktop targets publish `out/game.exe` on Windows or `out/game` on Linux and macOS, plus `game.build`. WASI publishes `out-wasi/game.wasm` and `game.wasi.build`. |
| `floki game play DIR [--level ID] [--seed N]` | Rebuilds for the host and starts an interactive text session. |

The default build uses the declared native profile, `--opt 3` and `--lto full`. Desktop targets are `windows-x64`, `linux-x64` and `macos-arm64`. Each must match its declared profile and requires a suitable toolchain.

The [compiler selector](game/compiler.blood) searches fully qualified `PATH` entries, resolves installer links and checks the native executable format. The CLI runs that absolute path with `BLOOD_TOOLCHAIN=local` for check, plan and build. A build rechecks the compiler path, file identity and bytes between steps and compares the version output before and after compilation.

Only one `game plan` or `game build` can write the project plan at a time, including builds for different targets. A failed compile or receipt replacement restores the previous plan. A failed first build leaves no plan. If recovery itself fails, inspect `.game-plan-backup` and the existing receipt before rebuilding.

Keep the [build receipt](game/build_receipt.blood) with its artifact. Only `floki.game.build.v3` is accepted. It records the project, module, lockfile and plan digests, title, target, optimization settings, launch path, artifact size and digest. `compiler_sha256` and `compiler_bytes` identify the compiler executable. `compiler_version_sha256` covers the exact output of `blood version`, including its final newline. Obtain the receipt from a trusted build and rebuild if it is out of date.

The starter verifies [resource bindings](../title/README.md#supply-resources-before-play) before writing the plan. The executable verifies the same resources before starting gameplay. A procedural title can return an empty list when its content ledger is empty.

Run `floki game build DIR --target wasm32-wasip1 --opt z` to compile the title's `portable.main` as a [WASI agent command](../player/README.md#run-a-portable-agent). Declare both the slug and profile as `wasm32-wasip1`. Build targets sequentially because they regenerate the same plan. A WASI Preview 1 host runs the module over standard streams. Browser display, audio output and web store packaging require a separate host. The desktop packager accepts only desktop receipts.

For a native app, compile the [session library](../player/README.md#embed-a-native-session) with the target SDK. Run one command at a time in the project directory.

| Command | Toolchain | Output | Receipt |
| --- | --- | --- | --- |
| `floki game build . --target android-arm64 --opt z` | Android NDK on `ANDROID_NDK_HOME` | `out-android/libfloki_game.so` | `game.android.build` |
| `floki game build . --target ios-arm64 --opt z` | macOS with the iPhoneOS SDK | `out-ios/libfloki_game.a` | `game.ios.build` |
| `floki game build . --target ios-sim-arm64 --opt z` | macOS with the iPhoneSimulator SDK | `out-ios-sim/libfloki_game.a` | `game.ios-sim.build` |

Declare both the slug and profile as `ios-sim-arm64` for the ARM64 iOS Simulator. The starter includes this target. The [build recipe](game/build.blood) passes `arm64-apple-ios17.4-simulator` to Blood. Link the archive for the selected destination and keep its matching receipt. A simulator build leaves the iOS device archive and receipt untouched.

Keep the generated `bridge/package.blood` and `bridge/src/entry.blood` together and unchanged. The CLI checks their contents against its templates. It rejects extra Blood modules in that directory and rejects native declarations in the title. Edit movement in `rules/` and presentation in `playable/`. The library receipt identifies the compiled bytes. The app still needs its host, signing and platform package.

Call `floki_game_bindings` to copy the validated raw 14-byte little-endian binary controls (0 bytes when empty). The optional copy follows the buffer size rules and leaves frame delivery unchanged.

Follow the [`NativeSession` delivery rules](../player/playback.blood) on the thread that opened the handle. Call `floki_game_catalog` with the host's last applied `since_rev` (`0` initially) to fetch resident `FLKW` `MSG_CATALOG_DELTA` (`S3DC`) packets; steady-state frames return `0` without touching the buffer. The generated `bridge/src/entry.blood` test verifies both 2D (`0` bytes at `since_rev == 0`) and 3D resident titles (probing `cat_len`, validating the `FLKW`/`MSG_CATALOG_DELTA`/`S3DC` header and `next_rev`, and checking `0` steady-state bytes at `next_rev`). Call `floki_game_frame` before the first step and after each accepted step batch. If the buffer is too short, the call leaves it untouched and returns the required byte count. Copy the full binary `FLKW` `MSG_FRAME` packet before calling `floki_game_step(token, ticks, actions, look_dx, look_dy)` (`1..=16` simulation ticks in one batch). A return value of 1 commits the tick batch and runs `present` once over the full stereo audio span. If frame delivery then returns zero, close the handle and treat the session as failed. Replaying that input could apply it twice.

### Inspect or display a verified player

Both `game play` and every `game view` mode accept `--level ID` and `--seed N`. Put them after the directory and any mode flags, in either order, once each. Keep `--window --audio` together. Omit --level to use the first level. Omit --seed to use the selected level's declared seed. A seed is an unsigned 64-bit decimal integer with no leading zeros except `0`. Level IDs match exactly. An unknown ID fails against the verified plan before launch.

```sh
floki game play . --level lobby --seed 7
floki game view . --inspect --level lobby --seed 7
```

On Windows, run `floki game play . --window --audio` to rebuild a trusted project and launch its interactive window. For a bounded hardware check, use `floki game play . --probe-av`. Invalid flags fail before the build. A failed build never launches a previous executable. Plain `floki game play .` stays in the terminal.

Use `game view` after a native desktop build to check the existing executable without rebuilding it. CPU inspection reads the verified player stream without entering the native graphics or audio provider. Other view modes require Windows. On an unsupported host the CLI rejects them before launching the player or starting a rebuild.

The [CLI entry](dispatch/entrypoint.blood) selects native services by mode. Readback supplies graphics services only. Audio preview supplies the audio services and shared COM and library access, without window or rendering calls. Only the combined probe and interactive window supply both. The Windows host still uses `std.Unsafe` for indirect driver calls.

| Command | Output |
| --- | --- |
| `floki game view . --inspect` | Read the initial picture, press right, then press left. Print tick, state digest, draw count including the HUD, sample interval and nonzero PCM word count. This uses no graphics or sound device. |
| `floki game view . --readback` | On Windows, render the same observations to a 640 by 360 D3D12 `DxWorldPresenter` surface and include the SHA-256 of each RGBA readback. This opens no visible window. |
| `floki game view . --audio-preview` | On Windows, play up to the first 24 ticks (100 ms) through the default WASAPI endpoint, with no keyboard input or window. This can produce sound. The unmodified starter supplies silence. Each complete group of eight ticks reports `picture_slot`, the final tick, 1,600 stereo frames and `canvas_sha256` for the draw commands including the HUD. A short final group keeps its audio without inventing a picture or padding the track. The digest covers commands before presentation. |
| `floki game view . --probe-av` | On Windows, present up to three frames on a hidden D3D12 Flip-Model swap chain. Submit their stereo samples through a WASAPI stream with verified zero gain. The test leaves session and system volume alone. |
| `floki game view . --window --audio` | On Windows, open a local D3D12 window and WASAPI output. The starter maps A and D, the arrows, mouse buttons, D-pad and left stick to movement. Esc opens the Pause Menu. |

The CLI validates the desktop receipt before starting the executable in agent mode. The [stream](game/stream.blood) requires `ready` with the selected level index, effective seed, capped tick limit, plan digest and `bindings_hex` before the host opens a device. Every frame must match its expected tick and audio interval. Each sample row includes the zero-based `input_tick` (`none` for the opening frame), the exact newline-terminated command in `request_hex`, the finished `hud_hex` and the SHA-256 of the original little-endian PCM16 payload in `pcm16le_sha256`. An empty audio payload hashes zero bytes. The device probe checks the converted samples before accepting a presentation or reporting a drain. The host rejects malformed or late replies.

For a [resident 3D world](../player/README.md#resident-3d-worlds-and-flkw-binary-framing), the
[canvas adapter](game/presentation/geometry.blood) and
[world bridge](game/presentation/world_bridge.blood) maintain `ResidentCatalogState`
from `S3DC` catalog deltas and lower `S3DF` `SceneFrame` packets into Reverse-Z camera,
multi-shadow light, and `LookBin`-bucketed draw records with zero static asset uploads on
steady-state frames. `canvas_sha256` includes the `S3DF` scene digest when present.
[bridge.blood](game/native/bridge.blood) defines the single canonical 6-export native C-ABI
(`floki_game_open`, `floki_game_bindings`, `floki_game_catalog`, `floki_game_step`,
`floki_game_frame`, `floki_game_close`) enforced by [source.blood](game/source.blood), and
[wire.blood](game/transport/wire.blood) implements the `FLKW` binary transport client
(`game_transport_sync_catalog`, `game_transport_step_and_present`).

Run the [room probes](game/presentation/parity_tests.blood) without a device
using `blood --frozen test pkg/cli/game/presentation --engine native --skip-tag hardware`.
The fixture moves a cooked wall from 2 m to 4 m and replays the same actions
to check capsule contact, depth, a door pose and shadow visibility.
On a reserved Windows adapter, use
`blood --frozen test pkg/cli/game/presentation/parity_tests.blood --engine native --tag hardware --show-output`.
It prints D3D12 adapter IDs (`feature_level=49152`), syncs the resident catalog once (`0 B` static re-upload on repeat calls), prints four readback hashes, checks wall/marker/door/shadow/HUD features and straight-alpha overlay pixels, and confirms a flat 2D canvas clears cleanly right after a 3D world frame.

The title's [input map](../player/input_map.blood) assigns action IDs and values to controls. Use `.Press` for one action per press and `.Held` for a value on each active tick followed by a single zero on release. Inspection, readback and the combined probe simulate right and left arrow taps through this map. An unbound arrow produces no action. The checks stop early if the level ends.

The [window](game/window.blood) fits the 16:9 scene to the client area and draws the HUD at screen resolution. Each 240 Hz tick contributes 200 stereo frames at 48 kHz. The [timeline](game/timing/timeline.blood) keeps at most 250 ms of catch-up time and 4,800 unplayed title frames (100 ms). Longer stalls slow simulation. If less than one tick fits and the endpoint makes no progress for two seconds, playback fails. Losing focus, minimizing or shrinking below the HUD size pauses playback and clears held inputs. On resume, the [host](game/timing/playback.blood) restores pending PCM before advancing the title. Device removal or endpoint invalidation allows three reopen attempts without restarting the title. Recovery uses the last confirmed WASAPI shared-engine position. A disconnected device cannot confirm which samples reached the speakers after that reading.

The [combined probe](game/probe.blood) prints SHA-256 digests of the receipt, plan, each RGBA back buffer before Present and its interleaved little-endian float samples before gain. `present=accepted` means DXGI accepted a submission. `present=occluded` records a hidden result. Audio counts use stereo frames except for `recoveries`, which counts events.

| Fields | Meaning |
| --- | --- |
| `submitted`, `committed`, `queued` | The title frames sent to the host equal those committed to WASAPI plus those still queued on the host. |
| `engine_before`, `engine_after` | Frames removed from the endpoint buffer before and after render, readback and submission, including inserted silence. |
| `title_before`, `title_after` | Title frames consumed over the same timeline, excluding inserted silence. |
| `lead`, `recoveries` | Total inserted silence and the number of times the endpoint added more silence after startup. |

`elapsed_ns` includes audio submission. Require a final `pending=0` and a zero exit code. The measurements do not establish when the display scanned out an image or when sound reached the speakers.

The canvas accepts a single line of printable ASCII for its HUD. A label that does not fit fails the command. An empty PCM field represents silence. Audio modes wait for the output queue to empty on normal completion, with a two-second deadline. To verify input focus, scan-out and audible playback, test a visible window with recorded sound on a compatible machine.

### Drive the player from an agent

Run `floki game build DIR`, then `floki game agent DIR [--level ID] [--seed N] [--record FILE] [--trace FILE]`. The CLI verifies the source, plan and native executable before opening a direct session. All play and replay commands launch that executable by its absolute path and resolve session files relative to the project, even when called from another directory. The [player](../player/README.md) reads one command per line. Start with `observe`, `list` or `find lobby`. Send `step 1 1` for one action or `step` for an empty tick. Finish with `quit` to keep requested recordings, or `cancel` to discard the session. File arguments must be distinct portable paths to new files under the project. Commands on standard input cannot name output files. This command requires a trusted local project and is unavailable in the offline job queue.

### Record and replay actions

Continue in `starter` after leaving the prompt. These commands use the verified current native build. Rebuild after changing source or dependencies.

```sh
floki game run . --level lobby --ticks 60 --seed 0 --action 0 1 1 --action 15 1 -1
floki game replay .
floki game preview . --ticks 60 --action 0 1 1
floki game replay . game.preview
floki game slice . --ticks 60 --action 0 1 1
```

```text
floki game run|preview|slice DIR [--ticks N] [--level ID] [--seed N] [--input FILE | --action TICK ID VALUE ...]
floki game replay DIR [game.run|game.preview|game.slice]
```

- The default is the first level, its seed and up to 240 ticks within the level budget. An explicit count must be positive and fit both the level and the 1,048,576-tick trace limit.
- Choose repeated `--action` arguments **or** one `--input` file. Supply zero-based ticks below the count, nonzero unsigned 32-bit action IDs and signed 32-bit values. Order the events strictly by tick and then ID. A file must be a binary `FACT` action log for the same plan, level and seed. Use a portable path relative to the title directory, distinct from the recording destination. The CLI snapshots the requested actions before launch and rejects a recording if any event changes. The [standalone player](../player/README.md#play-and-record) can save this log with `--record live.actions`.
- `run`, `preview` and `slice` each write one binary recording in the project directory, respectively `game.run`, `game.preview` and `game.slice`. Each contains the input and post-tick state digests. `slice` replays before publishing. Repeating a command replaces its previous recording on success. Preview produces no frames.
- `replay` defaults to `game.run`. It reruns the title and checks every tick against the [recorded trace](../title/README.md#record-and-replay-a-session). No separate input file is required. Successful replay and slice reports include `converged=true`. On divergence, inspect the first mismatching tick on stderr. Preserve the matching build and recording together.

### Cook or import assets

```sh
floki game import assets licensed --license CC0-1.0
floki game cook assets cooked --codec zstd --chunk-size 65536 --bc-route auto
```

Use the actual SPDX expression for your files. [Import](game/import_cmd.blood) requires `--license SPDX-EXPR`. Without that flag, `cook` records an unspecified decision and `license_clear=false`. Both accept `--codec raw|zstd|deflate|tiled-deflate`, `--chunk-size N` (256 to 16,777,216 bytes) and `--bc-route auto|bc7|bc5|bc3`. The cook example shows the defaults.

Supply a source tree of up to 16,384 regular files, at most 64 MiB each, with at most eight path segments. Use a fresh output directory. The [cookers](game/cook.blood) validate canonical [FMESH](../assets/README.md) binary geometry, KTX2, 48 kHz mono or stereo 16/24-bit PCM WAV, EXR and PNG. KTX2 RGBA8 block compression runs on the CPU and records `bc.quantization` loss. Existing supported BC blocks and Basis payloads pass through. PNG round trips losslessly. Supply `.fmesh` geometry produced by `floki_assets.encode_meshlet_mesh`. The game pipeline rejects GLB and glTF, including JSON scene chunks renamed as binary meshes.

The [collection writer](game/parts.blood) sorts logical paths and starts a new part at 128 files or 64 MiB of source data. Smaller trees use a single archive. Pass `--part-files N` (1 to 128) to request an indexed collection even for a small tree. The `assets.index` digest pins every part receipt. To reuse verified parts with unchanged inputs, supply `--reuse-from DIR --reuse-sha256 HEX` with the previous collection and its trusted `index_sha256`. Keep the same part size for stable boundaries. Use a fresh destination each time. Before publishing `assets.index`, the writer reads back every part in 64 KiB chunks and checks each digest. The optional `--cancel-file FILE` stops cooking between assets, between parts or during the final verification pass.

Use `floki game read-asset DIR INDEX_SHA256 ASSET OFFSET LENGTH NEW_FILE` to read a nonempty byte range from a collection into a new file. The loader reads one complete archive for verification and decompresses the requested range. Other parts remain unopened.

In each part, inspect `assets.fpak` and the binary `cook.manifest`, `asset.ledger` and `package.receipt`. The report includes readback and reload checks. Asset rights and device upload require separate review.

### Package a desktop build

From the title directory, this example uses a Windows build with only the intended executable in `out`. For Linux or macOS use the matching target and `--launch game`. Use a fresh destination for each package.

```sh
floki game package . out package-win --target windows-x64 --launch game.exe --build-receipt game.build
```

To build a self-contained standalone desktop bundle that launches graphics and audio without `floki` CLI or `blood` on `PATH`, compile the slim in-process standalone runtime (`blood --frozen build floki_runtime.main --release --opt 3 --lto full -o floki-runtime.exe`, linking static `libvcruntime` and `-Wl,/SUBSYSTEM:WINDOWS` with zero `VCRUNTIME140.dll` import and zero CLI/film/compiler bloat; see [pkg/runtime/README.md](../runtime/README.md)) or the full graphical CLI host (`floki_cli.main`) and pass `--runtime PATH` (plus optional repeatable `--redist FILE` for approved app-local runtime/store redistributable libraries such as `vcruntime140.dll` or Steam `steam_api64.dll`):

```sh
floki game package . out package-itch --target windows-x64 --launch game.exe --build-receipt game.build --runtime floki-runtime.exe --store itch
```

[Windows shipping inspection](game/distribution/shipping.blood) parses PE32+ subsystem headers and Import Tables in Pure Blood, reporting `pe_subsystem=windows|console`, `vcruntime_static=true|false`, and `redist_files=N`. Packaging and the standalone bundle verifier (`game/distribution/launcher/verify.blood`) allow only SHA-256-pinned, header-validated app-local redistributable libraries (`vcruntime140.dll` and `vcruntime140_1.dll` on Windows; `steam_api64.dll`, `libsteam_api.so`, and `libsteam_api.dylib` on Steam targets only), verify that every non-OS PE DLL import is satisfied locally inside the bundle, and reject arbitrary unpinned DLLs, cross-OS libraries, symlinks, or tampered payloads.

The standalone launcher (`game/distribution/launcher/host.blood` and `game/distribution/launcher/verify.blood`) preserves the sandbox boundary: `rules`, `playable`, and `game` retain zero `std.Unsafe` and zero device handles while communicating over the bounded protocol-2 pipe with `floki-runtime`. When invoked as `floki-runtime` or `floki-runtime.exe`, startup enters standalone bundle mode directly and never exposes CLI subcommands. At startup, `floki-runtime` resolves the bundle root from its own executable path (supporting both flat portable directories and macOS `.app/Contents/MacOS/` bundles), verifies `bundle.manifest`, `bundle.ledger`, `package.receipt`, `game.plan`, `game.build`, `.itch.toml` (for itch bundles), its own executable identity and SHA-256, the title executable, cooked desktop `assets/`, and directory completeness (rejecting tampered, swapped, missing, symlinked, or injected files) before spawning any child process or opening a device. It defaults to graphical window + audio mode when invoked with no arguments (or `--window --audio`), and also supports `--probe-av`, `--readback`, `--audio-preview`, `--inspect`, `--verify-only`, `--agent`, `--ticks N`, `--terminal`, `--pin-manifest SHA256`, and `--pin-receipt SHA256`.

[Packaging](game/package_cmd.blood) separates target artifact verification (`game/distribution/target.blood`) from distribution channel policy (`game/distribution/channel.blood`). It accepts a project directory or its `game.plan` file, a staging directory and a new destination. Both forms verify the source and lock digest at the project root. Both `--launch RELATIVE_PATH` and `--build-receipt FILE` are required. The launch path is relative to the stage. The build receipt selects the declared target. An explicit `--target` must match it. It checks the platform format, rejects reserved bundle filenames and cross-OS shared library contamination, and matches title, plan, target, launch path, size and digest to the trusted receipt. The same verified target build packages cleanly across `local`, `itch`, and `steam` channels without rebuilding the title binary and emits identical `bundle.manifest` and `bundle.ledger` digests across all three channels.

For a desktop title with [file bindings](../player/README.md), stage each
declared `assets/` file relative to the launch file. For example, a launch
path of `bin/game` and key `assets/tiles.r8` require `bin/assets/tiles.r8`.
The packager checks the spelling, type, size and digest against the plan
before creating the destination. Additional data files are inventoried
separately. Their presence alone does not make them title resources.

Keep the stage unchanged during packaging. The [staging writer](game/staging.blood) checks the identity of the stage and destination directories, verifies each file copied to `payload/` and reopens `build.receipt`, `bundle.manifest`, `bundle.ledger` and `package.receipt` to check them against the scanned entries and build. Reports explicitly distinguish `target_slug`, `channel`, `standalone_launch_capable`, `channel_manifest_verified`, `archive_verified`, `launch_verified=false`, and `uploaded=false`. The command never executes the payload.

`--store local` produces the directory alone. `--store itch` generates a canonical `.itch.toml` app manifest pointing `play` to the standalone launcher (or `--launch` when non-standalone) and creates a deterministic [game.zip](game/archive.blood) containing `.itch.toml`, the verified payload, and (when standalone) `bundle.manifest`, `bundle.ledger`, and `package.receipt`. Paths are relative to the ZIP root and normalized with forward slashes. Both launch and runtime executables have Unix mode `0755`, other files have `0644`. The writer stores entries without compression and supports up to 512 MiB of payload per ZIP. It reopens every entry, checks its metadata and bytes, and prints `archive_sha256` and `archive_verified=true`. Extract the ZIP to an empty folder and run the verified launcher with an empty `PATH` before distribution.

For a SteamPipe preview, supply `--app-id N --depot-id N` together and optionally `--os windows|linux|macos` matching the target. The pair selects `steam` automatically. Explicit `--store steam` also requires both IDs. The other stores reject them. The preview writes VDFs under `steam/` (with `*.pdb` exclusion and exact SHA-256 file pins), `steam_rollback_manifest` (binding launch identity, save-directory isolation `saves/<title_id>/<target_slug>` outside the install tree, staged file/byte accounting, and rollback anchor digest), and `steam_upload_handoff`. Live SteamPipe upload and private branch install wait solely on owner Steam App ID and Steamworks build credentials.

### Package a WASI web build for itch.io

Build the title for WASI first with `floki game build . --target wasm32-wasip1 --opt z`, then package the verified build into a deterministic itch.io HTML5 archive in a fresh directory:

```sh
floki game web-bundle . web-dist
```

The [web packager](game/web_package.blood) accepts a project directory or its `game.plan` and a new destination directory, with optional `--build-receipt FILE`, `--wasm FILE`, `--width N`, `--height N`, `--dpr F` and `--title TEXT`. It verifies the plan, `wasm32-wasip1` target declaration, zero desktop asset bindings, source and lock digests against `game.wasi.build`, WASM binary magic and SHA-256 digest before generating the zero-CDN, iframe-safe [WASI Preview 1, WebGPU and WebAudio host](../mobile_web/wasi_web_host.blood) (`index.html`, canonical resident `FLKW`/`S3DC`/`S3DF` WGSL `present.wgsl` with `vs_world`, `fs_world`, `vs_shadow`, `fs_post` and `vs_rect`), staging `game.wasm` and `web.manifest`, writing a deterministic `web-itch.zip` with root-relative paths, and reopening `web-itch.zip` to verify every entry's SHA-256 pin against the decoded `web.manifest`. The command never launches a browser, uploads an archive or spawns a compiler.

### Check a stage, verify standalone media, or mux containers

```sh
floki game deck-audit . --stage linux-stage --vdf linux-preview --out deck.audit
floki verify frame-diff reference.png candidate.png --threshold 0.01 --out diff.png
floki verify frame-diff reference.png candidate.png --corpus golden.corpus --frame lobby-tick-12
floki verify media --wav tone.wav
floki verify media --mov master.mov
floki verify media --mp4 delivery.mp4
floki verify media --png frame.png
floki mux --video stream.h264 --codec h264 --fps 30000/1001 --wav master.wav --out out.mov
floki mux --video stream.h265 --codec hevc --fps 24000/1001 --wav master.wav --out out.mp4
```

The [standalone media verifier](verify/media.blood) inspects WAV (`floki_audio.decode_wav` + BS.1770-4 metering), QuickTime MOV (`floki_interop.verify_mov`), MP4 (`floki_interop.parse_mp4_ftyp` + `inspect_mp4_layout` + `parse_mp4_bytes` + SPS/PPS validation), and PNG (`floki_verify.inspect_png`) directly without requiring a `WORLD.json`, emitting structured JSON and returning exit code 0 on valid media, 1 on corrupt/missing media, and 2 on bad flags.

The [standalone muxer](mux/standalone.blood) muxes raw Annex-B H.264 or HEVC elementary streams with optional WAV audio (`floki_audio.decode_wav_pcm`) at an exact rational `--fps NUM/DEN` into verified QuickTime `.mov` (`floki_interop.mux_movie` + `verify_mov`) or `+faststart` `.mp4` (`floki_interop.remux_annex_b_bytes`, `mux_delivery_mp4_bytes`, `mux_hevc_mp4_bytes`, `remux_mov_bytes`) containers without requiring a `WORLD.json`.

The [offline Deck audit](game/deck_audit.blood) accepts a directory or `game.plan`. Supply a stage with nonempty `notices.txt` at its root. The audit checks the expected Linux runtime library name and rejects staged Windows DLLs. It generates a Linux VDF preview and exercises 1280 by 800 HUD bounds, controller input and save round trips in the generic host fixture. Optional `--vdf` and `--out` save the preview and text report. Expect `device_validated=false` even on success. A pass cannot establish that the title runs on Deck or Proton.

[Frame comparison](game/frame_diff.blood) takes equal-size RGBA8 PNGs, each at most 64 MiB. Use workspace-relative paths and a new diff filename. The score averages each pixel's largest absolute channel difference normalized by 255. Exit 0 means the score is at or below the threshold, 1 indicates regression or verification failure, and 2 indicates incorrect usage. Check `passed` as well as `ok`. The default threshold is 0.01. Pair `--corpus` with `--frame` to verify a binary golden corpus, external approval, reference digest and extent. The stored threshold applies unless explicitly overridden. The verifier never captures or approves images.

### Queue offline work

```sh
floki game job schema
floki game job start jobs cook assets queued-cook
floki game job status jobs job-000001
floki game job run jobs job-000001
floki game job result jobs job-000001
```

Use an existing `assets` tree and a new `queued-cook` destination. Substitute the handle printed by `start` for `job-000001`. The [queue](game/jobs_cmd.blood) accepts only `new`, `cook`, `import`, `package`, `deck-audit` and `frame-diff`. Run `floki game job schema` for the supported options and limits. Queue control uses the CLI and reports text fields.

Run all commands from the same workspace. Use relative paths with forward slashes and avoid links and parent traversal. The [queue policy](game/job_policy.blood) checks arguments and existing path components at `start` and again before `run` claims the job. A rejected preflight leaves the job queued.

The [record store](game/job_record.blood) allocates handles under a lock and writes binary `FLKJOB02` `job-NNNNNN.job` files. Only an explicit `run` executes a job, in process without a shell or compiler. Use `floki game job cancel JOBS_DIR HANDLE` while queued. Each start tries the allocator lock once. Run and cancel each try the handle lock once. A busy lock returns `job.busy` without claiming the operation. Read its status before retrying. The runner holds its handle through the terminal write. Cancellation is limited to queued work. Terminal records are immutable. Optional `--max-output N` immediately after the kind limits each stream to 1 through 65,536 bytes, default 8,192. Truncation respects UTF-8 boundaries. Optional `--timeout-ms N` (100 through 300,000 ms, default 60,000 ms, accepted in either order with `--max-output`) sets a monotonic execution deadline checked cooperatively across filesystem operations and on completion. Exceeding the deadline cleans up partial outputs, records `elapsed_ms`, releases the handle lock, transitions the job to terminal `TimedOut` (`error=job.timeout`, exit 1) and persists both `timeout_ms` and `elapsed_ms` for `status`, `run` and `result`.

See the [game architecture decision](../../docs/adr/0007-game-pipeline.md), [title contract](../title/README.md) and [recipe and license catalog](../../docs/game-capability-catalog.md).

## Audit a workspace change

`audit-source` checks the [Direct3D film manifest](../film_gpu/package.blood), the [Metal film manifest](../film_metal/package.blood), the [standalone client generator](../../scripts/metal_client.blood) and its two example files against their reviewed Git blobs. The Direct3D package imports Metal only for integration tests. Use the [standalone client](../film_metal/README.md#verify-a-standalone-client) to check Git dependency permissions, pipeline reuse and exact device readback across three HD exposures.

The [Metal manifest](../metal/package.blood) pins the [Metal pass selectors](../metal/bindings.blood) used for compute pipeline reflection, copied buffer uploads, texture creation, bounded readback and completed command timestamps. The [Metal pass guide](../metal/README.md) describes device opt-in, shader responsibilities and live dispatch tests.

Run [the workspace checks](../../docs/production-guide.md#development) on the same commit used to build the CLI. `check-dag` compares the Blood dependency map with the [allowed package edges](dag.blood). For example, `engine2d` sends glyph outlines to `ink`. Both `graph` and `rig` also consume `ink` directly for projection and guide math. The dependency check rejects reverse imports and any device dependency in those paths. `audit-source` checks the committed Git tree, including the lock and the exact package manifests that grant access to Blood libraries.

Use `git diff --name-only --no-renames BASE...HEAD > changed.txt` with the review base in place of `BASE`, then run `./floki check-docs changed.txt`. A change to the CLI needs this guide. A change to the dependency lock needs the root guide. See [the guide selection rules](doc_gate.blood) for other paths.

## Record a decision and replay both outcomes

Run `floki proof run fps-horror --seed 4197 --out escape` in a directory where `escape` does not exist. The command records the player's route and an alternate decision at the same seed. It restores a checkpoint in each simulation and checks the resulting state against continuous play. The JSON response includes `plan_sha256`. Keep this value separately from the directory.

Run `floki proof replay escape --plan-sha256 SHA256` using that value in place of `SHA256`. The [replay command](proof/command.blood) reads both input logs, runs each simulation again and compares every recorded byte, including events, checkpoint, frame states and final result. An extra file, changed input, missing sample or outdated plan fails the replay. The wall time includes verification and file access.

Choose `fps-horror`, `action-rpg`, `metroidvania`, `rts-city`, `vehicle-flight-marine`, `online-coop` or `cinema`. Each [take](proof/contract/take.blood) records one scene state every eight simulation ticks at 240 Hz. The [input log](proof/command.blood) retains every command, including controls that start and end between two frames. The cooperative replay uses the deterministic packet simulation. No replay opens a socket or renders images.

## Sparse continuum tests

The [native device checks](continuum/device_tests.blood) exercise sparse liquid, solid and combustion endpoints outside the E01 and E02 catalog. With device access, run `blood --frozen --read-only-store test --release --engine native --show-output pkg/cli/continuum/device_tests.blood` after the frozen workspace check. On a CPU-only host, use `blood --frozen --read-only-store test --release --engine native --skip-tag hardware pkg/cli/continuum` for the [plan controls](continuum/fixtures_tests.blood), [analytic transfer checks](continuum/oracle_tests.blood), [independent pressure solve](continuum/pressure_tests.blood) and [reverse transport](continuum/transport_tests.blood). The [continuum guide](../continuum/README.md#resident-sparse-continuum) describes field units, tolerances and the fixed allocation limits. Device failure controls require the matching [fault bits](../gpu/README.md) for missing support, overflow and excessive outgoing flux.

## Verify the swept collision query

The [independent checks](swept/evidence_tests.blood) compare device pairs with an exhaustive search over 257 swept boxes and an analytic set of 50,001 pairs among 100,003 bodies. They compare safe fractions against a double-precision reference and known crossings, sample 513 points per trajectory, and reject corrupted readbacks with recomputed digests. The [hardware test](swept/device_tests.blood) also submits initial penetration and pair overflow. Both submissions must be rejected during readback.

The [motion inputs](swept/fixtures_tests.blood) include two shots through a triangle of zero thickness. With eight pairs, the moving triangle stops the entire batch before a quarter tick. In isolation the projectile travels from x = −12 m towards x = 12 m. Its applied x must be between −10 mm and −0.1 mm, within 2 μm of the motion evaluated at the returned fraction. The unclipped trajectory intersects at half a tick.

Require zero missing or extra pairs. Each crossing must stop strictly before the analytic intersection, less than 0.0002 tick early and within 0.0001 tick of the independent reference. All 513 sampled separations on each participating path must exceed 0.1 mm. At the returned fraction the measured lower bound may exceed the reference gap by at most 2 μm or fall short by less than 160 μm. Compare each unit barrier term to the double-precision evaluation at the reported bound with absolute tolerance 0.000001 plus 0.00003 times its magnitude.

After the frozen check, run the first command without a device. Run the second command only with the matching D3D12 or Metal device reserved. The solver uses the [same program and bindings](../gpu/README.md#query-a-swept-hierarchy) as the public API.

```sh
BLOOD_NO_VERDICT_CACHE=1 blood --frozen --read-only-store test --release --engine native --skip-tag hardware pkg/sim_core/swept pkg/gpu/solver/swept_tests.blood pkg/cli/swept
BLOOD_NO_VERDICT_CACHE=1 blood --frozen --read-only-store test --release --engine native --show-output pkg/cli/swept/device_tests.blood
```

## Verify resident solver histories

The [volume fixture](press/fixture_tests.blood) checks a 100-tick specimen height trial and a 101-tick platen gap trial. Each tick uses three dispatches. Run `blood --frozen --read-only-store test --release --engine native --skip-tag hardware pkg/cli/press` to check both plans, source pins and input controls. On Windows this includes offline shader compilation.

With an explicitly reserved adapter, run `blood --frozen --read-only-store test --release --engine native --tag hardware --show-output pkg/cli/press/device_tests.blood`. The [stroke checks](../deformable/README.md#inspect-the-embedded-stroke) require every generation, an accepted Schwarz correction and full compression, hold and rebound measurements. The plan budget is 16 MiB.

The [resident tests](torture/resident_tests.blood) pack a tearing sheet and its intact twin, a fast wall collision and an ocean at static draft. After the frozen check, run `blood --frozen --read-only-store test --release --engine native --skip-tag hardware pkg/cli/torture/resident_tests.blood pkg/cli/torture/timeline_tests.blood` for the host checks. Omit the skip flag only with access to the matching device. The [readers](torture/resident.blood) check every returned row. The [timeline](torture/timeline.blood) distinguishes GPU timestamps, queue waits and host copies. An uncalibrated batch makes device duration unavailable for the run.

The [binary history tests](torture/history_tests.blood) exercise the press, wheel, tower and bonded lintel readers with scalar fixtures. The readers reject incomplete frames, changed seeds and a repeated final state even when the impact is still present earlier in the trace. Run `blood --frozen --read-only-store test --release --engine native pkg/cli/torture/history_tests.blood` to check this protocol without a device.

### Compare CPU time steps

After the frozen check, run the six CPU reference tests at 240, 480 and 960 Hz. Each test keeps the same elapsed time. The device programs retain their 240 Hz clock.

```sh
BLOOD_NO_VERDICT_CACHE=1 blood --frozen --read-only-store test --release --engine native --skip-tag hardware --show-output -k "time refinement" pkg/cli/swept/evidence_tests.blood pkg/cli/rigid/stack_tests.blood pkg/continuum/reference/combustion_tests.blood pkg/cli/fabric/refinement_tests.blood pkg/deformable/press/compression_tests.blood
```

The [swept test](swept/evidence_tests.blood) maps the first accepted hit in each subinterval back to the original tick before comparing fractions. The [tower](rigid/stack_tests.blood) keeps one second of gravity, 32 impulse sweeps per step and a 0.2 s sleep interval. The other tests cover [isolated combustion](../continuum/README.md#numerical-verification), [two strand controls](fabric/refinement_tests.blood) and the [press stroke](../deformable/README.md#inspect-the-embedded-stroke). More substeps increase the total iteration budget.

## Rigid contact fixtures

The [analytical checks](rigid/experiments_tests.blood) use a 10-cube
tower, a glancing collision, two five-piece beams and an array of 50,000
independent pairs. The beam striker transfers 3 N s to the center.
Each inner link carries 288 N. At 287 N both links must fail and at 289 N
both must survive. The tower must stay within 10 mm of rest at all 240 ticks
and be asleep for the last 60. Position and velocity checks use absolute
tolerances of 0.00002 m and 0.00002 m/s unless stated. The load tolerance
is 0.001 N. An off-center impact checks angular momentum about the origin.
Rotated bars with overlapping world bounds and a 0.1 m separating gap
supply the narrowphase control.

The [test cases](rigid/cases_tests.blood) fix these additional bounds
before dispatch. One tick is 1/240 s. Use an absolute tolerance of
0.00002 for unit normals, spin in rad/s, impulse in N s and angular
momentum in kg m²/s. Pair IDs, colors, ticks and counts must match exactly.

| Case | Expected observation |
| --- | --- |
| Glancing cubes | Normal impulse 4/2.75 N s, combined angular momentum 0.5 kg m²/s |
| Rotated boxes | Depth 0.1 m and impulse 1.5 N s for the cubes, no active contact for the bars |
| Swept wall | A 240 m/s projectile stops at x = -0.1 m, moving at 96 m/s after tick one and 0 m/s after tick two |
| Sliding cubes | Friction coefficient 0.25, normal impulse 2 N s and tangential impulse 0.5 N s |
| Capacity controls | Three adjacent cubes, pair capacity one must fail at pass 8 with code 1, two pairs and one color at pass 12 with code 524288 |
| Population | 100,000 bodies in 50,000 pairs, 30,000 elastic contacts at 2 N s and 40,000 bonded fragments in 20,000 links. At 240 N, exactly 10,000 links rated 239 N split and 10,000 rated 241 N hold. |

The [energy check](rigid/energy_tests.blood) sums translation and rotation
at tick one with an absolute tolerance of 0.00002 J. The glancing pair
retains 1 J. Sliding leaves 13.625 J from 17 J. The weak and strong beams
including the striker retain 9 J and 5.4 J respectively from 18 J.
Population pairs each start with 1 J. An intact weld brings its pair
to rest. Every other pair retains 1 J, leaving 40,000 J in total.

Run `blood --frozen test --release --engine native --skip-tag hardware pkg/rigid pkg/gpu/rigid pkg/gpu/solver/rigid_tests.blood pkg/cli/rigid`
for the CPU controls, including the [vertical stack](rigid/stack_tests.blood)
and both source pins. On a reserved Windows or Apple silicon device, run
`blood --frozen test --release --engine native --tag hardware --show-output pkg/cli/rigid/device_tests.blood`.
The [platform tests](rigid/device_tests.blood) print adapter, plan and
readback identities, fences and timing brackets. The [observations](rigid/evidence_tests.blood)
check the captured values and reseal corrupted copies to test rejection.

Decomposing `pkg/rigid/shaders.blood` into [rigid shaders](../rigid/shaders/headers.blood) and `pkg/rigid/solver.blood` into [rigid solver modules](../rigid/solver/world.blood) retired both rigid ceilings from [the limits table](standards/limits.blood), and [proof_beacon.blood](proof/beacon.blood), [proof_beacon_contact.blood](proof/beacon_contact.blood), and [proof_convoy_physics.blood](proof/convoy_physics.blood) align onto `floki_math.Mat3` and `.transform(...)` returned by `floki_rigid`.

## Verify cloth and strand operations

[Fabric plan tests](fabric/plan_tests.blood) join [deformable uploads](../deformable/README.md#upload-a-fabric-solve) to the [device recipes](../gpu/README.md#dispatch-cloth-and-rod-operations). Run the first command for CPU controls. Reserve the adapter before running the second.

```sh
blood --frozen --read-only-store test --release --engine native --skip-tag hardware pkg/cli/fabric
blood --frozen --read-only-store test --release --engine native --tag hardware --show-output pkg/cli/fabric/device_tests.blood
```

The [binary64 readers](fabric/parity_tests.blood) run after device completion. The [hardware test](fabric/device_tests.blood) prints the plan digest, queue timeline, completed fence, readback digest and measured errors. It rejects missing barriers and stale observations with recomputed hashes. Each small case also changes a finite field while keeping the receipt valid, then requires the independent physical reader to reject it.

| Test | Acceptance condition |
| --- | --- |
| Flat and curved bends | Energy decreases, pins remain fixed and position error stays within 1 µm. Compare gradients and matrix products before the last update. |
| [Cylinder and pure twist](fabric/refinement_tests.blood) | At spacings 0.25, 0.125 and 0.0625 m, compare the normal jump per metre to `2 sin(h/2)/h` and the projected twist rate to `2 asin(h/2)/h`. Each must agree within 0.000001. Halving the spacing must reduce the error from unit curvature or unit twist by a factor between 3.9 and 4.1. |
| Winding and projection | At the exterior probe, reducing the opening parameter from 0.97 to 0.1 replaces a partial dipole with exact triangles. The absolute error must lie between 0.012 and 0.013 on the coarse pass and stay below 0.000002 on the refined pass. Compare every projected point within 1 µm. |
| Transverse crossing | With both forces disabled the crossing remains 2 m. Check positions within 20 µm at 12 and 24 active sweeps. Require a final crossing shorter than 1.7 m. |
| [Strand controls](fabric/controls_tests.blood) | Compare every tick of a three-tick bundle with friction and wet mass independently disabled. Position component error must stay within 2 µm. Check velocities, frame components and angular velocities separately. |

The scale trials compare one bending sweep on 60,000 vertices and one tick on 100,000 short strands against binary64 results. These trials measure separate operators. A gravity drape trajectory and a coupled solve require separate experiments.

The [14 trials](fabric/fixtures_tests.blood) use 244 dispatches across four operations. For a device result, check the plan and readback digests, the fence, each dispatch interval and the physical errors on the selected backend. A queue counter without a calibrated host mapping can establish ordering within a submission. It cannot place that submission on a host timeline. [ADR 0004](../../docs/adr/0004-gpu-unified-physics.md#evidence) qualifies D3D12 and Metal independently.

## Measure film scene preparation

The [host benchmarks](film/scene_bench.blood) time Cinder scene construction, Rainlight foliage generation and Spindrift crest preparation without opening a device. Timing stays in `floki_cli` so renderer consumers can build scenes without the benchmark harness.

After `blood --frozen check`, run `blood --frozen --read-only-store bench pkg/cli/film/scene_bench.blood` for all three. The [reproduction commands](../../docs/benchmarks.md#reproducing-these-cpu-measurements) select individual workloads and sample counts.

## Inspect a physics benchmark

Run `floki torture list` for the ordered JSON catalog of [physics cases](../verify/README.md#physics-case-plans-and-evidence). Supply an exact case code such as `floki torture list C01` to inspect one workload. Each entry pairs the recipe with the metric names in column order. The catalog describes inputs and measurement units. It contains no timing or device results.

## Run a physics case on a device

Select one backend and one adapter for each [run](torture/run.blood). On Windows, `floki torture run I07 d3d12 --enable-hardware 0` selects DXGI adapter 0. On Apple silicon, `floki torture run I07 metal --enable-hardware default` selects the default Metal device. Append `--strong` only for the intact C43 control. An unsupported case or a rejected device ends the command without a host fallback.

| Cases | What the reader measures |
| --- | --- |
| C01 and C43 | Sheet contact and seam opening, with an intact twin for C43 |
| S01 through S59 | Resolved node positions, velocities and contact response |
| I01 through I08 and O01 through O08 | Island contact, sea surface and vessel motion |
| R01 through R08 | Stacked body motion, support loads and bond failure |
| V01 through V08 | Tire traction and suspension response |
| E01 and E02 | Dam front arrival and plume rise from all 1,200 observations |

The [memory budget](torture/run.blood) allows 512 MiB for solver work and accounts for large histories separately. Tetrahedral cases retain 32 bytes per node per tick. S59 alone returns 1,574,400,000 bytes for 41,000 nodes. O06 retains 1,200 rows with a 256 by 256 surface and 128 vessel words per row. Each copy takes 315,187,200 bytes. The ocean budget covers the initial upload, device storage and readback. Leave room on the host for the returned copy while the staging buffer is live.

The [benchmark table](../../docs/benchmarks.md#reproduce-the-physics-checks) lists the cases measured on each device.

The command writes one JSON record after the queue retires and the physical reader accepts the history. It includes the adapter, program identities, dispatch counters, submission timeline, SHA-256 of the returned bytes and the observed event tick. The strong seam has no split, so its event tick is null. A missing calibration digest means the complete run could not be mapped to the host clock. A single observation cannot establish comparative performance.

## Verify device motion and final fields

After `blood --frozen check`, run the [packet checks](torture/dynamics_tests.blood) on any host. The second command requires an available D3D12 or Metal device.

```sh
blood --frozen --read-only-store test --release --engine native pkg/cli/torture/dynamics_tests.blood
blood --frozen --read-only-store test --release --engine native --tag hardware --show-output pkg/cli/torture/dynamics_device_tests.blood
```

The [device tests](torture/dynamics_device_tests.blood) compare each resolved S01 node against the reference and every R01 and R07 body against the integer solve. The V01 and V02 readers reconstruct wheel contact and measure the first response from all 1,200 ticks. E01 and E02 compare [measurements](../continuum/README.md#compute-contract) at all 1,200 ticks and every byte of the final field. E01 measures the first crossing of a plane 1.2 m into the tank. E02 measures the first hot smoke at 0.4 m. Each test alters a single mass unit at tick 601 and requires the reader to reject that copy even with a correct final field. The independent replays run after device completion and never supply state to the next dispatch.

## Compare a resident cloth run

Run `blood --frozen --read-only-store test --release --engine native pkg/cli/torture/device_tests.blood` after the workspace check, with permission to use a Windows Direct3D 12 or Apple Metal device. Add `--skip-tag hardware` to exercise plan validation alone. The [resident solver check](torture/device_tests.blood) records one C01 history and compares each tick with the scalar reference. The [timeline check](torture/timeline.blood) keeps each submission window aligned with its actual fence and dispatch range. A host wait is separate from the calibrated GPU work.

## Check a moving sphere against a pinned sheet

[Case C01](torture/cloth/trial.blood) clamps the perimeter of a 15 by 20 sheet with 50 mm spacing. At 240 Hz the CPU reference advances four XPBD substeps per tick, then projects free vertices against a frictionless sphere. The sphere rises for 240 ticks and leaves at tick 961. Each of the 1,200 records preserves position, Verlet history, velocity, inverse mass, contact, solver metadata, sphere input and topology identity.

The [geometric checks](torture/cloth/sweeps.blood) sweep nonincident vertices and edges over linear tick paths. The [controls](torture/cloth/trial_tests.blood) accept the untouched sheet and reject a folded corner passing through an interior face, even when both endpoints are clear. These CPU checks cover the 1 mm penetration limit, strain, pin motion, mass and profile symmetry. Tearing, self-contact response and device measurements require separate tests.

During each active tick the [contact measurement](torture/cloth/metrics.blood) includes both endpoints and the moving triangle faces between them. The solver subdivides each linear path until a sampled depth is within 0.00001 mm of the peak. A separate geometric bound must certify the 1 mm limit. An interval still unresolved after 16 subdivisions fails verification.

## Built-in module help

Run `./floki help` or `./floki help TOPIC [--json]` offline without loading a world or opening a GPU. Available topics are `overview`, `proof`, `physics`, `visibility`, `cloth`, `study`, `session`, `daemon`, `export`, and `audit`. Plain text prints a compact summary, parameters with units and ranges, commands, and one verified example. The `--json` option returns the same structured `HelpTopic` record. An unknown topic exits 2 and includes a `"fix"` field in JSON mode.

## Measure an elastic drape over a moving form

[C02 through C12](torture/drape/trial.blood) load a woven sheet from above. Air support leaves a net downward acceleration of 0.7 m/s². Moving forms make frictional contact until release at tick 961. Compare all 1,200 ticks against the [swept contact checks](torture/drape/ccd.blood), including paths whose endpoints are clear. Each vertex retains position, previous position, contact and the absolute tick in [the feedback stream](../cloth_xpbd/drape.blood).

## Replay the signal house escape

In the [signal house](proof/harbor.blood), the player crosses a flooded room behind cabinets, aims down at a shutter release and steps onto the quay. At tick 240, continuing sideways instead exposes the player to the watcher. A missed release leaves the shutter shut. The [route tests](proof/harbor_tests.blood) restore the same checkpoint and compare the remaining inputs, events, poses and final state. A five-second take contains 1,200 ticks and 150 frames.

## Replay decisions through a camera

The [game chapter cameras](showcase/play/director.blood) follow the signal house, warden, aqueduct, district, trainer and relay recordings. The [shutter clock](showcase/play/core/clock.blood) reconstructs each exposure from the surrounding world states. For [cooperative play](showcase/play/relay/scene.blood), both 1,920 by 2,160 views cover the same interval. Keep the two readers on the same take, frame and shutter sample when comparing player actions.

## Pack, verify, and preview a Steam release offline

Use `floki steam pack PLAN SOURCE NEW_PACKAGE` to assemble an offline package from a validated release plan and source tree. Check its independent index pin with `floki steam verify PACKAGE PIN`. Stage a local non-uploading preview with `floki steam preview GRANT GRANT_PIN RUNTIME PACKAGE PIN NEW_PREVIEW` (reports `"uploaded":false`). Use `floki steam vdf preview` below to write SteamPipe app and depot preview scripts without invoking SteamCMD.

## Generate a SteamPipe preview

For a Blood project, `game package` binds a single target's payload to its build receipt. Use the independent [SteamPipe writer](../steam/README.md) to plan multiple depots without reading payload files. The IDs below are local examples.

```sh
floki steam vdf preview --app 4900001 --desc "Desktop test" \
  --depot 4900002 windows-x64 --root ../windows --file game.exe . \
  --depot 4900003 linux-x64 --root ../linux --file game . \
  --depot 4900004 macos-arm64 --root ../macos --file game .
```

Supply app options before the first depot. `--content-root` and `--build-output` default to `../content` and `../output`. A depot inherits the content root unless it supplies `--root`. Repeat `--file LOCAL DEST` for each mapping. Attach `--pin SHA256` or `--recursive` to a mapping and `--exclude PATTERN` to a depot.

The output directory must be new. It receives the app script, one script per depot and `steampipe.receipt`. Standard output contains the same receipt. A pin records an expected digest. The writer verifies the script bytes and never invokes SteamCMD. The scripts use Valve's [Preview setting](https://partner.steamgames.com/doc/sdk/uploading) and omit SetLive.

## Return through the aqueduct

The [aqueduct route](proof/aqueduct.blood) uses held movement and separate jump and use presses. Pick up the boots to clear the gate, cross the chunk boundary and light the beacon. Without the pickup, the moving gate blocks the crossing. The [checkpoint tests](proof/aqueduct_tests.blood) reload the tile map and player at tick 800 and replay the final 400 ticks, including the return across the seam.

The [root bridge](showcase/play/vault/walk.blood) keeps its two spans at the recorded walking height. The [thorn](showcase/play/vault/briar.blood) follows both edges of the moving gate. The [exposure sampler](showcase/play/vault/scene.blood) steps the physics between saved poses so the closing stroke lands at tick 125. Only the camera follow uses a smoothed path. The tracking shutter spans ticks 4.25 to 5.25 in each eight-tick frame. Its four sample centers are 4.375, 4.625, 4.875 and 5.125 ticks. The [traveler's wick](showcase/play/vault/lantern.blood) moves with the hand while light from the flowers scatters through the grove.

The [winter crossing](showcase/play/delta/scene.blood) keeps 10,000 individual folded couriers on their recorded routes. The two sides use copper and blued metal. The exposed roofs take snow while the moving foils stay clear. On the island, the [furnace](showcase/play/delta/foundry.blood) sends a drifting plume through an open grate. Each bascule carries its own row of hooded signal lamps. A centred 22.5 degree survey shutter holds individual routes in focus across the industrial apron. A [fractured ice shelf](showcase/play/delta/winter.blood) leaves a clear channel between the banks.

The two [lock keepers](showcase/play/relay/scene.blood) look through separate 1920 by 2160 sensors. Both confirmed views track the same [heron launch](showcase/play/relay/launch.blood) from opposite banks. The paper lanterns and folded feathers use the engraving stock, with indigo crosshatching on warm paper. The gate rises only while both controls engage. The west keeper sees the wider gate and the east keeper has a closer view of the launch. The two shutters share the same four survey times.

The [flight camera](showcase/play/convoy/shutter.blood) also uses the 45 degree tracking shutter. Each sample follows the rigid bodies through the actual bank and rendezvous while the camera sweeps across the [forested bank](showcase/play/core/foothill.blood).

## Follow the harbor crossing

The [rendezvous camera](showcase/play/convoy/scene.blood) tracks the trainer from the runway to the escort. The [four exposure times](showcase/play/convoy/shutter.blood) resolve the decision, bank and rendezvous between the 30 Hz knots. The trainer uses recorded thrust to set propeller pitch, with a 2,110 rpm governor for shaft rotation. The [escort](showcase/play/convoy/escort.blood) runs on the same displaced water surface as its wake.

## Stage multi-platform exports offline

Run `./floki export TARGET WORLD.json|WORKSPACE_DIR OUT_DIR [--opt z|3] [--lto full|thin]` (backed by [`pkg/mobile_web`](../mobile_web/README.md) and evaluated world resolution in [`pkg/companion/workspace.blood`](../companion/workspace.blood)) to stage verified offline bundles for `windows-x64`, `macos-arm64`, `linux-x64`, `ios-arm64`, `android-arm64`, `web-wasm`, `xbox-gdk`, `ps5`, or `switch2`. Pass a built-in Pure Blood scene spec (`builtin:calibration-studio` or `builtin:block-study`), an explicit ABI 1 `WORLD.json` file, or a Pure Blood workspace directory containing a verified evaluated world artifact (`WORLD.json` or `out/world.json`). Unevaluated Pure Blood source directories fail closed with `invalid: workspace.unevaluated` and a `fix` hint instead of substituting a hardcoded calibration room. Each export writes `target-profile.json`, `build-recipe.json` (exact Blood `0.0.30` `--target`, `--emit`, `--opt`, and `--lto` flags), target surface or Console HAL checklist manifests (`index.html`, `present.wgsl`, and `world.fpak.json` for `web-wasm`; `ios-surface.json`; `android-surface.json`; `desktop-surface.json`; or `console-hal-checklist.json`), and a readback-verified `export-manifest.json`.

Confirm [partner access](../../docs/steam.md#confirm-partner-access) separately before preparing a private preview. A private host must supply a complete list of mounted depots and preserve the original demo launch context through shutdown. The local package and review commands cannot establish a Steam license.

The CLI never launches packaged executables. See [Steam offline packages and delivery checks](../../docs/steam.md) for offline package verification (`floki steam pack|verify|preview`) and SteamPipe VDF generation (`floki steam vdf`).

## Check the hull against a spectral sea

The [ocean trials](torture/ocean/trial.blood) couple a 128 m periodic FFT tile to a four-pontoon vessel at 240 Hz for five seconds. Each tick records the full elevation grid, six-axis hull state and eight samples on the displaced surface. The [checks](torture/ocean/metrics.blood) cover conjugate pairs, direct Fourier evaluation, displaced mass, heave, roll, restoring forces, continuity across the tile boundary and the time of each physical event.

## Run the wheel contact trials

The [braking camera](showcase/physics/wheel/assembly.blood) tracks the contact on a dry test lane beside the [pit gallery](showcase/physics/wheel/track.blood). The [pressed arch](showcase/physics/wheel/mudguard.blood) follows chassis pitch. The [forged spokes](showcase/physics/wheel/spokes.blood) stop with the axle while the car can still slide. The tread and sidewall sample the unloaded rubber at matching angular stations, so the grain follows the compressed contact patch.

V01 to V08 put a sport sedan through launch, locked braking, reverse, coast, split friction, combined slip, banking and wheel lift. Each 240 Hz tick records six channels per wheel, horizontal travel and translational kinetic energy. The [four-wheel trials](../vehicle/README.md) describe the controls, event rules and packed feedback. The [recorder](torture/vehicle/record.blood) preserves the observations for replay.

All 13 legacy module ceilings across [`pkg/graph`](../graph/README.md), [`pkg/netcode`](../netcode/README.md), [`pkg/rig`](../rig/README.md), [`pkg/terrain`](../terrain/README.md), [`pkg/vehicle`](../vehicle/README.md), and [`pkg/visibility`](../visibility/README.md) have been retired from [limits.blood](standards/limits.blood) after splitting into acyclic domain subfolders under the 800-line standard limit.

## Prepare and check a Studio rehearsal

Run `./floki forge example beam` to print the calibration input and `./floki studio discover` to print a proposed discovery request. Follow the [Studio bridge guide](../../docs/roblox-bridge.md) for export, readback, review and rollback. Use `./floki studio verify-copies FIRST.json SECOND.json` to [compare two independently recorded places](../../docs/roblox-bridge.md#compare-two-independent-copies). All commands run offline. The bridge sends no requests and grants no publishing rights.

## Reroute a district workforce

In the [district simulation](proof/delta.blood), the player places a work district and then cuts or reinforces the direct crossing. Closing it redirects 10,000 workers through the [northern route](proof/delta_routes.blood). Keeping it open costs more up front and gives the district more staffed time. The [replay tests](proof/delta_tests.blood) restore tick 128, before the choice, then compare the remaining inputs, events, unit positions and final accounts. Both lockstep peers run locally.

## Watch the district crossing

The [district shot](showcase/play/delta/scene.blood) follows a closing drawbridge, traffic diversion and construction. The [10,000 foil couriers](showcase/play/delta/couriers.blood) use the recorded positions on the harbor plan. Fixed flight levels separate couriers sharing a location. The vertical spacing belongs to the view and has no effect on travel time or staffing.

## Inspect a forest take

Run `./floki rain-audit` for the [After Rain study](../../docs/after-rain.md). The [CPU report](rain_report.blood) checks the Reed performance, liquid and fuel balances, indirect lighting at a fixed point in both views and the entire stereo track. The output is a JSON record. This check creates no images or media files.

## Compare progressive tears

The [C43 loom](showcase/physics/press/sail.blood) exposes the same 28 pairs of torn vertices as the cloth trial. The [madder pattern](showcase/physics/press/madder.blood) is woven into seven warp and weft bundles per solver cell. A rest chart fixes the fine canvas relief to the yarns as the sheet recoils. Short [frayed ends](showcase/physics/press/selvedge.blood) appear only at a measured opening. They add no mass or constraint to the solver.

Run `floki torture list C50` to inspect a [progressive seam case](torture/fracture/trial.blood). The eight cases C44 through C51 pair a small-strain membrane with a stronger twin under identical motion. The [observations](torture/fracture/record.blood) distinguish the first broken edge from a fully separated panel. The cuff uses unrolled coordinates.

## Compare a torn seam with an intact sheet

The [C43 CPU trial](torture/tear/trial.blood) pulls the grips of a 20 by 28 sheet apart by 35 mm. Two 1,200-tick solves share a 240 Hz drive. Only the seam strength changes, from 0.8 to 3.6 N/m. The [fracture checks](torture/tear/fracture.blood) compare forces on adjacent triangles and verify shared endpoints, mass, momentum and the rewired mesh. [Sweeps](torture/tear/sweeps.blood) cover both substeps. The [intact trace](torture/tear/controls.blood) has its own digest alongside the clear and crossing controls. Each [FTS1 record](torture/tear/record.blood) carries positions, velocities, mass, triangles, both sets of seam loads, tear events and coupling impulses.

The [C43 regression](torture/tear/trial_tests.blood) pins the torn sheet at tick 106 and checks which vertices carry the contact load as the seam opens. Nearly parallel edges can have almost identical gaps at opposite ends. The closest point determines how the solver distributes the force, so a change in contact weights can alter the recoil from tick 107 onward. Check both the raw torn trace and the peak strain series when reviewing the reference digest.

## Frame six measured contacts

The [shutter](showcase/physics/primitives/timing.blood) samples four odd ticks per 30 Hz frame. Each four-second view follows one simulated event. The [sail](showcase/physics/press/sail.blood) separates on the inspection bed and the [fender](showcase/physics/press/fender.blood) recoils under the platen. The [white studio](showcase/physics/primitives/studio.blood) shows the lower surface of the moving ram and the fixed anvil in one view. The clear rubber uses the measured tetrahedral boundary. Trapped air follows [the local deformation](showcase/physics/press/inclusions.blood) as optical detail without adding simulated mass or pressure. The [bow](showcase/physics/ocean/scene.blood) rides a displaced spectral grid. Its [survey cabin](showcase/physics/ocean/catamaran.blood), winch and timber deck follow the same rigid transform. The camera holds a level horizon as the hull drops into a [limestone passage](showcase/physics/ocean/karst.blood) between [palm islands](showcase/physics/ocean/isle.blood). The [twin wakes](showcase/physics/ocean/catwake.blood) use velocity relative to each wet buoyancy cell. Surface ridges, foam and their slopes remain outside the one-metre contact bands. These features affect rays through the shallows without changing the wave samples used to compute hull motion. The karst cliffs share normals at the wraparound seam. Layered crowns grow from the ledges and catch coastal haze at their own depth. The [tire](showcase/physics/wheel/assembly.blood) takes its load and traction from the front suspension. The final two views follow the [cargo bonds](showcase/physics/quarry/cargo.blood) and [water drops](showcase/physics/quarry/spray.blood).

The [quarry rig](showcase/physics/quarry/masonry.blood) carries a [stone mosaic](showcase/physics/quarry/marquetry.blood) across the R07 span. Each slider owns its tiles. The camera records the first loss of a bond and the first floor impulse for each free tip, including contacts between exposures. The [chalk plume](showcase/physics/quarry/dust.blood) models the visible scatter from these impulses. Its expansion and settling never feed back into the pile. The [stone arcade](showcase/physics/quarry/arcade.blood) sits behind the full range of the guideways. The paving stops short of the contact slab. Behind the arcade, the [terraced quarry](showcase/physics/quarry/bench.blood) exposes dipped mineral bands and broken stone along each upper lip.

The [inlaid borders](showcase/physics/quarry/inlay.blood) stop at the edge of their stone. The [bronze ways](showcase/physics/quarry/moulding.blood) guide the four centre columns between the carved capitals. Broken keys and landings also launch [small chips](showcase/physics/quarry/spalls.blood) outside the span. These follow gravity through one damped rebound as a secondary effect.

## Check a two-camera fracture

Run `./floki station-audit` for the [Kestrel orbital station](../../docs/station.md). The [CPU report](station/report.blood) compares a release, a held link and a drag control. It verifies the complete simulation clock, selected rays in both cameras and the full dry stereo track. The JSON contains numeric evidence and digests. The command writes no frames or audio files.

## Check a fast crossing

The [C35 through C42 trials](torture/impact/trial.blood) drive thin obstacles through a tensioned sheet. [Independent sweeps](torture/impact/sweeps.blood) examine the passage between samples. Preserve the actual last row of each [device batch](torture/impact/device.blood) as the next input. Each batch covers up to 32 ticks.

## Inspect a scene without a GPU

Run `./floki plan --example gate.html` to measure a workshop gate and its stop. Open the new file locally and select the gate to see where it hits. For a world, run `./floki plan builtin:calibration-studio room.html` or `./floki plan builtin:calibration-studio detail.html 0 1000000000 0.35`. The [plan guide](../../docs/scene-plan.md) explains the drawing, exact geometry and envelope checks.

Every command that accepts a `WORLD` input (`probe`, `catalog`, `scout`, `verify`, `render`, `storyboard`, `bench`, `plan`, `export`, `export-usda`, `session` and `daemon`) resolves built-in Pure Blood scene specs directly in memory with zero filesystem reads or JSON parsing: `builtin:calibration-studio` (aliases `preset:calibration-studio`, `preset:room`) and `builtin:block-study` (alias `preset:block-study`). Unrecognized `builtin:*` or `preset:*` specs fail closed with `invalid: world.builtin`. Disk JSON manifest paths continue to work as before.

```sh
./floki probe builtin:calibration-studio
./floki catalog builtin:block-study
./floki scout builtin:calibration-studio 0 wide
./floki export-usda builtin:calibration-studio calibration.usda
```

| Command | What it checks or returns |
| --- | --- |
| `probe WORLD` | Parse the world, validate each room and evaluate both cameras at the start of every shot. Return the ABI and counts of sets, parts and shots. |
| `plan WORLD NEW.html [PART_INDEX TIME_NS CUT_M]` | Measure the dressed set at the requested time. Defaults are part 0, time 0 ns and a cut at world Y = 1.2 m. The output must be new. The JSON receipt includes a readback digest. |
| `catalog WORLD` | List sets, generated props, lights, parts, shots and actors. Part indices start at zero. |
| `scout WORLD PART_INDEX SHOT_ID` | Inspect the opening instant. Matrices use row-major order. Projected coordinates start at the top left. An off-screen point retains its coordinates. A point behind the camera has a null projection. |
| `export-usda WORLD OUT.usda` | Write the [Floki USDA profile](../interop/usda.blood) and verify reconstruction from disk. Custom attributes retain the scene recipe. Arbitrary USD stages are outside this profile. |

### Check physics inputs

Every command that loads a world checks all parts before a device opens or an output file is created. The [room solver](../physics/README.md) consumes wind, rain, smoke, fire and fluid. Wind alone activates the field. A shot without new inputs can still show the simulation left by an earlier shot in the same room.

Until the world format carries the required bindings, cloth, hair, contact and fracture directives exit 1. The diagnostic names the part, shot and set, the shot start in nanoseconds, and each unbound input's zero-based index, kind and target. `verify` also returns this diagnostic in the JSON field `manifest_error`. Check the entire world even when rendering just one shot.

Run `blood --frozen test pkg/cli/sop_identity_tests.blood` to compare a refined and sculpted mesh across the CPU rasterizer and the [GLB projection](../interop/README.md#export-an-edited-polygon-mesh-to-glb). The test picks a pixel, looks up the triangle in the projection map and reconstructs its UV from decoded GLB indices.

Run `blood --frozen test pkg/cli/light_plate_tests.blood` to project a small emissive solid through GLB, the [CPU path tracer](../render/README.md#cpu-materials-and-light-transport), a mixed-precision EXR and the compositor. The test checks linear values above one before the preview curve.

## Measure a change of contact islands

The [2D island trials](torture/islands/trial.blood) simulate eight worlds for five seconds each at 240 Hz. [Independent checks](torture/islands/metrics.blood) traverse the contact and joint graphs, track feature IDs and check each color batch for conflicting writes. The worlds include two opposing orbits, a closing bridge, a cut link, collective sleep, a wake impulse, a rotating capsule, a 40 m/s projectile and a 32-spoke hub. Compare impact times with continuous relative travel or the root of the swept blade distance. [Replay data](torture/islands/record.blood) binds each tick to the drive, body states, topology and impulses. The [device input](torture/islands/device.blood) contains the drive and the unsolved world.

## Reproduce the Helio CPU regression

Run `./floki helio out-helio` with a **new directory**. The [recipe](helio/demo.blood) uses only generated inputs. It does not open a graphics device. A run produces 14 files and a final `manifest.json` with their byte counts and SHA-256 digests. The same JSON goes to standard output. Keep the manifest separate when checking a later run. A partial directory without a manifest is incomplete.

| File | What it records |
| --- | --- |
| `dial-{0,120,300}.glb` | [Six vanes and a hub](helio/geometry.blood) in metres, with a pose at each 240 Hz tick shown. Each GLB is a static snapshot. The [CPU rasterizer](helio/scene.blood) reads the exported triangles back before drawing. |
| `helio.usda` and `helio.vdb` | A relative UsdVol field binding and one procedural fog grid. Keep the pair together. The sky uses an [orthographic density projection](helio/volume.blood). The GLB is a separate asset. |
| `wide-{0,120,300}.exr` and `portrait-120.exr` | Scene-linear AP1 foreground plates with FLOAT red, HALF green, blue and coverage, plus a UINT object ID. The rasterizer averages four linear samples and keeps the nearest covered sample's ID. Independent projections share one [timed pose](helio/motion.blood) at the cut. |
| Matching `.png` files | [Composited previews](helio/comp.blood) at 688 by 480 and 270 by 480. The recipe grades the hub by ID, merges the sky, adds glow and checks an interior crop before applying an artistic display curve. |
| `release.wav` | [Procedural metal Foley](helio/foley.blood) from six release events. The 24-bit stereo file includes propagation delay after the source event at sample 24,000. |

The specified tensile load reaches its threshold at tick 120 (0.5 seconds). Release adds no impulse. Tangential motion carries the pieces away. The images use faceted lighting and a static density field. They do not measure device performance, simulate gas transport or establish a calibrated viewing transform.

Run `blood --frozen test pkg/cli/helio/demo_tests.blood` for replay, motion, audio timing, both camera gates, malformed data and existing-directory rejection.

## Operate the harbor gate together

In the [two-player relay](proof/relay.blood), each operator walks to a winch. Both must hold it for the gate to open and the boat to pass. The [transport tests](proof/peers_tests.blood) run a real TCP listener and two clients on the loopback interface. Each client supplies 150 controls and checks the confirmed state at tick 1,200. A [separate simulation](proof/relay_link.blood) delays and reorders packets to test corrections and stale input rejection. Loopback does not measure internet latency.

## Place recorded sound at a contact

The [game edit](showcase/sound/play.blood) reads each action in the seven saved takes. The [physics edit](showcase/sound/physics.blood) places the six impacts at the measured ticks of each shot. Each 240 Hz tick spans 200 stereo pairs at 48 kHz. Keep the four recorded stems with the mixed programme when checking the release frame.

## Edit a scene or serve an agent

Run `./floki session --api focal_mm` to discover fields. Try `./floki session builtin:calibration-studio --name lab --rev 0 --op-id lens --set /parts/0/shots/0/camera/focal_mm=50` for one in-memory edit. Add `--state lab.session` to keep a private journal across invocations. Keep the original world unchanged.

Run `./floki daemon --stdio builtin:calibration-studio --name lab --read-only` for a warm, read-only MCP session. Standard output carries one JSON-RPC reply per request. See [agent sessions](../../docs/agent-session.md) for revisions, Psychoscript, recovery, CPU sampling and the package-private [planner helpers](planner/core.blood) inside `floki_cli`.

Run `./floki daemon --preview WORLD.json|WORKSPACE_DIR --name lab --port 0 --web-only --read-only` (for example with `builtin:calibration-studio`, an explicit ABI 1 `WORLD.json`, or a Pure Blood workspace containing an evaluated `WORLD.json` or `out/world.json` artifact) for the [loopback inspector](../companion/README.md) and its versioned `/v1/s/{session}/control` and `/v1/s/{session}/events` routes. Unevaluated Pure Blood source directories fail closed with `invalid: workspace.unevaluated` and a `fix` hint rather than substituting a hardcoded calibration room; use `floki film serve` / `--serve` on a built film binary or export an evaluated `out/world.json` first. Its readiness line reports the selected port. Read-only mode blocks all stepping changes, pins, seeks and control requests. Pass `--state FILE` to share a verified journal and viewport references with the [local agent methods](../../docs/agent-session.md#viewport-methods).

For a [live production still on Windows](../companion/README.md#review-a-production-still-on-windows), supply `--enable-hardware d3d12 --build-sha256 HEX` with `--web-only`, a persistent state and a new grant file. Use the reviewed executable from the repository root and reserve the adapter before starting. The [worker](mcp/cli.blood) shares the offline scene request, graphics submission, readback and verification path, and shares `floki_companion.CompanionClock` with the companion hub so draw issuance, revision acceptance and still publication check device freshness and timestamp retained stills on one monotonic clock. It leaves motion encoding and the native game loop disabled.

The optional TLS profile requires `--tls-chain PEM --tls-key PEM --grant-file NEW_FILE`. Choose a `--grant-role` of `viewer`, `reviewer` or `playtester` and a `--grant-profile` of `ed25519` or `hs256`. The [host adapter](mcp/cli.blood) opens separately requested `--control-port` and `--media-port` listeners for WebSocket and HTTP/2. All ports are loopback-only. Keep Blood's pre-alpha, unaudited cryptography private and experimental.

The [Live Companion](../companion/README.md#module-layout) package organizes its HTTP framing (`http/framing.blood`), control lease (`control/lease.blood`), session state (`state.blood`), WebSocket control stream (`websocket.blood`), and loopback listener (`server/loopback.blood`) in acyclic domain folders, retiring the `pkg/companion/server.blood` ceiling from [limits.blood](standards/limits.blood).

Use the package-private [two-camera sharding helpers](../../docs/shards.md) inside `floki_cli` to assign frozen frame ranges, recover interrupted leases and reconcile cached observations before ordered assembly.

## Stop the ferry winch

At the [ferry winch](proof/warden/play.blood), duck under the counterweight, strike the brass pin and reach for the key. Stopping the drum lets the pilot offer a crossing. Raise the gate or hold the ferry in shelter. Delay only the strike by 144 ticks and the pin sweeps past the glove. The [interlock](proof/warden/story.blood) rejects the key script, leaving the gate locked and only the shelter choice available. Both routes restore the same mid-dodge save and reproduce every remaining scene and event.

## Check spray, ribbons and decals

[E03 through E08](torture/effects.blood) advance 1,200 ticks at 240 Hz. Four pools launch one droplet per site through a fan jet, stepped reversed depth, a sparse distance field and a turbulent wall. Each record retains position, velocity, age and contact impulses per unit mass. Two overlapping ribbons change draw order and composite color. A moving panel occludes a projected decal. The trace records emitted and retired counts, mass balance and the first measured impact, order change or occlusion.

## Migrate a mouth pose

Save the following input as `pose.json` and run `./floki migrate-visemes pose.json`. The command prints a [migration manifest](../rig/README.md#import-a-tagged-viseme-pose) and leaves the input unchanged.

```json
{
  "source": {
    "visemeSchema": 1,
    "speaker_id": "reader",
    "language": "id",
    "mode": "Words",
    "timing": "Authored"
  },
  "weights": [
    {"id": "V09", "ipa": "ŋ", "value": 0.25, "confidence": 0.9},
    {"id": "V09", "ipa": "h", "value": 0.75}
  ]
}
```

The two inputs route to channels 14 and 17 respectively. Each entry retains its original numeric ID, IPA, weight and optional confidence. A historical V09 without IPA fails even if the weight is zero. Unknown dictionary versions and contradictory labels are errors. This command is an explicit offline migration helper. Runtime speech accepts only `visemeSchema` 2 and rejects schema 1 sources; an untagged ABI 1 world continues to use the current rig dictionary.

## Check a scene and its media

```sh
./floki verify builtin:calibration-studio
./floki verify world.json --png opening.png --pcm mix.f32le --channels 2
./floki verify world.json --expect reviewed-job.json --png opening.png --pcm mix.f32le
```

The current editorial policy has no tension-cue minimum. It checks authored cues, timing, physics inputs, rooms, poses and framing. There is no `--profile` flag; passing one exits 2.

The built-in [calibration studio](../graph/manifest.blood) command exits 1 because framing fails. It reports `framing_passed: false` and the timeline check passes with its one authored cue. Look under each shot's `framing` for the cause and failure time.

Without `--expect`, the CLI measures files without checking their production identity. Omitted media gates are null.

- `--png` reads a non-interlaced RGBA8 PNG.
- `--pcm` reads raw interleaved little-endian float32 audio at 48 kHz. Inspection requires full program duration, −14.2 LUFS ±0.5 LU, at most −1 dBTP and no clipping. Stereo is the default. Use `--channels 1` for mono. `--channels` requires `--pcm`.

### Verify against a trusted job

Pass a separate UTF-8 JSON file of at most 64 KiB with `--expect`. Its `profile` field must be `"neutral"`. Include `frame`, `mix` or both. Omit unused targets. Null, duplicate and unknown fields are invalid. Replace each placeholder below with the corresponding independently reviewed [producer receipt](capture.blood) digest, 64 lowercase hexadecimal characters.

```json
{
  "version": 1,
  "profile": "neutral",
  "frame": {
    "part_index": 0,
    "shot_id": "wide",
    "t_ns": 0,
    "aspect": "imax",
    "identity_sha256": "<reviewed frame identity>"
  },
  "mix": {
    "channels": 2,
    "target_lufs": -14.2,
    "tolerance_lu": 0.5,
    "max_true_peak_db": -1.0,
    "identity_sha256": "<reviewed mix identity>"
  }
}
```

- Supply exactly the requested files. `part_index` is zero-based. `t_ns` counts nanoseconds from the start of that part and must fall within the shot, excluding its end.
- `imax` requires 3870 by 2700 pixels and `vertical` requires 1080 by 1920. For a reference image, use `"aspect": "custom", "width": 86, "height": 60`. Custom dimensions must match the decoded image, fit within 8192 pixels per side and preserve exactly 43:30 or 9:16.
- The mix covers all parts in order. Its contract supplies the channel count (1 or 2) and finite meter limits. Tolerance must be nonnegative and clipping always fails. An explicit `--channels` must agree.
- A rejected or unreadable file exits 1. Check `image_error` and `mix_error` separately. Scene or contract parsing failures use `manifest_error`. An observed identity may accompany a failed comparison. Always require exit 0 and `passed: true`.

Producers call `record_readback` with the actual render request and RGBA8 buffer. For a mix, `floki_verify.capture_mix` takes the whole mixer output and returns a `MixIdentity`; inside `pkg/cli`, the package-private `record_mix` helper wraps that identity in a `MixReceipt` and can publish `.f32le` samples for in-package tests. The `identity_sha256` values in those receipts bind the manifest and media coordinates to decoded content. Keep approved values separate from the candidate files. Raw content hashes and a candidate's own report cannot establish approval. One frame and a mix cannot establish whole-film coverage or rights clearance.

The [media verifier](../verify/README.md) now organizes its modules in acyclic domain subfolders (`abba/`, `mux/`, `scene/`, `steam/`, `studies/after_rain/`, `torture/`), retiring the three legacy `pkg/verify` size ceilings from [limits.blood](standards/limits.blood).

## Prepare and audit an offline compute program

`shader-plan` accepts a program from the table and a target (`spirv`, `dxil` or `msl`). It prints a JSON build plan with the UTF-8 Slang source, BLAKE3 digest, entry point, constant buffer size, file names and argument vector. The CLI has no process capability. The build host runs the compiler. This example uses PowerShell 7 from an empty directory with the executables on PATH.

| Programs | Compute entry | Group | Uniform bytes |
| --- | --- | --- | ---: |
| `query` | `flokiCompute` | 8 × 8 × 1 | 0 |
| `projection`, `diffuse` | `flokiCompute` | 8 × 8 × 1 | 176, 96 |
| `flip-scatter`, `flip-product`, `flip-correct`, `flip-gather` | `flokiFlip` | 64 × 1 × 1 | 64 |
| `pyro-reaction`, `pyro-buoyancy`, `pyro-pressure` | `flokiPyro` | 64 × 1 × 1 | 16 |
| `bake` | `flokiBake` | 64 × 1 × 1 | 16 |

```powershell
$plan = floki shader-plan diffuse spirv | ConvertFrom-Json
if ($LASTEXITCODE -ne 0) { throw "Cannot prepare shader" }
Set-Content -LiteralPath $plan.input -Value $plan.source -Encoding utf8NoBOM -NoNewline
$arguments = $plan.arguments
slangc @arguments
if ($LASTEXITCODE -ne 0) { throw "Slang compilation failed" }
floki shader-audit diffuse spirv .
if ($LASTEXITCODE -ne 0) { throw "Shader audit failed" }
```

To build another program, change the name in both commands. For the [liquid kernels](../../docs/fluid.md), `flip-product` applies the pressure matrix to a vector. The [gas kernels](../../docs/volumes.md) use the default `PyroConfig`. Use the library generator directly for other material values.

Generate each target in a fresh directory. Use a trusted compiler, retain its version and validate DXIL with `dxv` before use. `msl` produces source for the Apple compiler. The [GPU guide](../gpu/README.md) describes the layouts and limits. Projection computes the clip coordinates of a displaced point using two float4 inputs and two matrices. Diffuse reads a linear RGBA buffer and preserves alpha. The [asset kernel](../gpu/README.md#bake-normals-and-occlusion-offline) projects signed normals and traces ambient occlusion rays. Build its buffers from a [prepared cell](../render/README.md#prepare-a-compute-dispatch).

`shader-audit` checks the exact source, reflection and artifact envelope against the requested program and target. It returns BLAKE3 digests and the output byte count. Preserve all three files together with the compiler and validator records. A successful audit does not establish device execution or authenticate a compiler invocation.

For the fixed [Vulkan kernel](../gpu/vulkan/README.md), use `floki shader-audit npr vulkan DIRECTORY`. The command reads `spirv.json`, `hlsl.json` (up to 1 MiB each), `floki_npr.spv` and `dxil.txt` (up to 4 MiB each). The JSON result contains `c_assertions`, `ray_query_init` and `ray_query_proceed`. The separate build program runs the compiler and validators. Missing or inconsistent artifacts fail before the CLI emits a result.

The [ray query plan](ray/files.blood) reads the same source for all three targets. Run `floki shader-plan query TARGET` with `spirv`, `dxil` or `msl`, compile the result and run `floki shader-audit query TARGET DIRECTORY`. The latter accepts only the reviewed module for its target. See the [SPIR-V](../../docs/vulkan-query.md#emit-and-verify-offline), [DXIL](../../docs/dxr-query.md#cli-example) and [Metal](../../docs/metal-query.md#emit-and-verify-offline) examples.

## Run a Windows compute diagnostic

Use `floki direct-compute plan` to emit all 19 Slang build plans and `floki direct-compute audit DIRECTORY` to inspect the resulting files. `floki direct-compute oracle CASE` prints CPU reference words and the planned buffer and dispatch counts. Choose `all`, `flip`, `pyro`, `skin` or `bake`. The [DirectCompute guide](../../docs/direct-compute.md) gives the build sequence and comparison tolerances.

Only `floki direct-compute run CASE DIRECTORY --enable-hardware INDEX` opens the selected DXGI adapter. Run it in a disposable process. The combined case keeps pressure vectors, intermediate gas fields and skinned bake blockers on the device. An error exits without a partial result. The GPU package uses the existing indirect-call grant. Its `verify` dependency is test-only.

The [Vulkan compute check](../../docs/vulkan-compute.md) uses the same 72-cell gas input. Compile the reaction, buoyancy and pressure programs for SPIR-V, then run `floki device-compute vulkan DIRECTORY --enable-hardware INDEX`. It validates four gas streams and a two-cell pressure control after one submission. Use the ordinal from the Vulkan probe.

## Measure a guided cargo collapse

[R01 to R08](torture/pile/trial.blood) run for five seconds at 240 Hz. Guides constrain the rotation and depth of the 0.25 m cubes. The [measurements](torture/pile/metrics.blood) cover displacement, peak residual speed, missed supports, per-body impulse imbalance, failed shear limits and event ticks. The hopper uses 256 channels of 16 cubes. R07 changes link topology between existing blocks. R08 uses seeded debris to drive impact shoes. The [guided solver](../rigid/pile_kernels/scene.blood) handles these constraints separately from the six-degree-of-freedom rigid world.

## Inspect a Windows device

The [device command](device/probe.blood) requires Windows x64, a named API, an explicit switch and a zero-based decimal adapter index. Running the command without the switch exits 2 before device discovery. Run each diagnostic in a fresh process. Index zero is an example. Check the identity in each result because Vulkan and DXGI can enumerate devices in different orders.

```powershell
.\floki.exe device-probe vulkan --enable-hardware 0
.\floki.exe device-probe dxgi --enable-hardware 0
```

- [Vulkan](../../docs/vulkan-probe.md) requires a discrete Vulkan 1.4 adapter. Success includes queue, heap, allocation and fence observations.
- [DXGI](../../docs/windows-probe.md) requires an NVIDIA adapter with an eligible encoder driver. Success includes the adapter LUID, the D3D12 raytracing tier and codec counts in two concurrent NVENC sessions.

The [ray query diagnostic](ray/command.blood) accepts `floki device-query vulkan DIRECTORY --enable-hardware INDEX` or `floki device-query dxr DIRECTORY --enable-hardware INDEX`. Use a reviewed shader directory and an explicitly authorized adapter. Each command checks 44 ray results against the CPU reference. Inspect the [Vulkan build modes](../../docs/vulkan-query.md#explicit-device-dispatch) and [DXR limits](../../docs/dxr-query.md#cpu-checks-and-hardware-limits) before use. Exit the process on any error. The commands do not produce images or video.

The [film device diagnostic](device/probe.blood) runs the pinned ray-query film path on an explicitly authorized adapter: `floki device-film dxr REFLECTION_JSON DXIL --enable-hardware INDEX` or `floki device-film vulkan REFLECTION_JSON SPIRV --enable-hardware INDEX`. Both check the artifact before opening a driver, render the fixed triangle proof in a fresh process and print the receipt or observation as JSON. The [denoise device diagnostic](device/probe.blood) runs the three pinned DXIL denoise stages with `floki device-denoise DXIL_DIR --enable-hardware INDEX`, decodes the readback, compares the color against the CPU reference and prints the maximum absolute difference and bit-exact pixel count. Both commands require explicit hardware consent and a zero-based adapter index, exit 2 with usage for invalid arguments, and exit 1 with diagnostics for missing files or device failures.

The [CLI manifest](package.blood) declares an empty list of native symbols. Blood 0.0.30 requires the executable entry to supply `std.Unsafe` for driver service calls. The [entry point](dispatch/entrypoint.blood) supplies it outside the driver services. The device probe, query, film and denoise commands request it. Ordinary scene commands retain their existing requirements. The GPU package owns the named system imports, dispatch tables and handle lifetimes. Within `pkg/gpu`, Windows D3D12, DXGI, NVENC and Vulkan system DLL loading routes through the single [`win_loader/`](../gpu/win_loader/system.blood) leaf and acyclic backend domain subfolders.

These Windows diagnostics produce no frames. Check for exit 0 and a matching device before using a JSON result. A failed probe or an unwritable report returns 1 and sends the diagnostic to standard error. The integrated executable still links the existing renderer. Each guide also explains how to check the loader independently.

## Light a rescue at sea

In [The last signal](showcase/beacon/scene.blood), the camera follows a braided hawser through a storm swell. At tick 2,160 the tug releases its hook and a searchlight finds the second vessel. Both camera heads use the [same recorded motion](showcase/beacon/motion.blood) at 240 Hz. The 26 mm and 32 mm lenses each open to f/4. Each frame averages four shutter samples in linear light. The sea combines the recorded swell with shorter wind waves, bow displacement and [spray](showcase/beacon/spray.blood) from earlier hull motion. One directly sampled spherical light transfers the key to a hooded lamp. The wheelhouse panes use the transmissive interface at an index of 1.515.

## Follow the release from the wheelhouse

The tug coxswain reaches for the hook release and turns to check the cutter. Its pilot shields their eyes when the searchlight arrives. [Both pilots](showcase/beacon/crew.blood) brace against the recorded deck motion, with two-bone arm solves for wheel and lever contact. A wind-driven [cloud bank](showcase/beacon/storm.blood) surrounds the strait. Short wind waves break up reflections, and the [bow crests](showcase/beacon/surf.blood) respond to the motion of each hull relative to the water. A chart light, emergency strip and storm lanterns light the cabins.

The cinema cut runs under the basalt stacks and [coast light](showcase/beacon/headland.blood). The playable cut crosses an ironworks under a [suspended ore road](showcase/beacon/viaduct.blood). A silver print records the toothed skyline, arc lamps and [raked funnels](showcase/beacon/foundry.blood). Both use the same measured tow positions and hook event. [Material coordinates](showcase/beacon/fitting.blood) follow each hull, socket and line strand through the swell.

## Check sunlight through a flat interface

The same command checks full aeration from both sides of the water. Read `foam_shadow` for the residual direct light under the patch and `foam_radiance` for the maximum error in the lit surface response. Both quantities are errors in linear light.

After [building and auditing the film shader](../../docs/rainlight.md), run the camera against a small grey receiver on an authorized DXR device. Pass the shader directory and the adapter index.

```text
floki sun-check . --enable-hardware 0
```

With a dark sky and the light sources off, an emissive ceiling illuminates a grey receiver. Its red, green and blue values must be 0.5, 0.25 and 0.125. A black sheet must remove that response. The `mesh_radiance` field reports the largest error across both controls.

The [check](solar/check.blood) compares all 64 linear pixels in each control. Light travels through ten centimetres of tinted liquid at normal incidence. The expected red, green and blue ratios are 0.24, 0.48 and 0.96. A focused footprint triples the ratios. An opaque blocker above the water must still cast a shadow. Changing solar gain must leave illumination from the local source unchanged.

The report gives the largest absolute ratio error per control. Each must be at most 0.00002. The test rejects a dark reference and a change of adapter. It checks visibility and optical loss separately from the solver that produces the footprint.

For `interface_rgb`, a [glass plane between two emitters](solar/interface.blood) reflects red and transmits green. The return near normal incidence should be all green for matched media and four percent red for an index of 1.5. From below the plane, total internal reflection should show the green floor. Both emitters supply the same blue radiance. Check that the maximum channel error stays within 0.00002.

For `conductor_gloss`, the same [control module](solar/interface.blood) places a unit-reflectance rough conductor (`roughness = 0.295`) under a uniform white emitting ceiling, both directly visible and behind a matched crystal plane. Directly visible, the eight stratified Sobol glossy branches and the diffuse patina complement must return unit radiance; behind the crystal, where the hemisphere probe stops at the liquid boundary, the eight reflected branches alone must return `1 - 0.75 * roughness^2`, both within 0.00002.

The [whitewater control](solar/whitewater.blood) holds foam coverage at one, moves the air cells by 7 mm along X and 3 mm back along Z, and repeats the first exposure. The report gives the minimum and maximum green response, the mean absolute change under drift and the largest green replay error. The green response must span more than 0.01 and drift by more than 0.001 on average. All channels must replay exactly.

For `mineral_reflection`, the [camera control](solar/check.blood) places black stone under a uniform emitting ceiling. A dry patch should return black. Covering the surface with water should reflect the normal-incidence fraction for an index of 1.333. The middle sample uses 512 of 1,023 levels. The report records the maximum absolute channel error across all three exposures, with the same limit.

The `finishes` section compares the mean linear response of dry enamel against contact water, wet weather, scorch, ink and soil. Two more controls isolate the softening of a shared edge and cavity grime. The latter changes only the dust parameter on the same occluded geometry. Resetting the contacts and the weather must reproduce the dry result exactly.

## Take off and meet the patrol boat

The [trainer](proof/convoy.blood) accelerates on four wheels. Its gear transfers road impulses into the aircraft. Pull up at tick 221 and ease at tick 372. Hold the starboard aileron for 132 ticks at tick 504 or delay the turn until tick 792. At the first abeam crossing, the aircraft must be airborne and unstalled, at least 6 m high, within 4 m horizontally and within 12.5 m of the vessel. Seed 4197 reaches the corridor at tick 1,165. The late turn misses it.

Each [scene](proof/convoy_scene.blood) records the flight controls, wheel loads, camera and the displaced sea under the moving hull and propeller. Restore the ground roll, climb and approach from ticks 160, 480 and 960 to check each remaining input sequence against the full take.

## Follow a tow release with two cameras

[The last signal](proof/beacon.blood) follows two vessels and a six-element tow line for 18 seconds at 30 fps. A checkpoint at tick 1,920 precedes the choice to release the hook or hold the tow. A release at tick 2,160 powers the beacon and cuts from 26 mm to 32 mm at frame 270, stereo pair 432,000. The [timing tests](proof/beacon_tests.blood) reject a cut one frame late and a cue shifted by one stereo pair. The take records lens and cue positions for rendering and audio playback.

## Check contact after the release

The [hawser solver](proof/beacon_contact.blood) sweeps the tension spans, fitted braid and free eye against both moving vessels at 240 Hz. Contact transfers linear and angular impulse. The [clearance tests](proof/beacon_contact_tests.blood) cover each tick and all four shutter samples of every frame on the release and hold routes.

## Reproduce a five-second film study

The [camera](film/camera.blood) checks each readback against [the strip's total dispatch groups](../gpu/film/host/camera.blood). Each tile rounds up separately, including when a strip has an odd width. The absolute pixel indices still cover the requested rows exactly once.

A receipt reports both display and simulation seconds. Patina slows its action at impact. Use the display time for the audio edit.

Choose `spindrift`, `cinder` or `patina`. The [shot guide](../../docs/film-studies.md) covers the camera, finish catalog, recording manifests and event times. Run the plan first to list the expected inputs. Rendering requires an explicit DXR device. Planning and sound work offline.

```text
floki study shaders [SHADER_DIR]
floki study print-check SHADER_DIR --enable-hardware INDEX
floki study NAME plan [WIDTH SAMPLES]
floki study NAME sound RECORDINGS NEW_DIRECTORY
floki study NAME render SHADER_DIR NEW_DIRECTORY FRAME WIDTH SAMPLES --enable-hardware INDEX [--catalog FILE]
floki study patina catalog
floki study NAME verify SHADER_DIR FRAME_DIR --receipt-sha256 SHA256
floki study NAME sequence SHADER_DIR FRAMES RECORDINGS PINS --pins-sha256 SHA256
floki study NAME export SHADER_DIR FRAMES RECORDINGS PINS --pins-sha256 SHA256 OUT_DIR --manifest-sha256 SHA256 --enable-hardware INDEX
```

Use `plan` alone for the recording manifest. Add a width and sample count for the [shutter schedule](study/schedule.blood). Each entry in `strata` gives the number of scene evaluations for that display frame. The total camera ray count stays fixed when the schedule assigns more times to a moving droplet.

Use [`study shaders`](study/display.blood) without a path to get the four display compiler recipes. Pass a directory to check their files offline. [`print-check`](study/print_check.blood) runs two light patterns and one replay through the selected GPU. A missing or mismatched module stops the study before exposure.

The [capture loop](film/capture.blood) uses one DXR pipeline for all the exposure times in a frame. It checks each incoming sample interval against the schedule, accumulates the returned colour and moments in order, and records the lens and simulation time for that interval. A failed exposure stops the frame before the application creates the output directory.

Only Patina accepts `--catalog`. Give the frame and mix separate new directories. Compare pixel digests with identical adapter, shader, shutter and material settings.

The [frame verifier](study/verify.blood) checks the camera and four display programs against the supplied optics directory. It requires a complete, opaque RGBA8 image and a nonzero adapter identity. It derives the stereo interval from the display clock, including when Patina slows its simulation.

Use [`sequence`](study/sequence.blood) for the [complete take](../../docs/film-studies.md#verify-the-complete-take). It verifies all 150 pictures in order and mixes the recorded takes again. Supply the pin file and its trusted SHA-256 separately. The command writes one JSON record to standard output, opens no device and creates no files.

Use [`export`](study/export.blood) on Windows x64 after approving the offline manifest. It re-verifies the pinned sequence, encodes the converted BT.709 images to H.264 and HEVC on the matching NVIDIA adapter via [`study_encode`](study/encode.blood), muxes both elementary streams with the exact unquantized 48 kHz CC0 stereo PCM master, and writes `h264.mov`, `hevc.mov`, and `receipt.json` atomically through [`study_delivery`](study/delivery.blood).

## Expose Rainlight on Windows

Use [the Rainlight guide](../../docs/rainlight.md) to prepare the reviewed DXIL program, select a frame and check the stereo timeline. Both outputs require a new directory. `sound` reads the [fifteen pinned recordings](../../docs/rainlight-credits.md) on the CPU and writes three stems, a stereo master and a receipt. `render` requires an explicit hardware request.

```text
floki shader-plan film dxil
floki shader-audit film dxil SHADER_DIR
floki rainlight render SHADER_DIR NEW_DIRECTORY FRAME WIDTH SAMPLES --enable-hardware INDEX
floki rainlight sound RECORDINGS NEW_DIRECTORY
```

The render receipt includes the measured `sample` and PNG `write` span plus each exposure's `sampling` record. The application clock includes simulation, device work, readback, resolve and print. It excludes process startup and PNG storage.

Use the [offline ABBA reader](dispatch/abba.blood) with [independent Rainlight references and collected logs](../../docs/benchmark.md#rainlight-frame-comparison). The reader opens no device. An unreviewed trace prints a quarantined JSON report and exits 1. Keep the approved plan, trace pin, review and review file hash outside the run directory.

```text
floki abba plan APPROVAL.json IMAGES
floki abba trace PLAN.json LEGS --plan-sha256 SHA256
floki abba review PLAN.json LEGS REVIEW.json EVIDENCE.bin --plan-sha256 SHA256 --trace-sha256 SHA256 --review-sha256 SHA256
```

## Photograph a replay

The [trainer](showcase/play/convoy/trainer.blood) banks over a glacial reservoir under a moving cloud layer. The [cirque](showcase/play/core/alpine.blood) and [wooded shore](showcase/play/core/foothill.blood) share the world coordinates of the runway and the hull. The camera rises as the tracks converge. Its [blown hood](showcase/play/convoy/hood.blood) has separate air and glass interfaces. Two rows of [painted chevrons](showcase/play/convoy/service.blood) follow the curved wing skin ahead of the working ailerons.

The [delta](showcase/play/delta/scene.blood) keeps east to the right as the focus moves from the muster, across the channel and into the yard. The copper and blue bows identify the two fleets. Twelve [net lofts](showcase/play/delta/loft.blood) stand along the dry margins of the recorded routes. The [broken shore](showcase/play/core/shore.blood) extends below the tide.

The [aqueduct](showcase/play/vault/arcade.blood) places the player between a near fern bank and three ridges of firs. The camera tracks the recorded vault. [Lanterns](showcase/play/vault/lantern.blood) swing from the ironwork and light the walking plane through [drifting mist](showcase/play/vault/valley.blood).

The [spring ferry](showcase/play/warden/court.blood) uses the recorded deck, water and lifting gate in an inked sandstone basin. The [courier’s mantle](showcase/play/warden/mantle.blood) follows the spine through the dodge. The [gauntlet](showcase/play/warden/mask.blood) places the tip of its striking plate on the collision sphere. The [brake pin and semaphore](showcase/play/warden/winch.blood) follow the successful or missed contact through the same interval.

The first-person take supplies the eye, aim, latch, pursuer and flood height for a [motel at night](showcase/play/harbor/house.blood). The [flashlight](showcase/play/harbor/watch.blood) follows the sight line. A [curved CRT](showcase/play/harbor/motel/tv.blood) loses sync above the register. The amber pilot and brass lever follow the release, and the glazed sash rises to the height of the moving collision plane. The camera looks through the blinds and the next room to the [flooded street](showcase/play/harbor/motel/street.blood).

The [edit](showcase/story.blood) selects a lighting model and print response for each cut. The game reel moves through tape, ink, gouache, winter, daylight, engraving and a silver print. Both co-op views use the same print with separate exposure and development buffers. The physical experiments use individual responses for textile, press, water, tire, impact and spray. The continuous cinema reel uses natural lighting and emulsion. The [frame verifier](showcase/review.blood) derives the expected stock from the edit and checks the development record before replaying the shutter.

The [scene digest](showcase/scene.blood) covers the lighting model, lens, lamps, cloud layer, mesh, material coordinates, finishes and medium at each shutter sample. Keep the original plan pin when changing the lighting. Generate new pictures and receipts for the revised scene.

The [showcase command](showcase/command.blood) takes one of three edits. The input and the SHA-256 printed for it belong together.

| Edit | Input | Plan |
| --- | --- | --- |
| `cinema` | A `cinema` proof directory | Use the `plan.json` digest from `floki proof run cinema`. |
| `physics` | A new file containing six measured histories | `floki showcase physics plan loads.json` |
| `play` | The parent of seven proof directories named by genre | `floki showcase play plan routes` |

For `play`, record all seven genres with the same seed. The [edit reader](showcase/story.blood) replays both routes for each genre. It photographs 150 frames per chapter, including the two co-op views at the same instant and frames 195 through 344 of the rescue. Develop each player's half separately before joining the two 1,920 × 2,160 pictures row by row.

The [physical camera](showcase/physics/solver.blood) advances the solver at 240 Hz and checks every state against the [measured contacts](showcase/physics/contacts.blood). The [scene adapters](showcase/physics/adapters.blood) read the fender, swell, tire, cargo and spray from these trials. The first four chapters expose the odd ticks of each eight-tick frame. For the falling stone and spray a [high-speed shutter](showcase/physics/quarry/flash.blood) opens for 1/3840 s at the middle tick. Its four samples interpolate between adjacent verified positions. A release, landing, emission or retirement takes effect on its measured tick. Particle interpolation preserves slot identity across changes to the live count.

The [spray camera](showcase/physics/quarry/spray.blood) retreats inside the E03 jet. Every active slot becomes a water sphere with a five millimetre radius. The [catch bench](showcase/physics/quarry/spray_bed.blood) uses the solver’s collision plane. Aperture, focus and the true size of those spheres control passage between the two middle columns. Side diffusers and curved tubes in the [optical bay](showcase/physics/quarry/lab.blood) register in the reflected and refracted paths. Only moving droplets seed the unresolved mist. The camera accelerates as the jets reach their final rows, then shifts focus to the beads that settle on the plate. A [full trajectory check](showcase/physics/quarry/fan_tests.blood) measures pupil clearance, projected radius and blur at every exposure.

### Capture a physics preview

Use `showcase physics tile` to photograph a single chapter at 800 × 450. Each output keeps the source frame number, including the first frame. The camera steps by two source frames for each new exposure. A full chapter yields 60 distinct frames over four seconds at 15 fps. For a five-second slow-motion study, display the same exposures at 12 fps.

```sh
floki showcase physics plan loads.json
floki showcase physics tile loads.json --plan-sha256 PLAN optics frames 120 60 16 --enable-hardware 0
floki showcase physics check loads.json --plan-sha256 PLAN optics frames 120 --receipt-sha256 RECEIPT
```

Use the digest printed by `plan` and the receipt digest from the first output row. Choose an even starting frame, a positive count within one chapter, an existing output directory and 16 samples per pixel. The four shutter phases each cover the entire gate in one DXR submission. A version 4 receipt identifies a preview. The master conformer accepts only full-resolution negatives.

| First frame | Study |
| ---: | --- |
| 0 | C43. A sewn coupon opens under tension. |
| 120 | S01 variation. A lubricated rubber sample compresses between steel dies. |
| 240 | O08. A launch cuts across the swell. |
| 360 | V02. A steel witness shoe marks braking slip beside the tire. |
| 480 | R07. A loaded span loses its bonds. |
| 600 | E03. Jets scatter against the catch plate. |

The [sliding press](showcase/physics/press/tile.blood) uses the S01 mesh topology with a narrower specimen and a free base in the horizontal plane. The reduced incompressible elastic model couples axial compression to lateral expansion. The platen closes from a clear gap to 50 mm, holds and retracts. The specimen rings down under its own restoring force. Its receipt hashes the new stroke history. The original bonded S01 trial and its audit remain independent. The brake shoe and hot chips visualize slip without applying a second force to the wheel.

### Capture a rescue frame

Here is a single frame of the rescue. Replace `PLAN`, `RECEIPT`, `SOUND` and `MANIFEST` with the respective SHA-256 values. Use an existing frame directory, the five reviewed shader binaries and their sources and reflections in `optics`, and both directories of [credited recordings](../../docs/showcase/CREDITS.md). The last operand on each hardware command selects the DXGI adapter.

```sh
floki showcase cinema sound take --plan-sha256 PLAN tide field sound
floki showcase cinema capture take --plan-sha256 PLAN optics frames 270 1 32 --enable-hardware 0
floki showcase cinema check take --plan-sha256 PLAN optics frames 270 --receipt-sha256 RECEIPT
```

After the frame directory, [capture](showcase/capture.blood) expects the first frame, count and samples per pixel (16 or 32). Use disjoint ranges to resume. Each shutter phase submits four bands of 540 rows. Frame numbers, sample indices and lens coordinates stay global. Store the printed frame records outside `frames`. Every numbered directory must contain exactly `receipt.json` and `frame.rgba`. The [shutter check](showcase/review.blood) rebuilds the scene for each time, verifies the [scene digest](showcase/scene.blood), shader identities and transfer counts, and reads every opaque pixel.

With the complete sequence, [conform](showcase/master.blood) checks the picture, edit and exact stereo mix and prints the digest of a new manifest. [Export](showcase/export.blood) checks the inputs again before encoding on the same adapter. Preserve `master/h264.mov` with its stereo PCM and receipt.

```sh
floki showcase cinema conform take --plan-sha256 PLAN optics frames sound --sound-sha256 SOUND manifest.json
floki showcase cinema export manifest.json --manifest-sha256 MANIFEST frames sound master --enable-hardware 0
```

To publish a continuous [excerpt](showcase/delivery/excerpt.blood), capture only its original frame numbers in a fresh directory at 32 samples per pixel. Pass the same `--excerpt FIRST COUNT` on both commands. Use at least 20 frames and a multiple of ten to fit the loudness meter and closed encoder groups. Omitting the selector requires the entire film.

For example, frames 230 through 309 include the release at frame 270. Conform checks the original simulation ticks, all four exposures and the full recording manifest. It selects stereo pairs 368,000 through 495,999, applies a 10 ms taper at each end and measures the excerpt at -14 LUFS. The movie starts at zero while the manifest keeps the original frame and sample numbers.

```sh
floki showcase cinema conform take --plan-sha256 PLAN optics frames sound --sound-sha256 SOUND excerpt.json --excerpt 230 80
floki showcase cinema export excerpt.json --manifest-sha256 MANIFEST frames sound master --enable-hardware 0 --excerpt 230 80
```

## Photograph one continuous loop

Each [cycle](showcase/loop_program.blood) lasts 80 frames at 30 fps. Four shutter samples per picture follow a 240 Hz clock. Frame 79 leads straight into the next period. The last exposure precedes the first by the same interval as every other pair.

The shutter opens around the middle of each frame. It spans 5.625 degrees for fine ink outlines, 22.5 degrees for the press and 45 degrees for the night rescue. The ram and the rubber interpolate between the same two solver states. The tow uses velocities from the surrounding 240 Hz knots.

| Film | Input | Motion |
| --- | --- | --- |
| `harbor-loop` | `action-rpg` proof directory | The [courier](showcase/loop/harbor.blood) ducks on both passes of a suspended block. The drum makes one turn while the pennants and water follow the wind. |
| `press-loop` | `loads.json` from `showcase physics plan` | The [press](showcase/loop/press.blood) settles the S01 specimen through three strokes. The fourth stroke must return every vertex to the same position and velocity within 1 nm and 10 nm/s. |
| `signal-loop` | `cinema` proof directory | The [moored boats](showcase/loop/tow.blood) pull on six segments of rope. The [searchlight](showcase/loop/signal.blood) sweeps through a full turn while spray travels across the join. The plan binds the orbit and lens to the tow at each tick. |

Choose a film and use its input for both `plan` and `sound`. The plan binds the source and all 640 states. Use the printed digest for `PLAN` below. The [sound edit](showcase/sound/loops.blood) overlaps the ends of the recorded ambience for half a second and limits the mix with a full period of history and lookahead. Each master holds 128,000 stereo pairs at 48 kHz.

```sh
floki showcase harbor-loop plan action-rpg
floki showcase harbor-loop sound action-rpg --plan-sha256 PLAN tide field sound
floki showcase harbor-loop capture action-rpg --plan-sha256 PLAN optics frames 0 80 32 --enable-hardware 0
floki showcase harbor-loop conform action-rpg --plan-sha256 PLAN optics frames sound --sound-sha256 SOUND manifest.json
floki showcase harbor-loop export manifest.json --manifest-sha256 MANIFEST frames sound master --enable-hardware 0
```

Use the shader directory and empty frame directory described above. Substitute the digests printed by `sound` and `conform` for `SOUND` and `MANIFEST`. Capture can resume in disjoint ranges. All 80 frames must use 32 samples per pixel on the same adapter. The commands reject `--excerpt` for loops.

## Mix the recorded harbor cues

The [sound mixer](showcase/sound/mix.blood) places machinery, water, Foley and an [acoustic percussion score](showcase/sound/score.blood) on the same 48 kHz stereo clock. The score uses 31 attacks cut from recorded objects at their original speed and pitch. It falls silent around the hook and relay at frame 270, stereo pair 432,000. The [edit list](showcase/sound/edits.blood) uses the source offsets and takes in the [recording credits](../../docs/showcase/CREDITS.md). Keep the interleaved little-endian float32 master `mix.f32` for the movie and the 24-bit WAV stems and receipt for review. Check the level and listen to the finished video after encoding.

## Encode a Windows test pair

Run `.\floki.exe device-encode nvenc pair --enable-hardware 0` in a fresh process with a reserved NVIDIA adapter. Choose the DXGI index explicitly and a new output directory under an existing, trusted parent. A sibling lock coordinates simultaneous writers. The [diagnostic](device/encode.blood) writes two MOVs with different orientations, codecs, frame counters and stereo markers. It prints one JSON receipt after checking both stored movies. Compare the adapter LUID with the probe and follow the [independent decode checks](../../docs/nvenc.md#check-a-movie-pair).

Invalid arguments return 2 before device selection. A hardware, write or verification failure returns 1. Treat any partial directory as diagnostic data. Keep it separate from a fresh retry. Exit 0 still requires independent decoding before judging the result.

## Assemble a 4K showcase master

The [delivery path](showcase/delivery/deliver.blood) checks the [ordered frame list](showcase/delivery/input.blood), the adapter identity and the stereo PCM digest before encoding. The 18, 24 and 35 second cuts use 540, 720 and 1,050 frames at 3,840 × 2,160. Each frame accounts for 1,600 stereo pairs at 48 kHz. The [encoder](showcase/delivery/encode.blood) processes groups of ten frames and checks the H.264 packet order across groups. The [movie writer](showcase/delivery/movie.blood) rereads the QuickTime master and verifies the PCM bytes. Decode the distribution copy separately to check picture and sound together.

## Follow a dam break and rising plume

[E01 and E02](torture/continuum/trial.blood) advance for 1,200 ticks at 240 Hz. E01 releases a 384 kg column under gravity and records the first crossing of 1.2 m. E02 heats the lower boundary of a gas volume and tracks the first hot soot at 0.4 m. The [transport checks](torture/continuum/metrics.blood) account for particle mass and grid transfers separately from fuel, smoke and venting. Keep the [resident state](../continuum/effects/kernels.blood) at each step for exact comparisons.

## Inspect an Apple device

On an authorized arm64 Mac, run each check in a dedicated process on its main thread.

1. `floki device-probe metal --enable-hardware default` uses the system default device. The [Apple diagnostic](../../docs/apple-probe.md) performs a Metal transfer and a hardware H.264 sample encode with an independent input. Keep the exact decimal `metal.registry_id` from the JSON report. Use a reader that preserves unsigned 64-bit integers.
2. Run `floki device-query metal DIRECTORY --enable-hardware REGISTRY_ID` with that ID and the audited Metal files. The [query](ray/metal.blood) checks the selected registry ID, shader receipt, four calibration frames and 44 measurements. The ID is independent of the Windows adapter numbering.

A missing selector, an invalid request or unproven completion fails the diagnostic. Exit after the command. Do not retry in a process with unresolved asynchronous work. The CPU tests and generated Metal source do not demonstrate device execution.

The [shared VideoToolbox pair](../../docs/videotoolbox.md#send-one-gpu-frame-to-both-codecs) has a separate [hardware test](../gpu/apple/encode/surface_device_tests.blood). The [GPU manifest](../gpu/package.blood) grants `kCVMetalTextureUsage`, `usage` and `setTexture:atIndex:` to request, verify and bind the writable BGRA texture. The probe and ray query leave this path untested.

## Render on a supported device

The [production renderer](production.blood) keeps one session per backend and image size. Its [Windows parity test](production_tests.blood) exercises the same submission and readback path. On a reserved D3D12 device, set `BLOOD_NO_VERDICT_CACHE=1` and `FLOKI_RENDER_GPU=d3d12`, then run `blood --frozen test pkg/cli/production_tests.blood -k "native camera packets" --engine native --show-output`. The test compares both camera views, a close-up and simulated effects against the reference renderer. Add `FLOKI_RENDER_NATIVE=1` for full-size readback or `FLOKI_RENDER_FULL_PROOF=1` for full-size reference comparisons.

```sh
./floki render builtin:calibration-studio opening.png --part 0 --shot wide --time-ns 0
./floki storyboard builtin:calibration-studio cuts
./floki bench builtin:calibration-studio --aspect vertical --iterations 3
```

Choose `--backend d3d12` on Windows or `--backend metal` on macOS, the Pure Blood defaults. For `--backend vulkan` on Windows, point `FLOKI_VK_SHADER_DIR` to an audited `vk-frame` SPIR-V shader directory (see the [Vulkan backend guide](../gpu/vulkan/README.md)). Device selection fails explicitly on unsupported paths.

- `render` writes one PNG from part zero by default. `--time-ns` is measured from the start of the selected part. For a named shot the time must be inside its half-open interval. Omit the time to select the opening instant.
- `storyboard` exports both views at each cut. Use `--part` or `--aspect` to narrow the selection. The two built-in views are `imax` (3870 by 2700) and `vertical` (1080 by 1920).
- `bench` checks repeated readbacks of one prepared frame. The default is three iterations. The accepted range is 1 through 10,000. Each `submit_readback_ns` sample includes submission and completed readback. Setup, simulation, verification, image encoding and disk I/O are excluded.

The JSON [frame receipt](production.blood) includes `rgba_sha256` for the decoded pixels and `identity_sha256` for the scene, shot, time, extent and pixels together. Use the latter for a reviewed frame target. Benchmarks return the same fields without publishing a PNG.

## Exit codes and structured error fix hints

Successful one-shot reports use JSON and exit 0. The MCP daemon exchanges JSON-RPC messages for the life of a connection. Status 1 denotes invalid data, a failed check, unavailable hardware or an I/O failure. Status 2 denotes incorrect command syntax. See the [command parser](dispatch/entrypoint.blood) and [frame selection rules](jobs.blood) for exact arguments.

Structured JSON error responses include an additive, deterministic `"fix"` string with an actionable recovery step without changing existing field names:

- `floki verify` manifest/preflight failure objects (`{"passed":false,"manifest_error":...,"fix":...}`)
- `floki session` and MCP `tools/call` `SessionReply` rejections (optional top-level `"fix"` field, omitted when `ok` is `true`)
- MCP JSON-RPC 2.0 protocol errors (`error.data.fix`)
- `floki candidate-plan` / `floki audit-candidate` preflight failures (`"fix"` beside `"holds"`)
- `floki check-arch` architecture parity failures (`{"ok":false,"code":...,"message":...,"fix":...}`)
- `floki help <unknown> --json` errors (`"fix"` beside `"available"`)

## Check elastic recovery

[S01 through S59](torture/soft/trial.blood) run for 1,200 ticks at 240 Hz. Moving tools, bending forces, torque, paired contact and thin strata load tetrahedral meshes of up to 41,000 nodes. The [measurements](torture/soft/metrics.blood) include signed volume in m³, minimum deformation determinant, elastic plus kinetic energy in joules, peak displacement so far and current maximum distance from rest in millimetres. Each [state record](torture/soft/record.blood) stores one 32-byte little-endian row per node. Seven binary32 values give XYZ displacement in metres, normal impulse in N·s and XYZ velocity in metres per second. A `u32` tick closes the row.

Run `blood --frozen --read-only-store test --release --engine native pkg/cli/torture/soft/loads_tests.blood` after the frozen check to repeat the [full CPU sweep](torture/soft/loads_tests.blood). The tests check the state size at every tick and require one measured event per case. At tick 1,200 the farthest node must have recovered more than half of the largest displacement reached during the run.

Both [torture_soft_mesh.blood](torture/soft/mesh.blood) and [torture_soft_metrics.blood](torture/soft/metrics.blood) share `floki_math.Mat3` with `pkg/deformable` and `pkg/continuum`, and retiring the four legacy ceilings for `pkg/continuum` (`mpm_apic`, `pyro`, `shaders`) and `pkg/physics` (60 root files) decomposed those solvers into acyclic domain subfolders under the regular limits.

## Inspect an offline asset pack

Try `./floki provenance builtin` on the [three built-in Pure Blood calibration recipes](../../docs/provenance.md), or run `./floki provenance DIRECTORY` on an external offline asset pack to validate its ledger, file coverage, raw bytes and declared origins. Both inspections exit 1 with `review.missing` until a separate review pin is supplied. After review, use `./floki provenance builtin --reviewed-sha256 "$APPROVED_LEDGER_SHA256"` or `./floki provenance DIRECTORY --reviewed-sha256 "$APPROVED_LEDGER_SHA256"`. A passing result requires matching bytes, an accepted distribution decision and a matching pin for the entire ledger. Keep the approved pin independent of the directory being tested.

The [reader](provenance/files.blood) expects an immutable directory. It rejects links, ambiguous paths and changes observed during the walk. The [report](provenance/audit.blood) uses one-based asset positions and omits local paths. File integrity alone cannot establish redistribution rights.

## Check an internal package

Follow the [offline package guide](../../docs/candidate.md) to stage the executable, licenses, guides and lock (8 files total, while verifying the three built-in Pure Blood calibration recipes and `docs/provenance.md` directly in memory). Run `floki candidate-plan TREE REVISION STAGE --ledger-sha256 SHA256` for the deterministic inventory. Exit 0 means the CPU preflight passed. Check `status` and `holds` separately. Replay the independently pinned evidence with `floki audit-candidate TREE REVISION STAGE --ledger-sha256 SHA256 EVIDENCE REVIEW --reviewed-sha256 SHA256`. An audit on hold exits 1. Neither command authorizes publication.

For a Pure Blood tree, leave the retired adapter digests out of the review index and the two adapter comparison files out of `EVIDENCE`. The [candidate tests](candidate/evidence_tests.blood) check each exclusion independently. All four recorded device proofs remain required.

## Audit source types and package grants

The [source inventory](source_audit.blood) pins the GPU manifest, including the [Metal counter and event calls](../../docs/source-boundary.md#apple-host-calls). The inventory checks which calls a build may use. A timing report still needs samples from the target device.

Run `git ls-tree -r --full-tree HEAD > tree.txt` from the root, then `./floki audit-source tree.txt`. Use a UTF-8 listing. This checks a committed tree. It cannot see uncommitted changes or establish the authenticity of a supplied listing.

The report counts Blood files, checks 58 source pins and lists any remaining non-Blood sources. After retiring all twelve historical native adapter and shader files, a clean repository reports `only_blood_sources: true` with `native_source_files: []`. The [source policy](source_audit.blood) rejects any `.c`, `.m`, `.h`, `.hlsl`, `.metal` or `.slang` file and rejects unreviewed changes to the workspace, lock, all 49 workspace package manifests (including [`pkg/title/package.blood`](../title/package.blood), [`pkg/player/package.blood`](../player/package.blood), [`pkg/host/package.blood`](../host/package.blood), [`pkg/film/package.blood`](../film/package.blood), [`pkg/film_show/package.blood`](../film_show/package.blood), [`pkg/film_pass/package.blood`](../film_pass/package.blood), [`pkg/film_metal/package.blood`](../film_metal/package.blood), [`pkg/film_gpu/package.blood`](../film_gpu/package.blood), [`pkg/film_host/package.blood`](../film_host/package.blood), [`pkg/pass/package.blood`](../pass/package.blood), [`pkg/internal/mtl/package.blood`](../internal/mtl/package.blood), [`pkg/metal/package.blood`](../metal/package.blood), [`pkg/color/package.blood`](../color/package.blood), [`pkg/denoise/package.blood`](../denoise/package.blood), [`pkg/visibility/package.blood`](../visibility/package.blood), [`pkg/ink/package.blood`](../ink/package.blood), [`pkg/cloth_xpbd/package.blood`](../cloth_xpbd/package.blood), [`pkg/sim_core/package.blood`](../sim_core/package.blood), [`pkg/cache/package.blood`](../cache/package.blood), [`pkg/assets/package.blood`](../assets/package.blood), [`pkg/deformable/package.blood`](../deformable/package.blood), [`pkg/rigid/package.blood`](../rigid/package.blood), [`pkg/continuum/package.blood`](../continuum/package.blood), [`pkg/game/package.blood`](../game/package.blood), [`pkg/narrative/package.blood`](../narrative/package.blood), [`pkg/hud/package.blood`](../hud/package.blood), [`pkg/engine2d/package.blood`](../engine2d/package.blood), [`pkg/ai_nav/package.blood`](../ai_nav/package.blood), [`pkg/terrain/package.blood`](../terrain/package.blood), [`pkg/vehicle/package.blood`](../vehicle/package.blood), [`pkg/vfx/package.blood`](../vfx/package.blood), [`pkg/netcode/package.blood`](../netcode/package.blood), [`pkg/scripting/package.blood`](../scripting/package.blood), [`pkg/companion/package.blood`](../companion/package.blood), [`pkg/steam/package.blood`](../steam/package.blood), [`pkg/mobile_web/package.blood`](../mobile_web/package.blood), and [`pkg/xr/package.blood`](../xr/package.blood)) or licenses. The [standalone shader builder](../../scripts/compile_slang.blood) has its own mandatory blob pin because it runs external programs. The source audit also pins [the strict lint policy](../../blood-lint.json) (`allow: []`, `lexicon: true`, and explicit `affine` GPU/session/encoder/reader handle declarations). The [lock](../../package.lock) pins 23 dependencies. Only `verify` is test-only. The SBOM reports the `test_only` flag for each dependency. Review the content and update the policy whenever an authorized grant changes.

The [GPU manifest](../gpu/package.blood) names the Apple framework calls and Objective-C selectors used by the [Apple renderer](../gpu/apple/render/renderer.blood) (including `MTLDevice.name` and `NSString.UTF8String` for bounded adapter-name queries) and the [paired encoder](../../docs/videotoolbox.md). The capability-free [film pass manifest](../film_pass/package.blood) pins the official `gpu` cache dependency for [`RetainedPlateIndex`](../film_pass/retained.blood). Review the [native declarations](../gpu/apple/encode/abi.blood) alongside the manifest. A matching pin establishes source identity. It leaves SDK linkage and hardware encoding untested.

The [first shot](first_shot_tests.blood) in the root guide runs as a CPU test. It checks both camera clocks and the first sample of each contact against the same exposure.

The [three animated loops](../../docs/showcase.md#continuous-loops) each have an exact WebP path and Git blob pin. To replace one, inspect the decoded 4K master and the preview across frame 79 into frame 0, verify all 80 pictures and the endless repeat setting, then compare `git hash-object -- docs/assets/floki-signal.webp` with the corresponding entry in [the source inventory](source_audit.blood). Use the matching filename for each film. The audit rejects swapped pins and unknown paths. Apply the same review to all 60 frames of each [physics study](../../docs/showcase.md#physics-studies), including the start of the next trial.

The four [Helio previews](../../docs/helio.md), the three [film study stills](../../docs/film-studies.md) ([Spindrift](../../docs/assets/spindrift.png), [Cinder](../../docs/assets/cinder.png), and [Patina](../../docs/assets/patina.png)), and the [dark](../../docs/assets/floki-dark.svg) and [light](../../docs/assets/floki-light.svg) Floki wordmarks count as metadata. Each image has a separate path and Git blob pin. The audit rejects replacement bytes, swapped themes, and unrecognized images. It also recognizes the [canonical architecture reference](../../ARCHITECTURE.md), [code of conduct](../../CODE_OF_CONDUCT.md), [security policy](../../.github/SECURITY.md), and the [Floki agent skill](../../skills/floki/SKILL.md) at their published paths.

### Source standards

Run `./floki check-standards tree.txt` from the same clean checkout. The [source audit](source_audit.blood) validates the inventory before it reads the listed Blood files from disk. It reports the file and folder counts and a sorted list of size and structural findings. A public test declaration reports its line number in `observed`. Any finding produces a nonzero exit.

Each module gets up to 800 lines. Blank lines and ordinary comments count. Lines that start with `///` after spaces or tabs are documentation. Each folder gets up to 25 production modules. Package manifests and `*_tests.blood` files count toward the line limit only. Declare test helpers and fields `priv` so only the tests can use them. Permanent structural rules in [standards/audit.blood](standards/audit.blood) also reject stutter module filenames (`<folder>/<folder>.blood`, rule `stutter_module_name`), catch-all folder names (`util`, `utils`, `misc`, `helpers`, `helper`, `common`, rule `banned_folder_name`), `_v<digit>` versioned file stems or directory segments (rule `versioned_suffix`), and 3 or more non-test production files in one folder sharing an underscore prefix `<prefix>_*.blood` (rule `prefix_cluster`). Render-coupled scene `preflight` and `verify_evidence` orchestration lives in [verify/preflight.blood](verify/preflight.blood) and [verify/evidence_profile.blood](verify/evidence_profile.blood) so `pkg/verify` stays 100% free of `floki_render` and FFI grants.

To compare a change with its base, pass [the previous table](standards/limits.blood) as the second file. For example, use `git show origin/main:pkg/cli/standards/limits.blood > previous.blood` and `./floki check-standards tree.txt previous.blood`. Existing exceptions must equal their measured sizes. Lower an entry when its module or folder shrinks and remove it once it meets the regular limit. The comparison rejects new or higher ceilings. When moving a module, count both its old and new folders and check the new path against the regular limits. Extract shared record layouts when two solvers need the same data. The [tetrahedral packer](../deformable/tet/pack.blood) emits one element format and one corner order for both integration methods.

For example, the [cloth crossing audit](../deformable/ipc/crossings.blood) moved out of [the cloth solver](../deformable/ipc/cloth.blood). Separating [sweep tests for moving features](../deformable/contact/sweep.blood), [contact energy](../deformable/ipc/energy.blood) and [fracture](../deformable/ipc/fracture.blood) brought the solver below the regular 800-line limit. The audit and its [tests](../deformable/ipc/crossings_tests.blood) meet the same limit. The [XPBD oracle](../cloth_xpbd/cpu_oracle.blood) and [kernel headers](../cloth_xpbd/shaders.blood) also meet that limit after separating the [packed batch](../cloth_xpbd/packed.blood) and device kernels.

The six legacy ceilings for `pkg/assets` (`ktx2`, `meshlet`, `pcg`), `pkg/scripting` (`compiler`, `vm`), and `pkg/vfx` (`particles`) have been retired after decomposing those modules under the regular 800-line limit.

Similarly, `pkg/cinema` and `pkg/render` retired their folder ceilings (`pkg/cinema 30`, `pkg/render 136`) and oversized module ceilings (`framegraph.blood`, `visbuf.blood`) after separating study scenes into `studies/`, folding prefix clusters, and decomposing `framegraph/` and `visbuf/` under the regular limits.

Decomposing `pkg/math`, `pkg/ai_nav`, and `pkg/engine2d` into focused domain subfolders also retired all nine legacy module ceilings for those packages so every file sits under the 800-line standard limit.

The five legacy ceilings for `pkg/audio` (`dsp_hrtf_music`), `pkg/cache` (`fpak`, `ftake`), `pkg/game` (`controller`), and `pkg/hud` (`widgets`) have likewise been retired from [the ceilings table](standards/limits.blood) after decomposing those modules under the regular 800-line limit.

## Review a Windows v1 frame plan

The [reference port](dx/reference.blood) (`floki dx-frame reference ...`) and the [candidate](dx/candidate.blood) (`floki dx-frame ...`) both submit the pinned v1 records through the Pure Blood D3D12 renderer (`GpuSession` and `DxFrameRenderer` respectively). The historical C D3D12 adapter has been retired, and the workspace compiles zero C or Objective-C sources.

### Prepare both plans without a device

Use clean Windows x64 builds with Blood 0.0.30, the same standard library, SDK, locked packages and flags. Run each command from the repository root. Set `OUT` to an existing directory outside the checkout and `INDEX` to the intended DXGI ordinal. Use the same boot's independently observed adapter `LUID` in canonical decimal `HIGH:LOW` form. The high word is a signed 32-bit value and the low word is unsigned. Use a new directory for every plan and capture.

```sh
blood --frozen check
blood --frozen --read-only-store build floki_cli.main --dev -o "$OUT/floki.exe"
"$OUT/floki.exe" dx-frame reference plan "$OUT/ref-plan" default
"$OUT/floki.exe" dx-frame plan "$OUT/new-plan" "$INDEX" "$LUID"
```

Both commands record the [native input words](dx/inputs.blood) and print the SHA-256 of `plan.json`. The candidate also records the requested adapter index and LUID, the generated HLSL, compiler flags and three reflected DXBC programs. It checks the LUID against the adapter and the opened device before allocating the frame targets. The [cases](dx/cases.blood) construct the pinned Pure Blood `floki_graph.calibration_studio()` world in memory (verified against its canonical SHA-256), a 301 by 210 wide gate and a 153 by 272 portrait gate. Each gate covers an empty draw, all eleven default shapes submitted twice, an explicit scene, a lit scene read twice, glass with eight lights, the cut and an identical replay.

### Review before capture

1. Have an independent reviewer pin each commit, full source listing, compiler and SDK identities, build log and executable SHA-256. Confirm `only_blood_sources: true` on post-retirement Pure Blood checkouts (or verify the unchanged historical native sources when replaying a pre-retirement baseline). Keep each [adapter comparison plan](#compare-adapter-evidence) with its source listing.
2. Require byte-identical `inputs.json` files. Inspect both frame plans, the candidate shader bytes and the expected control flow. Each gate must reject a read before submission and a nine-byte read after each draw without a write. Expect eight submissions, eight tight RGBA8 reads with untouched tails, stable replays and a final candidate fence of 16. Agree on these observations and transport each approved plan digest separately.
3. Independently confirm the same physical adapter, LUID, driver and runtime. The reference chooses the supported NVIDIA adapter with the most dedicated memory. Its API exposes only a name and a memory size. Resolve any ambiguity before accepting a device match.

Only with a device reservation, use separate supervised processes in this order. The first digest printed by each capture must match its approved plan before the driver opens. Preserve process output, exit codes, diagnostics and the complete directories, including failed attempts. Stop on any failure. An ambiguous reference return leaves the session untouched until process exit, even if saving the failed buffer also fails. Files ending in `.failed-buffer` contain the full destination, including any guard bytes. Exclude these from successful image comparisons. A successful close publishes `capture.json` last and prints its SHA-256. Independently freeze the reference capture before running the candidate.

```sh
"$OUT/floki.exe" dx-frame reference capture "$OUT/ref" "$REF_PLAN" --enable-hardware default
"$OUT/floki.exe" dx-frame capture "$OUT/new" "$NEW_PLAN" --enable-hardware "$INDEX" "$LUID"
"$OUT/floki.exe" dx-frame compare "$OUT/ref" "$REF_CAPTURE" "$OUT/new" "$NEW_CAPTURE"
```

The [CPU comparison](dx/compare.blood) takes the independently recorded capture digests. It verifies the plan chain, expected inputs, adapter descriptions, program hashes, file order, sizes and completed serials. It reports every image difference, including alpha and replay failures, then exits nonzero on any mismatch. Keep every raw image and report. Never replace a failed pair with a retry. The hashes cannot prove who ran a command or which device ran it. This diagnostic covers part of the [D3D12 contract](../../docs/source-boundary.md). Video, full device parity, performance and release decisions remain separate.

### Review a Windows v1 video plan

Use the [video subcommand](dx/video/command.blood) for the eight-shot NVENC schedule (`views-start`, `views-next`, `views-key`, `single`, `pair-start`, `pair-short`, `pair-retry`, `pair-reopen`) across the 3870 by 2700 wide gate and 1080 by 1920 portrait gate. Generate and pin the plan offline before opening hardware, then audit the saved archive independently and decode the stored `.h264` and `.hevc` access units with an external software decoder.

```sh
"$OUT/floki.exe" dx-frame video plan "$OUT/video-plan" "$INDEX" "$LUID"
"$OUT/floki.exe" dx-frame video capture "$OUT/video-run" "$VIDEO_PLAN" --enable-hardware "$INDEX" "$LUID"
"$OUT/floki.exe" dx-frame video audit "$OUT/video-run" "$VIDEO_SHA256"
```

The [archive audit](dx/video/audit.blood) verifies the plan chain, compiled render and NV12 shaders, adapter LUID, per-slot clocks, short-buffer partial drain, IDR recovery, untouched guard bytes and Annex B payloads without opening a device.

## Check contact between folded panels

The [layer trials](torture/layer/trial.blood) cover C13 through C34 and C52 through C61. Keep CPU advances and device readback in separate runs. Use [the batch layout](torture/layer/device.blood) for up to 32 ticks at once and verify each row against [the observed strain and clearance](torture/layer/metrics.blood) before advancing.

Start the cuff at rest. Carry the last verified row into each new batch and let the measured reactions establish the first contact. The [continuity tests](torture/layer/trial_tests.blood) reject an injected speed, a preset contact time and a changed row between the solve and the recording.

## Compare adapter evidence

After retiring all twelve native files (`only_blood_sources: true`), `floki parity-plan` outputs an empty source and target list bound to the tree listing digest, and `floki audit-parity` refuses vacuous comparisons on empty plans. To audit a historical pre-retirement 12-source checkout, run `parity-plan` and `audit-parity` from that pre-retirement revision with `EVIDENCE` pointing outside the repository. The commands open regular files up to 4 MiB each and never load a device.

```sh
git ls-tree -r --full-tree HEAD > "$EVIDENCE/tree.txt"
./floki parity-plan "$EVIDENCE/tree.txt"
./floki audit-parity "$EVIDENCE/tree.txt" "$EVIDENCE/reference.json" "$EVIDENCE/candidate.json" --reviewed-sha256 "$REFERENCE_SHA256"
```

Record the plan digest printed by the first Floki command. Collect the [specified observations](../../docs/source-boundary.md#compare-a-replacement) under the same plan on each authorized device. Have an independent reviewer pin the exact bytes of the reference book and provide the digest as `REFERENCE_SHA256`. Keep that digest outside the candidate directory.

To check a single-host book against the same 107-case plan before all platforms are gathered, append `--backend vulkan`, `--backend d3d12` or `--backend metal`. A scoped check sets `complete_plan` to `false` and never substitutes for the full 107-case check across all three backends.

On success the [comparison](parity_check.blood) reports the plan and book digests, the number of cases matched, the scope, `complete_plan` and the remaining source count. A stale listing, an incomplete book or a reused trace fails the command. Neither command retires an adapter. Use [the tests](parity_tests.blood) for synthetic examples of the wire format.

## Validate the dependency graph

Run these commands from the workspace root after fetching the locked dependencies. Stop if the compiler exits with an error. Blood 0.0.30 can truncate the default report at 25 rows even when `skipped` is zero, so keep the explicit limit.

```sh
blood --frozen check
blood --frozen --read-only-store map --deps --limit 100000 --json > map.json
./floki check-dag map.json
./floki check-arch
```

Use `-` for standard input. The [Blood validator](dag.blood) checks [workspace membership and capability grants](dag_manifest.blood) against the full compiler map. The workspace has 50 packages, 40 with `caps: []`, and 227 direct dependency grants. `film_host` and `verify` declare file and terminal access. `runtime` (`pkg/runtime`) declares file, environment, and stdio access for the slim in-process standalone executable. The player depends on `floki_core` and `floki_title`. The validator rejects cycles and exercises 19 negative controls.

`floki check-arch [ROOT]` ([arch/audit.blood](arch/audit.blood)) parses the canonical `Package | Path | Layer | Caps | Deps` table in [ARCHITECTURE.md](../../ARCHITECTURE.md) and checks it with zero drift against `workspace.blood`, every `pkg/*/package.blood` capability declaration, and `dag_grants()` in [manifest/grants.blood](manifest/grants.blood) (shared with [dag.blood](dag.blood)). It enforces exact package bijection, Layer 0-4 empty-capability isolation, exact capability and workspace dependency set equality, and strict topological layer order with zero upward layer dependencies. On success it exits 0 with a JSON report (`ok`, `packages`, `pure_caps_empty`, `host_packages`, `grants`, `layers`, `layer_counts`). On drift it exits 1 with a structured JSON error (`ok: false`, `code`, `message`, and a deterministic `fix` hint). Invalid arguments exit 2.

## Build the Vulkan frame shader

Use `floki shader-plan vk-frame spirv` for the self-contained ABI 1 source and the pinned argument order. Run `floki shader-audit vk-frame spirv DIRECTORY` on all three original files. The [Vulkan frame guide](../../docs/vulkan-frame.md#build-and-inspect-the-shader) gives the compiler identities and explains the two dispatches. Both commands are offline.

Use `floki vk-frame inputs PROFILE FILE` to materialize the [calibration arguments](../../docs/vulkan-frame.md#reproduce-the-calibration-inputs). Use `floki vk-frame decode PROFILE FILE RAW_DIR OUT_DIR` to check previously captured RGBA8 offline. For a [device calibration](../../docs/vulkan-frame.md#run-a-device-calibration), `render` reserves a batch up front and `stream` measures growth on one renderer. Both require explicit hardware selection, a reserved Windows x64 adapter and a dedicated process.

Use `floki vk-frame compare REF_DIR REF_SHA256 NEW_DIR NEW_SHA256` for two [pinned decode directories](../../docs/vulkan-frame.md#compare-two-saved-captures-offline). The command checks every pixel, centre record and repeated input offline. A bridge capture without centre records requires `--rgba-only`.

## Keep guides aligned with code

The [Linux workflow](../../.github/workflows/ci.yml) runs all three audit commands against the head commit. Its dependency check uses the Blood implementation directly.

Pass a UTF-8 path list from `git diff --name-only --no-renames BASE HEAD` to `./floki check-docs CHANGED.txt`. Replace `BASE` with the base commit. CLI and Vulkan changes require their respective guides. Other packages require their own README or the root guide. Changes to examples, workspace configuration and audit tools require the root guide. This checks coverage and basic formatting. Reviewers verify factual accuracy, including changes to behavior, examples and supported platforms.

## CLI package layout

Production modules under `pkg/cli/` are organized into acyclic domain subfolders so every directory holds at most 25 non-test `.blood` modules and the legacy `pkg/cli 390` ceiling is retired from [limits.blood](standards/limits.blood):

- [dispatch/entrypoint.blood](dispatch/entrypoint.blood) replaces `cli.blood` and hosts `pub fn main()`, command dispatch, and top-level shader routing ([dispatch/shader.blood](dispatch/shader.blood), [dispatch/abba.blood](dispatch/abba.blood)).
- Shared CLI output, usage, hints, export, inspection, and mux helpers live in [io/](io/output.blood) alongside leaf domain folders ([device/](device/probe.blood), [shader/](shader/records.blood), [ray/](ray/command.blood), [direct/](direct/command.blood), [vk/](vk/frame/command.blood), [dx/](dx/candidate.blood), [provenance/](provenance/audit.blood), [planner/](planner/core.blood), [shard/](shard/core.blood), [station/](station/core.blood), [helio/](helio/demo.blood), [studio/](studio/bridge.blood), [solar/](solar/check.blood)).
- Session, preview, and MCP transport form a one-way stack ([session/](session/core.blood) <- [preview/](preview/agent.blood) <- [mcp/](mcp/protocol.blood)), and [candidate/](candidate/command.blood), [rainlight/](rainlight/command.blood), [study/](study/command.blood), and [proof/](proof/command.blood) sit cleanly above the root audit and camera files.
- Physics torture suites live under [torture/](torture/command.blood) (`cloth/`, `continuum/`, `drape/`, `fracture/`, `impact/`, `islands/`, `layer/`, `ocean/`, `pile/`, `soft/`, `tear/`, `vehicle/`), and showcase scenes live under [showcase/](showcase/command.blood) (`phase/`, `physics/`, `play/`, `beacon/`, `loop/`, `sound/`, `delivery/`).
- Station, Helio, bake, candidate, and harbor proof commands consume unversioned contracts (`floki_render.RenderScene`, `floki_core.FrameRecord`, and `floki_game.GameSave` via `GameSession.save` and `GameSession.restore`).

## Cross-OS interactive game window and Pause Menu bridge

- `game_view_supported` and `game_view_supported_os` ([game/view.blood](game/view.blood)) enable interactive `--window`, `--readback`, `--audio-preview`, and `--probe-av` across Windows (D3D12 `DxWorldPresenter`), macOS (Metal 3 `AppleWorldPresenter`), and Linux (Vulkan 1.4 `VkWorldPresenter`) with unified cross-OS `DesktopAudio`.
- [game/window.blood](game/window.blood) derives the OS window title directly from `TitleSpec` (`spec.title` or `spec.id`, passed via [game/stream.blood](game/stream.blood)) instead of a hardcoded title and removes the hardcoded `Esc` hard-kill exit.
- [game/presentation/desktop_ui_bridge.blood](game/presentation/desktop_ui_bridge.blood) implements `DesktopUiBridge`, translating `DesktopEvent` and `DesktopPad` into `floki_hud.UiInputState` with zero steady-state heap allocations and driving `floki_hud.StandardGameMenus`: pressing `Esc` toggles the Pause Menu while unlocking the cursor to `.Visible` and re-locking to `.LockedConfined` on `MenuAction.ResumeGame`, `Alt+Enter` toggles `.Windowed` and `.Borderless` fullscreen, Pause -> Settings -> Audio pushes live `AudioCommand.SetBusGain` updates into `floki_audio.RealtimeAudioMixer`, and only explicit `MenuAction.QuitToDesktop` or OS window close (`input.closed`) exits the loop.
- [source_audit.blood](source_audit.blood) pins the updated [pkg/gpu/package.blood](../gpu/package.blood) manifest admitting POSIX `dlopen`, `dlsym`, `dlclose`, and `dlerror` (plus `dl` on Linux) and macOS `AppKit`/`QuartzCore` frameworks plus exact `NSWindow`, `CAMetalLayer`, `NSEvent`, CoreGraphics cursor, and Metal 3.1 hardware graphics / TBDR memoryless render-pass symbols.

## One-command authoring asset importer

`floki game import` and `floki game cook` ([game/import_cmd.blood](game/import_cmd.blood), [game/cook.blood](game/cook.blood), [game/importer/](game/importer/pipeline.blood)) accept authoring source assets alongside canonical pre-cooked inputs while preserving existing canonical manifest/ledger/receipt behavior when only canonical inputs and default flags are supplied:

```sh
floki game import SRC_DIR OUT_DIR --license MIT [--bc-route auto|bc7|bc5|bc3|astc4x4|astc6x6] [--audio-codec qoa|wav] [--lod-levels 1..4] [--font-range ascii|latin1]
floki game cook SRC_DIR OUT_DIR [--license SPDX-EXPR] [--bc-route auto|bc7|bc5|bc3|astc4x4|astc6x6] [--audio-codec qoa|wav] [--lod-levels 1..4] [--font-range ascii|latin1]
```

- **`.glb` ([game/importer/glb.blood](game/importer/glb.blood)):** decodes glTF 2.0 via `floki_interop.GlbCodec`, runs MikkTSpace, Tom Forsyth cache/overdraw/fetch optimization, Garland-Heckbert QEM `LOD0..LOD3`, and tight 64/124 meshlet clustering to emit `.fmesh`, exports skeletal clips to smallest-3 `.fanim` verified via `floki_rig.decode_fanim`/`encode_fanim`, and cooks embedded PBR textures to Kaiser mipmapped multi-mode BC7/BC5/ASTC `.ktx2` with Toksvig roughness variance baking for paired normal + ORM maps. Empty JSON-only GLB stubs without meshes, images, or animations continue to fail closed with `source.unknown`.
- **`.wav`, `.ttf`/`.otf`, `.png`, `.exr` ([game/importer/media.blood](game/importer/media.blood)):** encodes 48 kHz `.wav` into verified `.qoa` (`--audio-codec qoa`, default in authoring mode) or canonical lossless `.wav` (`--audio-codec wav`); cooks `.ttf`/`.otf` into MTSDF `.ffont` (`--font-range ascii|latin1`); and cooks `.png`/`.exr` into sRGB-correct Kaiser mipmapped BC7, BC5, BC3, ASTC 4x4, or ASTC 6x6 `.ktx2`.
- **Verified output bundle and Blood constants module ([game/importer/manifest.blood](game/importer/manifest.blood)):** packs all cooked artifacts into `OUT_DIR/assets.fpak` with full `FpakIndex` readback SHA-256 verification, writes `OUT_DIR/import.receipt`, and generates a Pure Blood constants module `OUT_DIR/assets_manifest.blood` (`namespace game_assets`) carrying path, SHA-256, and byte-size constants for every cooked asset. Run [game/importer/pipeline_tests.blood](game/importer/pipeline_tests.blood) with `blood --frozen test pkg/cli/game/importer --release --engine native`.

## Deterministic gameplay capture and Layer 5 netcode transport

- **`floki game capture` ([`game/capture/command.blood`](game/capture/command.blood), [`game/capture/pipeline.blood`](game/capture/pipeline.blood), [`game/capture/avc.blood`](game/capture/avc.blood), [`game/capture/clock.blood`](game/capture/clock.blood)):** Captures deterministic fast-start MP4 gameplay trailers and optional lossless RGBA8 PNG screenshots directly from a `FACT` recording file or a built Floki title directory:
  ```sh
  floki game capture TARGET [--fps 24|30|60|120] [--res WxH] [--ticks N] --out trailer.mp4 [--screenshot frame.png] [--screenshot-frame N] [--level ID] [--seed N] [--encoder auto|cpu-avc|nvenc|videotoolbox]
  ```
  Locks the virtual clock strictly to `1 / fps` (at 60 fps: exact 4 deterministic 240 Hz ticks and 800 stereo 48 kHz audio samples per frame, rejecting non-divisible rates). Encodes BT.709 limited-range frames via the self-contained Pure Blood ISO/IEC 14496-10 H.264/AVC Constrained Baseline Intra-IDR I_PCM encoder (`PureBloodAvcEncoder`, alongside `HardwareNvenc` and `HardwareVideoToolbox` route hooks) plus 48 kHz stereo AAC-LC, muxes a verified `+faststart` (`moov` before `mdat`) MP4 via `floki_interop`, and prints a JSON `CaptureReceipt` (`frames`, `ticks`, `audio_samples`, `dropped_frames`, `av_sync_drift_samples`, `faststart_ok`, `mp4_bytes`, `mp4_sha256`, optional screenshot metadata, and final `state_blake3`).
- **Layer 5 netcode transport adapters ([`game/net_transport/adapter.blood`](game/net_transport/adapter.blood), [`game/net_transport/udp.blood`](game/net_transport/udp.blood), [`game/net_transport/webrtc.blood`](game/net_transport/webrtc.blood), [`game/net_transport/steam_relay.blood`](game/net_transport/steam_relay.blood)):** Thin host transport layer connecting pure `floki_netcode` (`caps: []` untouched) rollback and lockstep packets (`RollbackSession`, `LockstepSession`, `NetPacketEnvelope`, `SequenceAckTracker`) to live non-blocking OS UDP sockets (`UdpNetTransport` over `std.sys.Net` with CRC32 + BLAKE3 MAC framing, loss/RTT/jitter tracking, and malformed-packet rejection), WebRTC DataChannel SCTP framing (`WebRtcChannelTransport` with RFC 8832 DCEP handshake and unordered unreliable PPID 53 DATA chunks), and SteamNetworkingSockets SDR relay envelopes (`SteamRelayTransport` composing with `floki_steam.SteamFlatSession`).
