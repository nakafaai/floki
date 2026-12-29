# Vulkan v1 frame rendering

The [Blood scene builder](../pkg/gpu/vk_frame_scene.blood) prepares the input to the Windows Vulkan renderer. It owns a copy of every record. Preparation is deterministic and requires no loader, driver or graphics device. The [existing Windows bridge](../pkg/gpu/win/floki_d3d12.c) still uses the [standalone library](../pkg/gpu/vulkan/README.md).

## Prepare a frame

Use Blood 0.0.25 and the locked packages. Choose the submission form by supplying the camera and its sidecars.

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

The [camera](../pkg/gpu/vk_frame_camera.blood) uses a row-major world-to-clip matrix, column vectors, Y up, forward along negative Z and depth in [0, 1]. Inversion uses partial pivoting in double precision. An implicit perspective eye comes from the third column of that inverse. The homogeneous near plane must stay finite throughout the viewport. An empty light list uses the camera's practical lamp.

Dimensions range from 1 to 8192. The nanosecond clock is nonnegative. A frame accepts up to 32,768 instances, including an empty world. The [four unit meshes](../pkg/gpu/vk_frame_mesh.blood) use non-indexed triangles with three tightly packed floats per vertex.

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

Run `floki shader-audit vk-frame spirv .` in the build directory. The [inspector](../pkg/gpu/vk_frame_artifact.blood) requires the exact source, reflection and executable. It compares all five reflected records with the derived scalar declarations and checks the corresponding SPIR-V offsets and array strides. Reformatting the JSON invalidates its pin.

| Output of two fresh builds | Bytes | SHA-256 |
| --- | ---: | --- |
| `vk-frame.slang` | 23,537 | `e0de556877f2a3e31635adb337c830a7ad6862bc14a067d62346faa07eac8b0e` |
| `vk-frame.spirv.json` | 149,255 | `2d62f4818b0b033454c33ba1094897b334d04f524c1bec75fec1833c6c70a0e3` |
| `vk-frame.spirv` | 60,512 | `b0922ba0d250c0fade6a7df481c61582132cfb3eb9cf443cf4e06ba86aa001d1` |

The [generator](../pkg/gpu/vk_frame_shader.blood) requests precise floating point, row-major layout, warnings as errors, SPIR-V 1.6, inline ray queries and downstream validation. Compiling the [retained kernel](../pkg/gpu/vulkan/floki_npr.slang) with these same options reproduced both the reflection and module bytes. The [standalone builder](../scripts/compile_slang.blood) uses different options and produced a 55,908-byte module. Keep these profiles distinct when preparing a reference.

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

Phase zero [traces](../pkg/gpu/vk_frame_traversal.blood) the primary ray, retains up to sixteen ordered translucent candidates and evaluates [ambient and direct visibility](../pkg/gpu/vk_frame_lighting.blood). The [shading pass](../pkg/gpu/vk_frame_shade.blood) records one layer per pixel. An atomic unsigned maximum selects overlapping strokes. A compute dependency precedes the [second phase](../pkg/gpu/vk_frame_resolve.blood), which reads adjacent layers and resolves the image. An offline build cannot establish rendered pixel agreement.

## Check the inputs on the CPU

```text
blood pkg fetch
blood --frozen test pkg/gpu/vk_frame_scene_tests.blood pkg/gpu/vk_frame_mesh_tests.blood --engine native
```

## Proposed comparison protocol

Review this protocol and fix the input bytes and normalization rules before collecting formal device evidence. All 41 Vulkan cases in the [comparison plan](../pkg/cli/parity_plan.blood) remain open.

1. Preserve the full pre-removal listing and plan digest. Record both clean build identities, compiler and standard library, locked packages, flags, shader bytes, adapter, driver, runtime, enabled layers and validation output. Use the same physical adapter and environment for both runs.
2. Exercise the [16 Windows host calls and 13 standalone exports](source-boundary.md#compare-a-replacement) in plan order. Capture inputs, return codes, writes, guard bytes, name length, device and heap reports, and state before and after each call. Check default, scene and lit inputs, readback before submit, a short destination, repeated finish, destruction, stale tokens, missing loader and rejection of video.
3. Include the ten common controls. Check the build and every field offset, invalid counts, overflow and budgets, device loss, ordered barriers, closest hit and miss, then separate decoded wide and portrait sequences. Keep the 257 by 173 partial workgroup, empty sky, centred box, nonuniform rotation, transparent candidates, shadow and ambient occlusion controls from the [device harness](../pkg/gpu/vulkan/vk_rt_selftest.c).
4. Retain the complete top-left RGBA8 rows and the centre depth bits, object ID and two hit counts. Preserve ordered frame numbers, nanoseconds, seeds, dimensions, row stride and terminal results. Compare every decoded byte from independent builds. Repeat with fresh processes. Record differences as failures of exact comparison.
5. Assign handles stable creation ordinals and retain original values in the raw traces. Keep measured clock readings separately from authored timestamps. Agree on every remaining volatile field with the reviewer. Freeze the reviewed reference book and its SHA-256 before comparing the candidate under the [source policy](source-boundary.md#compare-a-replacement).
