# floki

A procedural cinema workspace for Blood 0.0.23. ABI revision 1 freezes a world manifest, a deterministic clock and the boundary between simulation, two cameras and output devices. All film-specific assets, identities and style presets come from the caller.

## Run the foundation

```sh
blood pkg lock
blood check
blood test
blood lint
bun run scripts/check-dag.ts
blood build floki_cli.main --dev -o floki
```

On Windows use `-o floki.exe`. Run `floki probe examples/room.json` with that binary from the workspace. The probe reads a neutral gallery, validates sets, constructs geometry, applies the room gate and evaluates both camera matrices at each shot start. A valid input reports ABI 1, one set, one part and two shots. Exit status 1 reports an invalid input or read failure. Status 2 indicates incorrect usage.

The probe does not submit GPU work, encode video or load credentials. Backend interfaces are extension points. A backend name is not a device capability. Renderer selection rejects unavailable modes with `FlokiError.Unsupported`.

## Frozen boundary

- `floki_core` owns `TimeNs`, `FrameIndex`, `TickRate`, `Seed`, color, `StylePreset`, aspect and the scalar GPU layout. Every `TimeNs.value` is a signed 64-bit nanosecond index. Negative values are outside the playback range. Derive each sample from its absolute index with `time_at`. Use `frame_at` to look up its interval.
- `floki_math` uses metres, Y up, a right-handed world and camera forward along negative Z. Matrices are row-major and act on column vectors. Depth is in [0, 1]. Projection returns normalized top-left coordinates, including off-screen points. A point behind the eye returns None.
- `floki_graph.parse_world` accepts the versioned JSON shape in [the example](examples/room.json). A production adapter converts project-specific shot documents into this schema outside the engine. IDs are local to their enclosing collection. Each part starts at zero. Shot intervals are contiguous and half-open. Cues are local to shots. Use `evaluate(world, part_index, t)` to resolve the snapshot and the 240 Hz tick. The snapshot indexes the immutable manifest. Dynamic state belongs to the solver and rig.
- `floki_world` is a namespace in the graph package. `build_room` creates six room slabs, authored geometry, seeded detail instances and surface wear. Room coordinates start at the floor centre. A recipe chooses asset kinds and minimum counts. `audit` checks configured counts and textures. Pixel-level inspection, physical contact and visibility through cuts require later render verification.
- `Imax43x30` is 3870 by 2700. `Vertical9x16` is 1080 by 1920. At constant vertical FOV a portrait window covers 135/344 of the master width. Horizontal anchors are normalized on the master. `reproject_vertical_vframe` shifts the principal point while keeping the selected ray centred. A positive lens boost changes the vertical FOV in degrees. The same snapshot feeds both projections.

## Work ownership

| Area | Entry points |
| --- | --- |
| W1 foundation | `pkg/core`, `pkg/math`, `pkg/graph`, workspace lock and dependency audit |
| W2 devices | `pkg/gpu` owns SiliconDriver, device budget and platform bindings. Separate D3D12/NVENC, Metal/VideoToolbox and Vulkan/Slang sources. |
| W3 simulation | `pkg/physics` owns the Solver, Checkpoint and shared package manifest. Add fluid, thermal and weather modules. |
| W4 contact | Add cloth, hair, contact and fracture modules inside `pkg/physics`. Coordinate shared type changes with W3. |
| W5 performance | `pkg/rig` owns PoseSource and per-actor pose output. |
| W6 timing | `pkg/cinema` owns CameraPair and Exposure. `pkg/audio` owns Mixer, MixGraph and 48 kHz PCM. Keep file access in the CLI host. |
| W7 image | `pkg/render` owns RenderBackend and RenderRequest. |
| W8 interchange and proof | `pkg/interop`, `pkg/verify`, `pkg/cli` own codecs, CPU gates, canonical decoded-byte SHA-256 receipts and host adapters. |

Keep a single writer per shared manifest. New dependencies need an explicit change to the topological allowlist in [the DAG audit](scripts/check-dag.ts). The audit inspects both declared edges and the actual compiler map, including the negative controls. The 12 runtime packages use Blood. Bun runs the repository check only.

## ABI rules

`pkg/core/ffi.blood` is the canonical source for six scalar records. C, Metal and HLSL declarations come from the locked ABI package. HLSL uses structured buffers, not constant-buffer packing. Matrices are indexed in 16-float units. The tests verify declarations, offsets, alignment, size and two-element array stride. Device-side reflection and dispatch still need independent validation per adapter.

Run tests from the workspace root so the example can be read using the graph test-only filesystem grant. Keep generated binaries and private data outside the tracked source tree.
