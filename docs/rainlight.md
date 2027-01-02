# Rainlight

A small brass lamp stands in a shallow pool. Rain reaches the water first. One satellite drop clears the lip, lands on the wick and briefly cools the plume. The camera follows that event through a continuous change of speed.

Floki renders the picture on Windows DXR from procedural geometry, materials and volumes. The stereo edit draws on [field recordings and acoustic instruments](rainlight-credits.md).

## Measure foliage generation

After `blood --frozen check`, run `blood --frozen --read-only-store bench pkg/cli/film/scene_bench.blood -k bench_rainlight_foliage --samples 5`. The [host benchmark](../pkg/cli/film/scene_bench.blood) reuses the triangle buffer and calls the same [foliage generator](../pkg/render/studies/rainlight/bank.blood) as the scene at 1.65 seconds of physical time. It opens no device.

## Build the camera program

Build Floki with the [development commands](../README.md#development). Run `floki shader-plan film dxil` and parse its JSON output. In an empty directory write the exact UTF-8 bytes of `source` to `input`, without a BOM or a trailing newline added by the host. Run the reviewed Slang compiler with the returned `arguments` array. Use each element as one argument.

```text
floki shader-plan film dxil
dxv film.dxil
dxc -dumpbin film.dxil
floki shader-audit film dxil .
```

The plan does not invoke Slang. Check the stage, shader model, thread group and the three resource bindings against [the query pipeline](../pkg/gpu/dx/query/dxil.blood). The [film admission check](../pkg/gpu/film/host/receipt.blood) covers the exact source, executable, container and reflection schema. A change to compiler output requires review and revalidation. A successful audit opens no device.

## Render a frame

Run from the compiled shader directory on an authorized Windows x64 DXR device. Use a new destination for each call. The last argument selects the enumerated adapter. Check device headroom before submitting work.

```text
floki device-probe dxgi --enable-hardware 0
floki rainlight render . preview 91 480 4 --enable-hardware 0
floki rainlight render . close-pass 101 1920 32 --enable-hardware 0
```

| Argument | Contract |
| --- | --- |
| Frame | Zero-based index from 0 through 239 at 30 frames per second |
| Width | 480, 960, 1280 or 1920 pixels, always 16:9 |
| Samples | Power of two from 1 through 128 per pixel, including temporal sampling |
| Output | A new directory containing `frame.png` and a final `receipt.json` |

An incomplete directory is never a success. The image receipt records the RGBA SHA-256 after a PNG round trip, adapter identity, shader digests, exposure clocks, triangle and voxel counts, completed submissions and committed buffer peak. The peak covers Floki's explicit GPU buffer budget. Driver and host allocations are separate.

At 1920 × 1080 and 128 samples per pixel the camera uses four shutter exposures. Each exposure now packs its scene once, builds both acceleration structures once and launches four disjoint tiles in a single submission. The tiles cover 273, 273, 273 and 261 scanlines. The three later tiles each update 16 bytes of camera metadata. The CPU still generates the scene per exposure and reads back the colour and moments for the complete frame. Keep that work in the timing interval.

Each Rainlight submission has a 30-second fence wait. The host still needs a process deadline for the complete frame. This setting leaves the diagnostic ray query at its five-second default.

Each exposure also reports `dispatches`, `uploaded_bytes`, `device_input_bytes` and `readback_bytes`. These count requested buffer ranges. They do not measure physical PCIe traffic. The [frame comparison](benchmark.md#rainlight-frame-comparison) binds the decoded image, lens, shutters, application interval and write interval to the run.

A frame spans 1,600 stereo pairs at 48 kHz. The [edit clock](../pkg/cinema/studies/rainlight/study.blood) slows the visible action near the splash. The shutter contracts from 144 to 72 degrees during the splash without changing the exposure midpoint. One, two or four temporal strata sample this clock. The [Foley pass](../pkg/audio/wet_wick.blood) uses the inverse clock to place impacts and the wick transient on a single 384,000-pair timeline. The receipt contains measurements of the floating point programme before the 24-bit WAV quantizer.

## Mix the recordings

Prepare the fifteen files in [the recording list](rainlight-credits.md) under `recordings`. Keep the destination separate and absent. The command needs no graphics device or network access.

```text
floki rainlight sound recordings stereo
```

The CLI checks every file against the pinned byte count and SHA-256 before writing output. It replays the four shutter strata of the 128-sample cut for each frame. The summed power of the exposed braid and pilot drives the candle and acoustic swell. Keep the 240 values in `frame_watts` with the picture receipts.

The new directory contains three synchronized 24-bit premaster stems (`ambience.wav`, `foley.wav`, `score.wav`), a limited `mix.wav` and `receipt.json`. The stems precede final gain and peak control. Use the master for delivery. Verify each WAV digest, measure the codec decode against the -14 LUFS target and check true peaks and clipping. Use only this new audio stream when replacing a previous cut.

## What to inspect

- Scrub across frames 89 through 95. Check the falling drop, the rising sheet and the first sound at pair 144,000. The smaller drop should pass above the lip on the way to the wick.
- Follow the next second of screen time. Look for an asymmetric interruption of the flame, soft reflections on the brass, changes in the ripples and the return of light. Listen for a short hiss at the exact `quench` sample in the receipt.
- Compare the first and last few frames of the delivery. Decode all 240 pictures and all stereo pairs. Check for truncation, duplicate or frozen pictures, missing channels, peak overshoot, aliasing and visible sampling noise. Retain the delivery hash together with source, compiler and adapter identities.

## Model limits

The [surface solver](../pkg/physics/capillary.blood) integrates radial dispersive waves in a finite-depth pool. Local sheet geometry and ballistic spray approximate the nonlinear crown. The sheet generator omits submerged quads by testing their corners against the triangles in the pool. The [wick model](../pkg/physics/wick.blood) transports heat, fuel and evaporating water in moving parcels. The wet and sheltered braids divide the fuel supply. Their [volume reconstruction](../pkg/render/studies/rainlight/volume.blood) deposits each parcel in a compact three-dimensional kernel. Compute three-band emission at each parcel's temperature before summing overlapping kernels. A narrow taper at the grid boundary lets the plume fade into clear air. The direct light approximates diffuse illumination from that volume. Liquid and metal reflections trace the gas directly. The worn fraction of the brass scatters a share of the incident light. The coals follow the recent thermal history above the braid. These models suit a close view of one lamp. They do not establish general fluid, combustion or spectral accuracy.

The [camera](../pkg/gpu/film/program/camera.blood) samples a finite aperture and traces up to six additional segments per secondary path. Water boundaries can reflect or transmit the ray. The sky and ambient terms approximate incoming light. Short visibility rays reduce diffuse light in crevices. The studio lighting includes out-of-frame reflectors. The [spatial filter](../pkg/render/film_resolve.blood) estimates noise from the first two luminance moments and adjusts its width with defocus. It has no history buffer and bypasses single-sample images. Glare and the display curve are applied in [the print pass](../pkg/render/studies/rainlight/print.blood). Hardware ray queries, host simulation, display processing and container encoding have separate costs. Device results for this scene do not certify another renderer, a different platform or a release candidate.
