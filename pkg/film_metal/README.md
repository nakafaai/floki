# Render a compiled film scene on Metal

`floki_film_metal` renders a [compiled ink canvas](../ink/README.md) and matching [visibility scene](../visibility/README.md) on Apple silicon Metal 3 through the [`floki_metal`](../metal/README.md) executor. Applications receive owned frame data without touching platform handles, callbacks, or raw memory.

- **Capabilities (`package.blood`):** `caps: []`. Declares no native symbols; forwards `allow_ffi: true` only to `floki_mtl` and `floki_metal` (`PassHost` expands to services from both).
- **Dependencies:** `floki_pass`, `floki_mtl (allow_ffi: true)`, `floki_metal (allow_ffi: true)`, `floki_film_pass`, `floki_ink`, `floki_visibility`.
- **Canonical guides:** [ADR 0008](../../docs/adr/0008-film-runtime-show-boundary.md), [Metal inline ray queries](../../docs/metal-query.md), [Metal executor](../metal/README.md), [film GPU checks](../film_gpu/README.md).

## Module map

| Module | Purpose |
| --- | --- |
| [`frame.blood`](frame.blood) | Single-exposure `render`, linear `Take` session lifecycle, tile scissor/clear/history recording |
| [`post.blood`](post.blood) | F5 post-scene compute (`Take.render_post`, `PostPass`, `ExposureOptions`), F3 retained GPU plates (`plate_info`, `evict_plate`, `clear_plates`), and `Take.device()` for external VideoToolbox targets |
| [`operations.blood`](operations.blood), [`composite.blood`](composite.blood), [`filters.blood`](filters.blood) | Ink opcodes 0..10: pattern copies, mask compositing, frame-local plates, blur, noise, displacement, shadow, contact shading |
| [`packet.blood`](packet.blood) | Validates tile and linear sample grids before submission (including [planar pattern receivers](../ink/README.md#light-a-repeating-pattern-across-a-planar-receiver) using [`../ink/receiver_shader.blood`](../ink/receiver_shader.blood)) |
| [`readback.blood`](readback.blood) | `MetalFrame.samples(area)` bounded decode and `MetalFrame.visibility_counts(table)` surface digest checks |
| [`compile.blood`](compile.blood) | `MetalKernel.check` standalone shader compilation and threadgroup limit validation (`16x16` raster, `8x8` visibility) |
| [`radiance.blood`](radiance.blood), [`display.blood`](display.blood) | `Take.expose` physical per-stratum FP32 AP1 radiance accumulation and final display view transform |

## Use a Git client

In a standalone Blood 0.0.30 application, pin all direct Floki dependencies to the same full Git commit (`https://github.com/nakafaai/floki.git`) with `caps: []` and the [executor's transitive grant](../metal/README.md#use-a-frozen-git-dependency):

| Direct dependency | Git path | `allow_ffi` |
| --- | --- | --- |
| `floki_film_metal` | `pkg/film_metal` | `true` (forwards to executor) |
| `floki_metal` | `pkg/metal` | `true` (executor) |
| `floki_film_pass` (if using `CameraFeed`), `floki_pass`, `floki_ink`, `floki_visibility` | `pkg/<name>` | omitted |

Provide `floki_metal.PassHost` on the main thread with an explicit opt-in `floki_pass.MetalOptions { allow_hardware: true }`:

```blood
let probe = floki_visibility.Probe { x: 0, y: 0, width: 1, height: 1 }
provide { floki_metal.PassHost } {
    let frame = floki_film_metal.render(floki_pass.MetalOptions { allow_hardware: true }, scene, vis, true, probe)?
    let counts = frame.visibility_counts(vis.surfaces)?
    assert frame.samples(probe)?.slots.len() == 4 && counts.wrong_witness == 0
}
```

## Verify a standalone client

Generate and build the external [HD client](../../scripts/metal/main.blood) and [tests](../../scripts/metal/frame_tests.blood) outside the workspace via [`scripts/metal_client.blood`](../../scripts/metal_client.blood) (uses a published Git commit):

```sh
client="$(mktemp -d)/exposure"
blood --frozen run scripts/metal_client.blood --dev -- "$client" "$(git rev-parse HEAD)"
cd "$client"
blood pkg lock && blood pkg fetch && blood --frozen check
blood --frozen --read-only-store test --engine native --skip-tag hardware
blood --frozen --read-only-store build --dev -o exposure
```

The offline test expects `MetalError.Disabled`. Only on an authorized ray-tracing Apple silicon Mac, run hardware verification:

```sh
MTL_DEBUG_LAYER=1 ./exposure
MTL_DEBUG_LAYER=1 blood --frozen --read-only-store test --engine native --guard --tag hardware --show-output
```

See [ADR 0008](../../docs/adr/0008-film-runtime-show-boundary.md#implementation-status) for the A/B/A HD take expectations.

## Takes, exposures, and physical radiance

- **Linear `Take` ([`frame.blood`](frame.blood)):** Open one `Take.new(options)?` per take on the main thread with `defer take.close()` and consume each `MetalFrame` inside the loop to keep output memory O(1). The [Metal session](../metal/README.md#reuse-a-device-across-sequences) opens the device lazily on first valid submission and caches up to 16 pipelines (`stats.compiled`, `reused`, `resident`, `peak_bytes`). An invalid scene can be fixed before submission; a device-stage failure ends the take. See [`take_tests.blood`](take_tests.blood).
- **Visibility mode and `MetalFrame` ([`frame.blood`](frame.blood), [`readback.blood`](readback.blood)):** `ray = true` builds a triangle acceleration structure for inline ray query; `ray = false` runs compute visibility. Empty scenes with `ray = true`, missing plates, or unsupported devices fail immediately with no retry. `MetalFrame` holds RGBA8, 4-lane depth/slot maps, closest depth/parent ID, shadow/AO, and tagged evidence (bits 31/30 paint/ambiguity, low 30 bits 1-based witness; 256 MiB limit per output buffer; nanosecond GPU/wait/readback timings).
- **Kernel checks ([`compile.blood`](compile.blood)):** `MetalKernel.check` requires `floki_metal.Compiler` and `allow_hardware: true` (`blood --frozen test pkg/film_metal/compile_tests.blood --engine native --tag hardware`).
- **Physical exposures ([`radiance.blood`](radiance.blood), [`display.blood`](display.blood)):** `Take.expose` builds one non-indexed triangle acceleration structure per stratum, accumulates radiance into FP32 AP1 (carry exact bytes across strata for stills), and applies the display view only on the final dispatch. Verified in [`../film_host/metal_host_tests.blood`](../film_host/metal_host_tests.blood).
- **Retained plates and F5 post-scene passes ([`post.blood`](post.blood), [`post_tests.blood`](post_tests.blood)):** `Take.render_post` persists `OP_SAVE_PLATE` slots `< VISIBILITY_PLATE_BASE` in GPU-private memory (`ExposureOptions.retain_plates`) with lazy O(used) binding, skips unconsumed visibility and RGBA readbacks (`readback_visibility: false`, `readback_color: false`), and appends show-owned F5 MSL compute steps (`PostPass` / `PostStep`) directly onto resident `surfaces[0]`, visibility attachments, retained plates, or caller-owned `ExternalTexture` NV12 planes before readback or direct encode.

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

- Only the receiver returns color; each `frame.feeds` entry holds source-coordinate samples when `probe` is non-empty (feeds still render with an empty probe). Saved producer plates remain on GPU.
- Supply fresh feeds on every exposure (including alpha/luminance mattes). Missing, duplicate, extra, nested feeds, or receiver writes to camera slots fail before submission with `Invalid { at: .Surface }`.

## Verification

```sh
blood --frozen test pkg/film_metal/camera_tests.blood --engine native --skip-tag hardware
MTL_DEBUG_LAYER=1 blood --frozen test pkg/film_metal pkg/film_gpu/metal --engine native --guard --show-output
```

Run the second command only with authorized Apple silicon access; see also [receiver checks](../film_gpu/README.md#pattern-receiver-checks) and [multi-camera hardware checks](../film_gpu/README.md#render-independent-frames).
