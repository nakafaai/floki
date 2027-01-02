# Render a compiled film scene on Metal

For [planar irradiance on repeating patterns](../ink/README.md#light-a-repeating-pattern-across-a-planar-receiver), keep the complete compiled pixel buffer. [Packet validation](packet.blood) checks both the tile and the linear sample grid before submission. The Metal and Direct3D programs use [the same field lookup and display mapping](../ink/receiver_shader.blood). Run the [receiver hardware check](../film_gpu/README.md#pattern-receiver-checks) on an authorized Apple silicon device to verify the split and unsplit images.

Use `floki_film_metal` from an Apple silicon application to render a [compiled canvas](../ink/README.md) and its [visibility scene](../visibility/README.md) for each exposure. The [recorder](frame.blood) owns the film operation order. The [executor](../metal/README.md) owns device submission and readback. The returned frame contains owned data. No platform driver, native handle, callback or raw memory access is part of the application API.

## Use a Git client

In a standalone Blood 0.0.30 application, pin each Git dependency to the same full Floki revision. Use the repository URL `https://github.com/nakafaai/floki.git` for dependencies and grants.

| Direct dependency | Git path | `allow_ffi` |
| --- | --- | --- |
| `floki_film_metal` | `pkg/film_metal` | `true` for forwarding to the executor |
| `floki_film_pass` when constructing camera feeds | `pkg/film_pass` | omitted |
| `floki_metal` | `pkg/metal` | `true` for the executor |
| `floki_pass` | `pkg/pass` | omitted |
| `floki_ink` | `pkg/ink` | omitted |
| `floki_visibility` | `pkg/visibility` | omitted |

Set `caps: []` on the application and each dependency. Use the [executor's one transitive grant and empty application symbol list](../metal/README.md#use-a-frozen-git-dependency). Blood checks forwarding authority on the film package because the executor is also a direct dependency. Blood expands the host bundle into services from both Metal packages. The recorder lists both providers directly. The internal Metal package stays private to Floki. Keep `package.lock` with the application after `blood pkg lock`.

The application entry provides `floki_metal.PassHost`. With a compiled `scene`, a matching visibility scene `vis` and permission to use the hardware, the rendering call is

```blood
let probe = floki_visibility.Probe { x: 0, y: 0, width: 1, height: 1 }
let options = floki_pass.MetalOptions { allow_hardware: true }
provide { floki_metal.PassHost } {
    let frame = floki_film_metal.render(options, scene, vis, true, probe)?
    let sample = frame.samples(probe)?
    let counts = frame.visibility_counts(vis.surfaces)?
    assert sample.slots.len() == 4 && counts.wrong_witness == 0
}
```

Propagate `floki_pass.MetalError` or handle it at the entry point. Run `blood --frozen check` and `blood --frozen --read-only-store build -o exposure`. Run `MTL_DEBUG_LAYER=1 ./exposure` on the authorized Mac. This API returns frame data to the caller. The [DXR film starter](../cli/README.md#scaffold-check-and-build-a-blood-film-project) also uses raw device operations for capture and encoding and has a different dependency graph.

## Verify a standalone client

From the repository root, use the [Blood client generator](../../scripts/metal_client.blood) to place the [HD example](../../scripts/metal/main.blood) and [tests](../../scripts/metal/frame_tests.blood) outside the workspace. Use a published Git commit and a fresh destination. The generator copies only the example sources and writes the package manifest and lint settings. Blood fetches the libraries from Git.

```sh
client="$(mktemp -d)/exposure"
blood --frozen run scripts/metal_client.blood --dev -- "$client" "$(git rev-parse HEAD)"
cd "$client"
blood pkg lock
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store test --engine native --skip-tag hardware
blood --frozen --read-only-store build --dev -o exposure
```

The test above passes disabled options and expects `MetalError.Disabled`. CI also builds the external executable on macOS without running it. Only on an authorized Apple silicon device with ray tracing, run the following hardware checks.

```sh
MTL_DEBUG_LAYER=1 ./exposure
MTL_DEBUG_LAYER=1 blood --frozen --read-only-store test --engine native --guard --tag hardware --show-output
```

Expect exit code zero. The [HD take](../../docs/adr/0008-film-runtime-show-boundary.md#implementation-status) renders A, B and A again. A puts the foreground on the right at two metres and the background at three. B puts the foreground on the left at four metres, moves the background to five and changes both colors and parent IDs. At column 713 the foreground covers two lanes. The saved plate splits the draws, so the background must preserve those lanes. The client checks each pixel's color, closest depth and parent ID, the three-pixel probe and all sample counts. The frame and take expose the registry, GPU durations, readback time, peak accounted bytes and session counters in both development and release builds.

## Render a take

Use one linear [`Take`](frame.blood) per take on the main thread. Supply each exposure's compiled scene, visibility, ray mode and probe separately. Consume the frame inside the loop to keep output memory independent of take length. For example, with two matching pairs of compiled inputs and a probe valid for both gates, alternate the pairs like this.

```blood
provide { floki_metal.PassHost } {
    let take = floki_film_metal.Take.new(options)?
    defer take.close()
    for i in 0u64..33 {
        let frame = if i % 2 == 0 { take.render(a, planes, true, probe)? }
            else { take.render(b, half, false, probe)? }
        let sample = frame.samples(probe)?
        assert !sample.slots.is_empty()
    }
    let stats = take.stats()
    assert stats.opens == 1 && stats.completed == 33
}
```

The [session](../metal/README.md#reuse-a-device-across-sequences) checks permission at construction and opens the device and queue on the first valid submission. It retains at most 16 compatible pipelines. `stats.compiled` counts newly compiled and reflected programs, `reused` counts programs checked out from earlier submissions, and `resident` counts those currently retained. `peak_bytes` is the maximum accounted peak of completed frames. Each exposure starts with fresh attachments, geometry, sample history and plates. An invalid scene can be corrected before submission. A device-stage failure ends the take. The deferred close releases ownership on both success and failure.

The [alternating take test](take_tests.blood) checks a half-pixel cut across a plate save, then a different plane with half the gate empty. It checks every color, parent, depth, sample slot and witness against the two geometries, verifies probe masks and rejects stale surfaces and plates.

## Render secondary cameras

Pass one [`CameraFeed`](../film_pass/README.md#render-a-mirror-or-camera-insert) per distinct camera slot after the probe in `take.render` or `floki_film_metal.render`. For example, with a receiver that reads slot 240, a full-size source canvas and the source camera's nonempty geometry, draw the insert and inspect both views.

```blood
let feeds = [floki_film_pass.CameraFeed {
    slot: floki_ink.VISIBILITY_PLATE_BASE, source: move source, geometry: move geometry,
}]
let frame = take.render(scene, vis, true, probe, feeds)?
let receiver = frame.samples(probe)?
assert receiver.table_digest == vis.surfaces.digest()
assert frame.feeds[0].samples.table_digest == feeds[0].geometry.surfaces.digest()
```

Use a nonempty probe in this example. Each `frame.feeds` entry owns its slot, camera and samples in source pixel coordinates, in input order. With an empty probe, the feeds still render and the list stays empty. Only the receiver returns color. Its closest depths, parent IDs, sample counts and triangle count stay separate from the producers.

The [recorder](frame.blood) submits one sequence per exposure. The first GPU duration covers visibility for every view. The second covers ink, producer saves, receiver operations and staging. All views use the selected ray or compute path with independent attachments and tile histories. The saved textures stay on the GPU. Probed views read back their depth lanes, slots and evidence for [decoding](readback.blood). Budget for all views in the sequence.

Supply fresh feeds on every call, including reads used only as alpha or luminance mattes. Missing, duplicate, extra or nested feeds and receiver writes to camera slots fail with `Invalid { at: .Surface }` before submission. A failed exposure never supplies a later plate. Run `blood --frozen test pkg/film_metal/camera_tests.blood --engine native --skip-tag hardware` for the [offline recording and readback checks](camera_tests.blood).

The [camera hardware test](../film_gpu/README.md#render-independent-frames) checks the same receiver cut and source plane as Direct3D, two feeds supplied in reverse order, and both matte modes.

## Check a kernel

On Apple silicon, [`MetalKernel.check`](compile.blood) compiles the shared ink raster, visibility fallback or inline ray query on the system Metal device. Supply `floki_pass.MetalOptions` with `allow_hardware: true` and provide the [typed compiler](../metal/README.md) bundle `floki_metal.Compiler`. The check verifies the 16 by 16 raster tile or the 8 by 8 visibility group against the device and pipeline limits. The ray query also requires hardware ray tracing. The result records the device registry ID, source digest, entry and threadgroup dimensions.

Run `blood --frozen test pkg/film_metal/compile_tests.blood --engine native --tag hardware` with device permission. The [checks](compile_tests.blood) release each pipeline after compilation. The [Direct3D session](../film_gpu/README.md) is a separate Windows API.

## Render an exposure

On the main thread, provide `floki_metal.PassHost` and call [`floki_film_metal.render(options, scene, vis, ray, probe)`](frame.blood). Supply an opted-in `floki_pass.MetalOptions`, a compiled canvas and a same-size visibility scene. Choose `ray = true` for a primitive acceleration structure over world-space triangles or `false` for explicit compute visibility. Both run the shared visibility shader, then the original ink raster with the same coverage, four sample depths, owners and witness buffer still on device. The optional `floki_visibility.Probe` selects per-path masks. The single-exposure call opens and closes one take. [Scene recording](frame.blood) preserves the compiler's tile scissors, fused clears and per-lane history. [Operations](operations.blood) cover opcodes 0 through 10, including [pattern copies, mask compositing and frame-local plates](composite.blood), [Gaussian blur, fractal noise, displacement and shadow](filters.blood) and the shared contact shader. An empty scene with `ray = true`, a missing plate or an unsupported device fails the call. There is no automatic retry.

`MetalFrame` holds RGBA8, four-lane depth and slot maps, closest depth and parent ID, shadow/AO and tagged evidence in little-endian row order. Evidence starts with four words per pixel. Bits 31 and 30 denote paint and ambiguity. The remaining bits encode the one-based witness. Probe masks follow in pixel then path order. [`MetalFrame.samples(area)`](readback.blood) decodes a bounded rectangle, including per-path masks only when the rectangle matches the probe. `MetalFrame.visibility_counts(table)` checks the surface table digest and counts mismatches. Output storage, including probe and history words, has a 256 MiB limit per buffer. `timing` contains the two GPU command durations including uploads, acceleration builds and final staging. Host wait and bounded readback are measured separately. All durations use nanoseconds.

Run `MTL_DEBUG_LAYER=1 blood --frozen test pkg/film_metal pkg/film_gpu/metal --engine native --guard --show-output` with access. The [projection regression](../film_gpu/metal/frame_tests.blood) uses a one-metre square at three metres with a 96-pixel focal length. Its 32-pixel footprint determines the expected colors, depths, owners and probe masks independently of either shader. The [HD test](frame_tests.blood) compares every pixel and owner of a 1920 by 1080 frame against two overlapping planes with a half-pixel cutout. The [operation tests](../film_gpu/metal/operations_tests.blood) cover masked repeat patterns, saved plates, blur and shadow edge values, displacement and depth-gated contact shading. These are analytical device regressions. Show-specific reference images and cross-platform parity remain separate checks.

## Physical film exposures

[Take.expose](radiance.blood) uses one nonindexed triangle acceleration structure per stratum. Each lens ray samples position, interpolated normal, reflectance or emission and the scene lighting. The shader adds radiance to a four-channel FP32 AP1 buffer. For stills, pass its exact bytes to the next stratum. Only the final dispatch normalizes the sum and applies the [display view](display.blood). The canvas and camera-feed API remains independent of this physical camera path.

The [host hardware tests](../film_host/metal_host_tests.blood) check 2 and 8 unit emitters through the decoded EXR, compare display views against the same linear source, and measure convergence against a projected edge at fractional pixel coverage.
