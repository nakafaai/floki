# Render a compiled film scene on Metal

`floki_film_metal` renders a [compiled ink canvas](../ink/README.md) and matching [visibility scene](../visibility/README.md) on Apple Silicon Metal 3 through the typed [`floki_metal`](../metal/README.md) executor. Callers receive owned frames or write directly to caller-owned `ExternalTexture` NV12 planes without touching raw handles, callbacks, or `std.Unsafe`.

- **Capabilities (`package.blood`):** `caps: []`. Zero native symbols; forwards `allow_ffi: true` only to `floki_mtl` and `floki_metal` (`PassHost` expands both) with zero dependency on `floki_gpu`.
- **Canonical guides:** [ADR 0008](../../docs/adr/0008-film-runtime-show-boundary.md), [Metal ray queries](../../docs/metal-query.md), [Metal executor](../metal/README.md), [film host](../film_host/README.md), [film GPU](../film_gpu/README.md).

## Module map

| Module | Responsibility |
| --- | --- |
| [`frame.blood`](frame.blood) | Single-exposure `render`, linear `Take` lifecycle, tile scissor/clear/history recording |
| [`post.blood`](post.blood) | F5 post-scene compute (`Take.render_post`, plain-ink `Take.render_ink_post`, `PostPass`, `ExposureOptions`), F3 retained GPU plates (`plate_info`, `evict_plate`, `clear_plates`), and `Take.device()` for VideoToolbox NV12 targets |
| [`custom_plan.blood`](custom_plan.blood) | `CustomDispatchRequest` planning, comment- and preprocessor-aware MSL slot reflection (`scan_msl_kernel_slots`), explicit Metal `metal_slot` / `metal_params_slot` / `metal_params_words` bindings, 256-entry `InkVideoSignal` LUT (`t11`), `custom_request_to_post_pass`, `build_custom_sequence`, M3 Pro roofline accounting |
| [`live_device.blood`](live_device.blood), [`nv12_pass.blood`](nv12_pass.blood) | Linear `MetalInkRuntime` backing `FilmInkDeviceMetal`, `FilmRooflineDeviceMetal`, and `FilmPassDeviceMetal` (zero `std.Unsafe`), `submit_vis_scene`, `retain_visibility` multi-probe/strip readback (`readback_visibility_samples`, `clear_visibility`), built-in BT.709 NV12 pass, and Windows-parity command timing (`-65` on empty window) |
| [`operations.blood`](operations.blood), [`composite.blood`](composite.blood), [`filters.blood`](filters.blood) | Ink opcodes `0..=10`: patterns, masks, plates, blur, noise, displacement, shadow, contact shading |
| [`packet.blood`](packet.blood), [`readback.blood`](readback.blood) | Sample-grid validation (including [planar pattern receivers](../ink/README.md#light-a-repeating-pattern-across-a-planar-receiver)), `MetalFrame.samples(area)`, `visibility_counts(table)` |
| [`compile.blood`](compile.blood), [`radiance.blood`](radiance.blood), [`display.blood`](display.blood) | `MetalKernel.check` (`16x16` raster, `8x8` visibility), `Take.expose` per-stratum FP32 AP1 radiance, terminal display transform |

## Use a Git client

Pin all direct Floki dependencies to the same full Git commit (`https://github.com/nakafaai/floki.git`) with `caps: []` and the [executor's transitive grant](../metal/README.md#use-a-frozen-git-dependency): `floki_film_metal` and `floki_metal` (`allow_ffi: true`), plus `floki_pass`, `floki_ink`, `floki_visibility`, and optional `floki_film_pass` (for `CameraFeed`). Provide `floki_metal.PassHost` on the main thread with `floki_pass.MetalOptions { allow_hardware: true }`:

```blood
let probe = floki_visibility.Probe { x: 0, y: 0, width: 1, height: 1 }
provide { floki_metal.PassHost } {
    let frame = floki_film_metal.render(floki_pass.MetalOptions { allow_hardware: true }, scene, vis, true, probe)?
    let counts = frame.visibility_counts(vis.surfaces)?
    assert frame.samples(probe)?.slots.len() == 4 && counts.wrong_witness == 0
}
```

## Verify a standalone client

Generate and build the external [HD client](../../scripts/metal/main.blood) and [tests](../../scripts/metal/frame_tests.blood) outside the workspace via [`scripts/metal_client.blood`](../../scripts/metal_client.blood) (requires a published Git commit):

```sh
client="$(mktemp -d)/exposure"
blood --frozen run scripts/metal_client.blood --dev -- "$client" "$(git rev-parse HEAD)"
cd "$client"
blood pkg lock && blood pkg fetch && blood --frozen check
blood --frozen --read-only-store test --engine native --skip-tag hardware
blood --frozen --read-only-store build --dev -o exposure
```

The offline test expects `MetalError.Disabled`. On an authorized ray-tracing Apple Silicon Mac (see [ADR 0008](../../docs/adr/0008-film-runtime-show-boundary.md#implementation-status) for A/B/A HD expectations):

```sh
MTL_DEBUG_LAYER=1 ./exposure
MTL_DEBUG_LAYER=1 blood --frozen --read-only-store test --engine native --guard --tag hardware --show-output
```

## Takes, F3/F5 passes, and live layers

- **Linear `Take` ([`frame.blood`](frame.blood), [`take_tests.blood`](take_tests.blood)):** Open one `Take.new(options)?` per take with `defer take.close()` and consume each `MetalFrame` in the loop (`O(1)` output memory). Opens lazily, caches `<= 16` pipelines (`stats.compiled`, `reused`, `resident`, `peak_bytes`), supports inline ray query (`ray = true`) or compute visibility (`ray = false`), and returns RGBA8, 4-lane depth/slot maps, shadow/AO, and tagged witnesses (`<= 256 MiB`/buffer).
- **Physical exposures ([`radiance.blood`](radiance.blood), [`display.blood`](display.blood)):** `Take.expose` builds one non-indexed triangle AS per stratum, accumulates FP32 AP1 across strata, and applies the display view on the final dispatch (verified in [`../film_host/deliver/metal_host_tests.blood`](../film_host/deliver/metal_host_tests.blood)).
- **F3 plates and F5 compute ([`post.blood`](post.blood), [`post_tests.blood`](post_tests.blood)):** `Take.render_post` and plain-ink `Take.render_ink_post` (`Option<Vis3dScene>`) retain `OP_SAVE_PLATE` slots `< VISIBILITY_PLATE_BASE` in GPU-private memory (`retain_plates`), skip unused readbacks (`readback_visibility: false`, `readback_color: false`), and append F5 MSL steps onto resident `surfaces[0]`, retained plates, or caller-owned `ExternalTexture` NV12 planes.
- **Live `floki_film_pass` layers ([`custom_plan.blood`](custom_plan.blood), [`live_device.blood`](live_device.blood), [`live_device_tests.blood`](live_device_tests.blood)):** `MetalInkRuntime` backs `FilmInkDeviceMetal`, `FilmRooflineDeviceMetal`, and `FilmPassDeviceMetal` with zero `std.Unsafe`, 256-entry `InkVideoSignal` LUT on `[[buffer(11)]]` (`t11`, 0-LSB `Palette`/`Rec709` parity), `begin_timing`/`device_timing`, M3 Pro 150 GB/s `FrameRooflineReport`, and chained standalone F5 compute via cached `SequenceSession`. Encode/audio calls fail with `METAL_ERR_HOST_ENCODER_REQUIRED`/`METAL_ERR_HOST_AUDIO_REQUIRED`; zero-copy `420v` NV12 IOSurface VideoToolbox delivery lives in [`floki_film_host`](../film_host/README.md).
- **Kernel checks ([`compile.blood`](compile.blood)):** `MetalKernel.check` requires `floki_metal.Compiler` and `allow_hardware: true`.

## Render secondary cameras

Pass one [`CameraFeed`](../film_pass/README.md#render-a-mirror-or-camera-insert) per distinct camera slot after `probe` in `take.render` or `floki_film_metal.render`:

```blood
let feeds = [floki_film_pass.CameraFeed {
    slot: floki_ink.VISIBILITY_PLATE_BASE, source: move source, geometry: move geometry,
}]
let frame = take.render(scene, vis, true, probe, feeds)?
assert frame.samples(probe)?.table_digest == vis.surfaces.digest()
assert frame.feeds[0].samples.table_digest == feeds[0].geometry.surfaces.digest()
```

Only the receiver returns RGBA8; each `frame.feeds` entry carries source-coordinate samples when `probe` is non-empty, while saved producer plates stay GPU-resident. Supply fresh feeds on every exposure (including alpha/luminance mattes); missing, duplicate, extra, nested feeds, or receiver writes to camera slots fail with `Invalid { at: .Surface }`.

## Verification

```sh
blood --frozen test pkg/film_metal --engine native --skip-tag hardware
MTL_DEBUG_LAYER=1 blood --frozen test pkg/film_metal pkg/film_gpu/metal --engine native --guard --show-output
```

Run the second command only with authorized Apple Silicon access. See [receiver checks](../film_gpu/README.md#pattern-receiver-checks) and [multi-camera checks](../film_gpu/README.md#render-independent-frames).
