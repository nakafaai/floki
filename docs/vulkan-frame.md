# Vulkan v1 frame rendering

The [Blood scene builder](../pkg/gpu/vk/render/scene.blood) prepares the input to the Pure Blood Windows Vulkan 1.4 renderer (`VkFrameRenderer`, replacing the retired C `floki_d3d12.c` bridge and standalone DLL; see [pkg/gpu/vulkan/README.md](../pkg/gpu/vulkan/README.md)). It owns a copy of every record. Preparation is deterministic and requires no loader, driver or graphics device.

## Prepare a frame

Use Blood 0.0.30 and the locked packages. Choose the submission form by supplying the camera and its sidecars.

| Submission | Camera | Surfaces | Lights |
| --- | --- | --- | --- |
| Default | `.None` | Empty | Empty |
| Scene | `.Some(scene)` | One per instance | Empty |
| Lit | `.Some(scene)` | One per instance | One to eight |

```blood
let packet = floki_core.FramePacket {
    version: 1, width: 257, height: 173, frame: 301,
    ns_low: 1443398741, ns_high: 2, seed_low: 0x913a751b, seed_high: 0x1af37b20,
}
let box = floki_core.InstanceRecord {
    mesh_id: floki_gpu.BOX, material_id: floki_gpu.PLASTER, object_id: 72,
    flags: 0, tx: 0.0, ty: 1.3, tz: 0.0, scale: 1.0,
}
let frame = floki_gpu.vk_probe.VkFrame.prepare(packet, [box], .None, [], [])?
```

The [camera](../pkg/gpu/vk/render/camera.blood) uses a row-major world-to-clip matrix, column vectors, Y up, forward along negative Z and depth in [0, 1]. Inversion uses partial pivoting in double precision. An implicit perspective eye comes from the third column of that inverse. The homogeneous near plane must stay finite throughout the viewport. An empty light list uses the camera's practical lamp.

Dimensions range from 1 to 8192. The nanosecond clock is nonnegative. A frame accepts up to 32,768 instances, including an empty world. The [four unit meshes](../pkg/gpu/vk/render/mesh.blood) use non-indexed triangles with three tightly packed floats per vertex.

| Mesh IDs | Geometry | Triangles |
| --- | --- | ---: |
| 0, 6, 7, 9 | Box | 12 |
| 1 | Cylinder | 192 |
| 2, 5, 8 | Sphere | 2,208 |
| 3, 4, 10 | Capsule | 2,304 |

Each 64-byte instance carries twelve row-major floats, a 24-bit zero-based index and 8-bit visibility mask, a zero shader offset and 8-bit flags, then a 64-bit bottom-level address. The index selects the original instance and its normalized surface. The full 32-bit object ID stays in the instance buffer. Primary rays use bit 0 and secondary rays use bit 1. Invisible objects clear both. Glass and partial coverage require candidate traversal. The [three-binding query diagnostic](vulkan-query.md) uses its own ray and hit rows.

## Build and inspect the shader

Build the [Blood CLI](../pkg/cli/README.md) with the locked packages. In an empty directory, run `floki shader-plan vk-frame spirv`. The JSON contains the UTF-8 input, its BLAKE3 digest, and the complete argument vector for Slang. Write `source` to `input` verbatim without a BOM or added newline. Invoke the reviewed compiler with `arguments` in order. Never pass the plan through a command interpreter. The GPU package has no file or process capability.

Use Windows x64 Slang 2026.24.2 with these SHA-256 identities. Verify the trusted compiler installation before invoking it.

| Compiler file | SHA-256 |
| --- | --- |
| `slangc.exe` | `c5731f3f70a4fb75e1dce5962ab5931ff2f848b9c085d6849f898518b39e206c` |
| `slang-compiler.dll` | `e30e2c4c62f9a111a370df3da7ffe78d686b4d33c084650f4c3569fba45cbfb2` |
| `slang.dll` | `eb89c8c9fd2a9a87c7abb7d49060148aaf7d02fe21efe48355d8166d9bc4060f` |
| `slang-glslang.dll` | `08087ac4cd660dd6ed25fa72a045165d4c710251698c5757c88aab957200c543` |
| `slang-glsl-module.dll` | `d93435323d532d75bb1212c79c9bdc600cf53d1f8a3d877494ec087e364a7ca3` |

Run `floki shader-audit vk-frame spirv .` in the build directory. The [inspector](../pkg/gpu/vk/render/artifact.blood) requires the exact source, reflection and executable. It compares all five reflected records with the derived scalar declarations and checks the corresponding SPIR-V offsets and array strides. Reformatting the JSON invalidates its pin.

| Output of two fresh builds | Bytes | SHA-256 |
| --- | ---: | --- |
| `vk-frame.slang` | 23,537 | `e0de556877f2a3e31635adb337c830a7ad6862bc14a067d62346faa07eac8b0e` |
| `vk-frame.spirv.json` | 149,255 | `2d62f4818b0b033454c33ba1094897b334d04f524c1bec75fec1833c6c70a0e3` |
| `vk-frame.spirv` | 60,512 | `b0922ba0d250c0fade6a7df481c61582132cfb3eb9cf443cf4e06ba86aa001d1` |

The [generator](../pkg/gpu/vk/render/shader.blood) requests precise floating point, row-major layout, warnings as errors, SPIR-V 1.6, inline ray queries and downstream validation. During pre-retirement parity sign-off, compiling the historical `floki_npr.slang` kernel with these same options reproduced both the reflection and module bytes. The [standalone builder](../scripts/compile_slang.blood) uses different options and produced a 55,908-byte module. Keep these profiles distinct when preparing a reference.

### Dispatch contract

The single `main` entry has 8 by 8 by 1 lanes. Its 80-byte push block contains the inverse camera rows, phase, light count and two zeros. Set zero carries the following resources.

| Slot | Resource | Element bytes |
| ---: | --- | ---: |
| 0 | Top-level acceleration structure | |
| 1 | Frame packet | 32 |
| 2 | Object records | 32 |
| 3 | Camera and style | 176 |
| 4 | Surface records | 96 |
| 5 | Lights | 48 |
| 6 | Read-write depth, normal and counts, pigment, instance index plus one | 16 |
| 7 | Read-write motion stroke keys, then RGBA8 | 4 |

Phase zero [traces](../pkg/gpu/vk/render/traversal.blood) the primary ray, retains up to sixteen ordered translucent candidates and evaluates [ambient and direct visibility](../pkg/gpu/vk/render/lighting.blood). The [shading pass](../pkg/gpu/vk/render/shade.blood) records one layer per pixel. An atomic unsigned maximum selects overlapping strokes. A compute dependency precedes the [second phase](../pkg/gpu/vk/render/resolve.blood), which reads adjacent layers and resolves the image. An offline build cannot establish rendered pixel agreement.

## Execute a batch

[render_frames](../pkg/gpu/vk/render/frame.blood) accepts explicit `QueryOptions`, a slice of prepared frames, and the three audited byte slices in source, reflection, module order. Hardware defaults to disabled. The caller must supply a Windows x64 process, set `allow_hardware` and give an adapter ordinal. The [device gate](../pkg/gpu/vk/query/device.blood) requires Vulkan 1.4, push descriptors, buffer addresses, acceleration structures, inline ray queries and memory budgets. The [frame limits](../pkg/gpu/vk/render/layout.blood) also check the device's actual storage, descriptor, push and dispatch limits.

A batch contains 1 to 256 frames of one extent and owns at most 512 MiB of completed RGBA. The [allocator](../pkg/gpu/vk/render/memory.blood) reserves seven buffers before binding memory, using driver allocation sizes. The heap cap is an absolute per-heap ceiling. The [shared budget check](../pkg/gpu/vk/query/memory.blood) accounts for usage that the driver has yet to report. Each image also records the largest local heap, its usage, owned bytes and a five percent reserve.

The [geometry builder](../pkg/gpu/vk/render/geometry.blood) queries sizes for every mesh and every distinct instance count, including zero. It records the four bottom-level builds once and a fresh top-level build for each frame. Dependencies order scratch reuse and make the acceleration structures visible to the shader. The [command recorder](../pkg/gpu/vk/render/commands.blood) clears the result and diagnostic ranges, dispatches both phases and copies two ranges into coherent host memory. Each submission has one fence and a finite wait. No following frame reuses the upload or command pool until completion.

The [decoder](../pkg/gpu/vk/render/io.blood) checks every alpha byte and validates the centre at integer coordinates `(width / 2, height / 2)`. Each image contains top-left RGBA8, four raw layer words, depth, object ID and occlusion counts. A zero fourth word means sky, even when a real object also has ID zero. A failed batch returns no images. On `QueryError.Pending`, immediately exit the dedicated process. A queue whose retirement is uncertain must retain all referenced resources, its device and the loader.

## Stream frames on one device

When the frame count is unknown, open a [VkFrameRenderer](../pkg/gpu/vk/render/renderer.blood) with the same options and audited shader files plus a fixed `floki_core.Extent`. The linear renderer owns the device, command pool, fence, memory and loader. Give it one owner and consume it with `close` on every path. The Windows x64 process and hardware admission rules are the same as for a batch.

| Operation | Contract |
| --- | --- |
| `adapter` | Borrow the selected adapter and queue properties. |
| `identity` | Borrow its physical device UUID, driver UUID and optional Windows LUID and node mask. |
| `status` | Sample local memory and report the current frame index, pending flag and completed image count. |
| `allocations` | Copy the current requested and allocated sizes, memory type and heap of each of the seven buffers. |
| `submit` | Transfer ownership of a prepared frame. Validate its extent and limits before disturbing a previous result. Retire preceding work before replacing or reusing storage. |
| `submit_records` | Borrow the five arguments of `VkFrame.prepare` and copy them before returning. Bad packets, camera or lamp values preserve the previous image. A bad per-object transform or surface leaves the direct Vulkan stream empty after retirement. |
| `finish` | Wait for a submitted frame once, validate its centre and pixels and keep the result. Calling it before the first submit or after completion succeeds. |
| `image` | Borrow a completed image without copying. Finish first. An empty or pending stream returns `NoFrame`. |
| `center` | Finish if necessary and return the measured centre. An empty stream returns `NoFrame`. |
| `readback_rgba` | Reject a short slice before waiting or writing. Copy exactly `4 * width * height` bytes on success and leave the tail intact. Repeated reads reuse the completed image. |
| `close` | Retire outstanding work without copying an unused image. Release acquired objects in dependency order. |

The initial world holds one instance. On changes to the instance count the [growth path](../pkg/gpu/vk/render/growth.blood) asks the driver about the actual new count. It replaces only undersized top-level storage, scratch and scene upload buffers. The reservation must cover both the old and new allocations at peak. Failed growth releases the replacements and leaves the original resources owned. A denial during growth leaves no readable frame. A driver or readback fault blocks further submissions.

The [upload layout](../pkg/gpu/vk/render/layout.blood) packs the five storage regions first at offsets divisible by 256. The 64-byte hardware instances follow the last lamp at a 16-byte-aligned address. With one lamp, growing from one object to two increases the upload request from 1,136 to 1,200 bytes. Use the actual memory requirement and heap for the admission check. The [growth test](../pkg/gpu/vk/render/growth_tests.blood) exercises a 2,048-byte allocation on the non-primary heap and verifies both sides of that boundary. These sizes describe the test driver. The hardware result must be measured separately.

An unresolved wait returns `Execution` with `QueryError.Pending`. The [stream](../pkg/gpu/vk/render/stream.blood) remembers that outcome. Closing it returns the pending error without a second wait or unsafe teardown. End the isolated process. This API has no public integer handle and does not replace the retained library's exports.

## Check the inputs and host on the CPU

```text
blood pkg fetch
blood --frozen test pkg/gpu/vk/render/scene_tests.blood pkg/gpu/vk/render/mesh_tests.blood --engine native
blood --frozen test pkg/gpu/vk/render/layout_tests.blood pkg/gpu/vk/render/io_tests.blood pkg/gpu/vk/render/native_tests.blood --engine native
blood --frozen test pkg/gpu/vk/render/stream_tests.blood pkg/gpu/vk/render/retirement_tests.blood pkg/gpu/vk/render/identity_tests.blood pkg/gpu/vk/render/growth_tests.blood --engine native
blood --frozen test pkg/gpu/vk/calibration/calibration_tests.blood pkg/cli/vk/frame/command_tests.blood pkg/cli/vk/frame/archive_tests.blood --engine native
```

On Windows the [native callback tests](../pkg/gpu/vk/render/native_tests.blood) substitute a local dispatch table and sentinel readback for the driver. They exercise three sequential frames, mapped ranges, descriptor and push layouts, dependencies, copy regions, loss, timeout, partial failure and destruction order. They never load Vulkan and supply no picture evidence.

## Reproduce the calibration inputs

The [calibration builder](../pkg/gpu/vk/calibration/cases.blood) prepares the following batches. Each has one extent. The first eleven profiles use 257 by 173 pixels.

| Profile | Frames | Variation |
| --- | ---: | --- |
| `submits` | 5 | Empty, default box, default pair, scene, lit |
| `barriers` | 3 | Two identical wall inputs, then empty |
| `shadow` | 6 | Clear, blocked, partial, non-casting, distant, foreground |
| `glass` | 9 | Tint, ordering, hidden panes, alpha and opaque controls |
| `motion` | 6 | Forward, repeated, reversed and hidden trails |
| `ambient` | 8 | Contact occlusion, pan, velocity, ink, paint and paper |
| `ink` | 8 | Contour groups, creases and depth discontinuities |
| `clock` | 4 | Nanosecond rollover, flicker and defocus |
| `meshes` | 17 | Eleven shapes, lamp counts, alpha |
| `falloff` | 6 | Light distance and falloff exponent |
| `capacity` | 7 | Four full 32,768-object frames interleaved with one object |
| `wide` | 3 | 3870 by 2700 |
| `portrait` | 3 | 1080 by 1920 |

Use a fresh destination for each command. The first two commands below run offline. The second requires three complete, previously captured raw frames named `0.rgba`, `1.rgba` and `2.rgba` in `reference-raw`.

```text
floki vk-frame inputs barriers barriers.vfi
floki vk-frame decode barriers barriers.vfi reference-raw decoded
```

The [file writer](../pkg/cli/vk/frame/output.blood) preserves the actual little-endian v1 arguments before any host normalization. The four-byte signature is ASCII `VFI1`. Each subsequent record starts with four u32 words giving the record length including this header, method (0 default, 1 scene, 2 lit), object count and explicit lamp count. Then come the 32-byte packet and all 32-byte objects. Methods 1 and 2 add one 176-byte camera and one 96-byte surface per object. Method 2 also appends its 48-byte lamps. No padding or trailing data is permitted. Frame order is file order.

The following `.vfi` digests bind all 85 calibration frame inputs across the 13 profiles (preserving `NAME SPACE SHA256 LF` in row order produces ASCII index SHA-256 `b24e793a6549e312a863f79d0e136a70494feefe54aac13a7af3552d9fb66e15`):

| Profile | Frames | Bytes | SHA-256 |
| --- | ---: | ---: | --- |
| `submits` | 5 | 1252 | `bd0a6ca445be8dca5e469b75bbc02491568d2c7ea3f4e3280cfcf015354fdf28` |
| `barriers` | 3 | 1012 | `f4b2fd433c067243f470bef64af9d8e3e2bb69eadc349b2326cf85c888400a4f` |
| `shadow` | 6 | 2756 | `40e3e6a4a61dd5d348f534541b93c36ec3553296759da0f9872e7924d1de524e` |
| `glass` | 9 | 4324 | `2f5543010a26c86029f6c5e07645bef8ee212256d36ab224501d049fb1eb9adc` |
| `motion` | 6 | 3140 | `b942d3d3aa2ef08f2754255e6223c2dbebe0cd6e7c6c6ab0250bbf36125162d6` |
| `ambient` | 8 | 3332 | `6d97291797c97c2a7d830af990b7da08ac955212d6186893cd0a1a5a4fbcc175` |
| `ink` | 8 | 3844 | `7f4847328fc2ba1709010d968d1a3250d0f7e67d0ff8dcc67d89cbc59ef25248` |
| `clock` | 4 | 1412 | `fad3c09f2fc040c6bddfc464a2d3cd81c68ce532128d4676e30dcd36d3014a22` |
| `meshes` | 17 | 6516 | `2fa27b65254008563613d3b1e3c7afc7ba216fdc5ead3ebc6fa56b0fa0895f33` |
| `falloff` | 6 | 2404 | `6d4d57d7cfe4dbff57a4c46c80f406d79333488a7b030a9dec768299db12e159` |
| `capacity` | 7 | 16779172 | `2d28a187cabacb8d9d248b5976968e57d2002fbe82750039d70e374a7f9d4fb2` |
| `wide` | 3 | 1444 | `f9b04beb8741459d62d8ed90d12c6c77e8d1913df451068adf50ec7e91c62448` |
| `portrait` | 3 | 1444 | `eab4c35d99545448a12877d7e11b1258a9cb2f053f344b6c569c5dd4c925ceab` |

### Run a device calibration

Only run this command in a dedicated process with a reserved adapter. Replace `0` with its approved Vulkan ordinal. Supply the original compiler artifacts under `shaders` and use a new directory for the result.

```text
floki vk-frame render barriers barriers.vfi shaders candidate --enable-hardware 0
```

The [command](../pkg/cli/vk/frame/command.blood) checks the selected profile byte for byte and validates all compiler artifacts before opening Vulkan. It writes one `INDEX.rgba`, `INDEX.center` and `INDEX.png` per frame. The 16-byte centre record contains depth bits, object ID, blocked samples and ambient hits, in that order. The JSON report preserves the original packet words, shader identities, device, memory measurements, original layer words and SHA-256 digests.

The [device record](../pkg/gpu/vk/render/identity.blood) uses [VkPhysicalDeviceIDProperties](https://docs.vulkan.org/refpages/latest/refpages/source/VkPhysicalDeviceIDProperties.html). Compare the device and driver UUIDs as hexadecimal bytes in Vulkan order. The Windows LUID and node mask are present only when the driver marks them valid. The pipeline cache UUID does not identify a physical device. Keep these machine identifiers with the private capture.

Run the [streaming command](../pkg/cli/vk/frame/stream.blood) separately to measure the same inputs on a renderer that starts with capacity for one object. Keep its output directory distinct.

```text
floki vk-frame stream barriers barriers.vfi shaders stream-result --enable-hardware 0
```

The stream records the initial heap, then the pending and completed states and all seven allocations for each frame. It finishes, validates and writes each image before submitting the next. The `capacity` profile exercises repeated changes between 32,768 and one object. Compare the allocated bytes after the first and last large frames on the same renderer.

All output paths reopen each PNG and compare the decoded pixels with every input byte. `decode` consumes raw captures and writes `decoded.json`. `render` and `stream` write `report.json` only after completion and teardown. A failed stream can leave partial image files. Reject any nonzero exit status or missing report. Check raw pixels and centre records against the independent reference, then verify decoded RGBA bytes with an independent decoder.

## Compare two saved captures offline

Keep the original captures and device reports. Run `decode` once for each capture with the same profile and input file. A direct Vulkan capture supplies a complete set of 16-byte `INDEX.center` files. The Windows bridge supplies none. A partial set is invalid. The [archive reader](../pkg/cli/vk/frame/archive.blood) checks each stored PNG against its decoded pixels and preserves the exact centre words in `decoded.json`.

```text
floki vk-frame decode barriers barriers.vfi reference-raw reference-decoded
floki vk-frame decode barriers barriers.vfi candidate candidate-decoded
floki vk-frame compare reference-decoded REF_SHA256 candidate-decoded NEW_SHA256
```

Replace the two digest arguments with the independently recorded lowercase SHA-256 values of the corresponding `decoded.json` files. The two directories must be distinct and contain only those reports and their numbered PNGs. Append `--rgba-only` only when at least one archive has no centres. Two complete sets always require a diagnostic comparison.

The [comparison](../pkg/cli/vk/frame/compare.blood) regenerates the input records, verifies both reports and decodes each numbered PNG again. It checks the complete packet, size, opaque alpha, PNG digest and decoded pixel digest before comparing bytes. It also checks that repeated calls with identical argument bytes reproduce the first result within each archive. The first different RGBA byte is a zero-based offset. The command prints a JSON comparison and exits nonzero for any difference. A rejected archive also exits nonzero. Even a match does not establish which device or program produced the files. Review each capture's provenance and independent decode separately.

## Archived comparison protocol (pre-retirement parity sign-off)

The historical 41-case Vulkan C parity specification (part of the 107-case Vulkan/D3D12/Metal matrix) completed sign-off on Blood `0.0.25` prior to retiring all 12 native boundary files and is preserved in Git history at commit `82871d10bdce25ee7d111f458472677a7d85aed0`.
Active `main` trees ship with `only_blood_sources: true` and `native_source_files: []` (see [source-boundary.md](source-boundary.md)).
