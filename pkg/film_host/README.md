# Floki film host runtime

`floki_film_host` is Floki's show-neutral, one-binary Pure Blood film runtime ([ADR 0008](../../docs/adr/0008-film-runtime-show-boundary.md)). A show workspace implements one capability-free `floki_film_show.FilmShow` layer ([`pkg/film_show`](../film_show/README.md), `caps: []`, zero FFI); [`floki film build`](../cli/film/sdk.blood) stages `floki_film_host` into a temporary SDK workspace and compiles one native binary owning offline lint/layout, Windows DXR and Apple Silicon Metal 3 capture, resident preview, verification, and hardware MOV/MP4 delivery.

- **Capabilities (`package.blood`):** `caps: [.Fs, .Stdio]` (`test_caps: [.Env]`), empty `ffi: .Some { value: Ffi { symbols: [] } }` forwarding `allow_ffi` to GPU/Metal edges. The staged root supplies `std.Unsafe`, `floki_gpu.GpuHost`, `show.Film`, and [`FilmDeviceLive`](deliver/device.blood); show code never receives device rights.

## Module map

| Domain | Key files | Responsibility |
| --- | --- | --- |
| Host / CLI | [`host.blood`](host.blood), [`layout.blood`](layout.blood), [`still.blood`](still.blood), [`render.blood`](render.blood), [`master.blood`](master.blood), [`verify.blood`](verify.blood), [`deliver/cli.blood`](deliver/cli.blood) | Backend tokens (`dxr`/`metal`/`nvenc`/`videotoolbox`), `--params`/`--dump-layout`, stills, `--render` + WAV + resume, `--verify --frames`, CLI (`0`/`1`/`2`) |
| Lint / refs | [`continuity.blood`](continuity.blood), [`programme.blood`](programme.blood), [`linear.blood`](linear.blood), [`reference.blood`](reference.blood), [`hair/reference.blood`](hair/reference.blood), [`volume/reference.blood`](volume/reference.blood), [`publication.blood`](publication.blood) | Continuity + BS.1770-4 `--lint`, raw `FilmPath` export, 4096-spp CPU references, verified staged promotion |
| Windows DXR / NVENC | [`painter.blood`](painter.blood), [`capture.blood`](capture.blood), [`deliver/device.blood`](deliver/device.blood), [`deliver/frames.blood`](deliver/frames.blood), [`deliver/direct.blood`](deliver/direct.blood), [`deliver/encode.blood`](deliver/encode.blood), [`deliver/movie.blood`](deliver/movie.blood), [`deliver/verify.blood`](deliver/verify.blood) | `Painter`, DXR optics, `FilmDeviceLive`, directory NVENC, zero-readback `deliver_direct_streaming`, MOV spool/verify, `--verify --deliver` |
| Apple Metal 3 / VT | [`metal_host.blood`](metal_host.blood), [`metal/scene.blood`](metal/scene.blood), [`metal/exr.blood`](metal/exr.blood), [`metal/receipt.blood`](metal/receipt.blood), [`metal/container.blood`](metal/container.blood), [`deliver/metal.blood`](deliver/metal.blood), [`deliver/metal_nv12.blood`](deliver/metal_nv12.blood), [`deliver/apple_ink.blood`](deliver/apple_ink.blood) | Metal 3 `Take` capture, ACEScg EXR, `.MetalPair` BGRA IOSurface direct delivery, zero-copy F3/F5 `420v` NV12 (`deliver_ink_nv12_metal`), `FilmInkDeviceAppleHost` (VideoToolbox + AudioToolbox), `.Nv12Upload` |
| Resident / pipeline | [`resident/bvh.blood`](resident/bvh.blood), [`resident/renderer.blood`](resident/renderer.blood), [`resident/session.blood`](resident/session.blood), [`resident/protocol.blood`](resident/protocol.blood), [`pipeline/dispatch.blood`](pipeline/dispatch.blood) | Warm `TakeSource` + retained `ResidentBvh`, atomic `--set`/scrub/`--watch`, `--serve` NDJSON/JSON-RPC 2.0, `.E34Pinned`/`.NextUnified` dispatch |

## Film binary CLI and cache

Invoke via `floki film <subcmd> DIR` ([CLI film guide](../cli/README.md#scaffold-check-and-build-a-blood-film-project)) or `out/film` directly (exit `0` ok, `1` findings/failure, `2` usage):

| Command | Mode | Behavior |
| --- | --- | --- |
| `--lint [--preset P] [--set K=V ...]` | Offline CPU | Four-frame continuity, overlay WCAG, BS.1770-4 audio ([details](#lint-before-rendering)) |
| `--params`, `--dump-layout [--frames FIRST COUNT]` | Offline CPU | Parameter digests (`samples`, `strata`, `seed`, `stock`, `denoise`, `view`, `preview_width`, `preview_samples`) and paged schema-2 plans (`<= 256`/page) |
| `--still`, `--stills`, `--preview`, `--crop`, `--pick` | `--enable-hardware INDEX` | PNGs + receipts (`--preview`/`--crop`/`--pick`/`--stills` DXR-only; Apple Silicon uses index `0`) |
| `--render [--out DIR] [--shot\|--reel\|--frames\|--shard] [--cache DIR] [--resume] [--optics DIR]` | `--enable-hardware INDEX` | Contiguous PNGs + receipts, `ledger.json`, atomic 24-bit 48 kHz `master.wav`, schema-2 cache pinning `params_sha256` and reel digests |
| `--verify --frames DIR`, `--verify --deliver DIR` | Offline CPU | Digests, receipts, PNG decode, clocks, `FilmShow.proof`, MOV sample tables/NAL headers, PCM alignment |
| `--deliver [--from DIR] --out NEW_DIR [--codec h264\|hevc\|both] [--gop N] [--qp N]` | `--enable-hardware INDEX` | Verified H.264/HEVC MOVs (BT.709 + 48 kHz float LPCM) via atomic rename; use [`floki film remux`](../cli/README.md#make-a-fast-start-mp4-from-an-approved-mov) for offline fast-start MP4 |
| `--serve [--watch PATH ...]`, `--watch PATH ...` | Offline CPU | Resident warm `TakeSource` over stdio NDJSON / JSON-RPC 2.0 (`status`, `set`, `scrub`, `render_preview`, `snapshot`, `restore`, `reload`, `poll_watch`, `shutdown`) |

## Lint before rendering

`--lint` resolves show, manifest, reels, scene cards, and overrides once offline: (1) checks lens and [authored subjects](../film_show/README.md#describe-motion-and-overlays) over a [four-frame continuity window](../verify/README.md#check-continuity-before-rendering) per shutter phase (resetting at cuts; `UntrackedMotion`, `ShutterStrobe`, `UntrackedSubjects`/`UntrackedOverlays`, WCAG overlays); (2) streams 48 kHz `FilmShow.audio` through BS.1770-4 (`[-24, -12]` LUFS, `<= -1` dBTP, `0` clips, no `< 400 ms` silence, no abrupt drops or `> 250 ms` spans `< -50` dBFS); (3) emits schema-2 `film_lint` JSON with up to 1,024 indexed issues and `fix` hints.

## Apple Silicon Metal and zero-copy NV12 delivery

All macOS hardware branches in [`metal_host.blood`](metal_host.blood), [`deliver/metal.blood`](deliver/metal.blood), and [`deliver/metal_nv12.blood`](deliver/metal_nv12.blood) guard behind `std.os.target() is .MacOs`, require `MetalHostOptions { allow_hardware: true }`, and never fall back to CPU:

- **Capture:** `metal_still_capture` and `metal_render_sequence` reuse one [`floki_film_metal.Take`](../film_metal/README.md) (`opens == 1`, `reused > 0`), writing PNG, verified ACEScg EXR ([`metal/exr.blood`](metal/exr.blood)), receipts, `master.wav`, and `ledger.json`.
- **Direct `.MetalPair` (`deliver_direct_metal`):** Streams private RGBA into a shared BGRA IOSurface for VideoToolbox H.264/HEVC (`quality = 1 - qp / 51`), pins per-access-unit digests ([`metal/receipt.blood`](metal/receipt.blood)), and optionally muxes verified fast-start AAC-LC MP4 ([`metal/container.blood`](metal/container.blood)).
- **Zero-copy ink + F5 NV12 (`deliver_ink_nv12_metal`, [`deliver/metal_nv12.blood`](deliver/metal_nv12.blood)):** Wires `Take.device()`, `encode_nv12_surface_pair`, `ExternalTexture`, and `Take.render_ink_post` (`readback_color: false`, `readback_visibility: false`) into `stage_track`, `publish_staged_delivery`, `metal_remux_mp4`, and AudioToolbox checks. Optional `MetalInkPrebake` persists GPU-private F3 plates while F5 compute writes `R8Unorm`/`Rg8Unorm` directly into VideoToolbox's pooled `420v` IOSurface (`cpu_pixel_copy_bytes == 0`, M3 Pro `FrameRooflineReport`).
- **Live Apple `FilmInkDevice` (`FilmInkDeviceAppleHost`, [`deliver/apple_ink.blood`](deliver/apple_ink.blood)):** Combines `floki_film_metal.MetalInkRuntime` with persistent single-stream `AppleNv12Stream` (`420v` IOSurface H.264/HEVC via `encode_scene_async`/`encode_resident_async`/`flush_async` with `0 B` CPU pixel copy) and macOS AudioToolbox PCM playback (`play_audio`) using zero new FFI symbols or grants.
- **Directory (`deliver_frames_metal`, `AppleVideoDevice`):** Reuses verified ledgers via `.Nv12Upload` (including `30000/1001`).

## Windows DXR, NVENC delivery, and resident preview

- **Directory NVENC (`deliver/frames.blood`, `encode.blood`, `movie.blood`):** Validates PNGs, ledger, receipts, `FilmShow.proof`, and byte-exact `master.wav` before `floki_gpu.encode_windows_from` (even `128..=4096`, `1..=1,000,000` frames, GOP `1..=10000`, QP `0..=51`, `1..=240` fps). Streams via [`MuxWriter`](../../docs/mux.md#stream-a-camera) (`<= 64 GiB`/MOV), replays against block pins, and atomically publishes `h264.mov`/`hevc.mov`, `ledger.json`, `manifest.json`, `receipt.json`, and schema-2 `delivery.json` (`verify_deliver_pinned`). DXR capture requires `--optics DIR` ([film-studies.md](../../docs/film-studies.md)).
- **Zero-readback direct NVENC ([`deliver/direct.blood`](deliver/direct.blood)):** `deliver_direct` and `deliver_direct_streaming` (`DirectZeroReadback`) render real `FilmShow.exposure` frames in VRAM (`directRenderFilmScene` -> `directNv12Convert` -> [`../gpu/nvenc/direct/surface.blood`](../gpu/nvenc/direct/surface.blood)), streaming Annex B into MOV spools (`O(ring_depth)` RAM, zero `.png` files, `source_pixel_sha256`, per-codec `DirectStreamDigest`, `FilmShow.proof` gating).
- **Resident preview and pipeline ([`resident/session.blood`](resident/session.blood), [`pipeline/dispatch.blood`](pipeline/dispatch.blood)):** Warm `TakeSource` + retained `ResidentBvh` keep `bvh_rebuilds == 0` on uniform edits, refit on pose edits, trace DOF/lights/ASC-CDL/stock in [`renderer.blood`](resident/renderer.blood), and serve atomic `--set`/scrub/snapshot/`--watch` over NDJSON/JSON-RPC 2.0. `pipeline.submit` routes `.E34Pinned` or `.NextUnified` (`openpbr_turquin`) with rollback-safe lifecycle.

## Export a raw linear candidate

Use [`export_linear_candidate`](linear.blood) (`std.sys.Fs` only) after [`film_path_windows`](../gpu/film_path/dxr_frame.blood), keeping `report.receipt.digest()` on a trusted channel:

```blood
let plan = floki_gpu.film_path_plan(request, scene)?
let report = floki_gpu.film_path_windows(request, scene, reflection, module)?
floki_film_host.export_linear_candidate(directory, plan, report, report.receipt.digest())?
```

Checks [plan/stratum/AOV consistency](../gpu/film_path/receipt.blood), stages `beauty.f32`, `moments.f32`, and `receipt.json`, verifies closed files in `<= 64 KiB` blocks ([`publication.blood`](publication.blood)), and promotes atomically for [`linear-compare`](../cli/README.md#compare-a-linear-film-frame).

## Publish a coated glass CPU reference

Inspect `floki_render.transport.CoatedGlass.new(.Dxr)?` ([`../render/transport/glass.blood`](../render/transport/glass.blood)), retain `glass.inputs().digest()`, and call `export_glass_reference(directory, reviewed_inputs_sha256)?` ([`reference.blood`](reference.blood)): 4096 spp at 1920x1080 (frame 12, tick 96, seed 1101, 24,883,200 B `reference.f32` + schema-2 `.CoatedGlass` `reference.json`) for `linear-compare coated-glass`.

## Publish a skin and wax comparison

Pass reviewed `SkinWaxInputs.digest()` to [`export_skin_wax_reference`](reference.blood) for the 4096-spp CPU reference, and run [`capture_skin_wax`](skin_wax_capture.blood) on an authorized device per [docs/skin-wax.md](../../docs/skin-wax.md).

## Publish a macro hair CPU reference

Inspect `floki_render.transport.MacroHair.new(.Dxr)?` ([`../render/README.md`](../render/README.md#inspect-macro-hair-on-the-cpu)) and call `export_hair_reference(directory, reviewed_inputs_sha256)?` ([`hair/reference.blood`](hair/reference.blood)): 4096 spp at 1920x1080 (frame 12, tick 96, seed 1103, `.MacroHair`) for `linear-compare macro-hair`.

## Publish a simulation volume CPU reference

Inspect [`../render/transport/sim_volume.blood`](../render/transport/sim_volume.blood) and call `export_volume_reference(directory, reviewed_inputs_sha256)?` ([`volume/reference.blood`](volume/reference.blood)): 4096 spp at 1920x1080 (frame 12, tick 96, seed 1104) for `linear-compare simulation-volume`.

## Publish a CPU calibration reference

For a static coplanar emissive chart (`<= 4096` triangles, black environment, no directional lights; [`../render/transport/chart.blood`](../render/transport/chart.blood)): pin `linear_chart_inputs(kind, request, scene)?.digest()`, run `export_linear_reference(directory, kind, request, scene, inputs_sha256)?` (frame 12, tick 96, 1920x1080, 4096 spp, 6 bounces, schema-2 `Calibration`), and run `linear-compare calibration` with `--inputs-sha256`, `--reference-sha256`, and `--receipt-sha256`.

## Verification

```sh
blood --frozen check
blood --frozen --read-only-store test pkg/film_show pkg/film_host/host_tests.blood pkg/film_host/master_tests.blood pkg/film_host/linear_tests.blood pkg/film_host/reference_tests.blood pkg/film_host/hair/reference_tests.blood pkg/film_host/volume/reference_tests.blood pkg/film_host/resident pkg/film_host/pipeline/dispatch_tests.blood --engine native --skip-tag hardware
blood --frozen --read-only-store test pkg/film_host/deliver/cli_tests.blood pkg/film_host/deliver/lint_gate_tests.blood pkg/film_host/deliver/direct_tests.blood pkg/film_host/deliver/metal_host_tests.blood pkg/film_host/deliver/metal_nv12_tests.blood pkg/film_host/deliver/encode_tests.blood pkg/film_host/deliver/master_delivery_tests.blood pkg/film_host/deliver/verify_tests.blood pkg/film_host/deliver/publication_tests.blood pkg/film_host/deliver/movie_tests.blood --engine native --skip-tag hardware
```

Hardware proofs (authorized devices only):

```sh
MTL_DEBUG_LAYER=1 blood --frozen --read-only-store test pkg/film_host/deliver/metal_host_tests.blood pkg/film_host/deliver/metal_nv12_tests.blood --engine native --tag hardware --show-output
blood --frozen --read-only-store test --release --engine native pkg/film_host/deliver/device_tests.blood pkg/film_host/deliver/direct_hardware_tests.blood --tag hardware
```
