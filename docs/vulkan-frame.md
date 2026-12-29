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
