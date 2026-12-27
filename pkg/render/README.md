# Scene rendering

The [scene builder](scene_builder.blood) resolves mesh and material choices. The [NPR pipeline](npr_pipeline.blood) assembles the view, camera effects, light records and geometry that the active backend consumes.

The [scene builder](scene_builder.blood) evaluates sine and cosine once per branch angle and reuses the pair for the branch base, reach and side direction. The [reference rasterizer](raster_ref.blood) uses the same standard operation for contact and shadow samples.

## Material calibration

Smoke and hard surfaces use the [neutral calibration ramp](../core/calibration.blood). Named chromatic samples retain explicit tests for blue glass, red lacquer, fire and warm light. The [NPR pipeline](npr_pipeline.blood) uses `color.Rgb.from_srgb_u8` to convert packed sRGB samples to linear RGB. Floating-point rig tints keep the shader's 0.04045 breakpoint. Invalid samples propagate to scene validation.

Run `blood test pkg/render` for scene assembly and reference checks. On Windows, hardware pair rendering is opt-in through `FLOKI_RENDER_GPU` with `vulkan` or `d3d12`. The [Vulkan setup](../gpu/vulkan/README.md) describes the separate driver build.

## CPU compositing

Start with the [two-pixel example](../../docs/compositing.md#start-with-two-pixels). Supply scene-linear AP1 plates with an explicit alpha convention and keep UINT masks separate. Compile the [graph](comp_graph.blood) once with `CompProgram.compile(move graph)?`. A `Grade` applies gain, a color matrix and coverage-weighted lift. Use a scene LUT for a `Look` and reserve a display LUT for [`frame.display`](comp_lut.blood) on a separate preview.

Call [`inspect`](comp_plan.blood) at the requested time to see source windows and peak live RGBA samples. [Render](comp_render.blood) with `.Tile(window)` for a signed crop or `.Full` for the whole canvas. The planner requests neighboring samples for filters and transforms. The returned linear frame contains only the requested pixels.

Run `blood --frozen test pkg/render/comp_pixels_tests.blood pkg/render/comp_lut_tests.blood pkg/render/comp_tiles_tests.blood` for grade, LUT and tile controls. The [full list of focused checks](../../docs/compositing.md#run-the-focused-checks) also covers scheduling, masks and effects.

## Scene v2 reference

Build one [SceneV2](scene_v2.blood) for a rational frame, stage revision and seed. Supply triangle corners in world metres with face-varying UVs and optional previous positions. [SceneInstanceV2.from_sop](scene_v2_sop.blood) also accepts a verified cooked mesh, placement and material name table. Keep the provider ID and prim path. Stable IDs are 128-bit values. Numeric slots belong to one exposure. The renderer and [GLB exporter](../interop/README.md#export-an-edited-polygon-mesh-to-glb) derive the same ordered triangle IDs from the [polygon mesh](../graph/mesh.blood). Preserve the export map to trace a pick back to source corners.

Use [SceneViewV2.new](scene_v2_camera.blood) with a nonzero view ID, extent, row-major perspective matrix and visibility mask. Pass the two independently framed lenses to [raster_pair](scene_v2_raster.blood). For larger frames, iterate each view's `strips()` in order. Rasterize `strip.output` for raw samples or `strip.input` for ink, then crop with `tile.ink(style, strip.output)`. Each window permits 65,536 pixels and 1,048,576 fragments. Subdivide on overflow.

[Pick](scene_v2_visibility.blood) uses absolute top-left pixel coordinates. It reports the first covered surface, source path, world position, UV, geometric normal, original barycentrics, axial depth and ray distance. Cutouts reject zero alpha or alpha below the threshold. A thin sheet contributes `alpha * (1 - transmission)` and passes the rest straight through. Fully transmitting glass remains pickable. The opaque slot identifies the first blocker. Zero means no blocker. Output RGBA is associated and scene-linear.

Keep one [history](scene_v2_history.blood) per view and region. Supply the previous placement for motion, increment the cut or lighting epoch when appropriate, and inspect the per-pixel reset reason. [Ink and shader passes](scene_v2_style.blood) only return colors. [SceneDuotoneV2](scene_v2_duotone.blood) runs the same graph through the CPU interpreter and Slang emitter.

[Pack a scene or view](scene_v2_pack.blood) to inspect its binary layout offline. The CPU evaluator is independent of the native ABI 1 renderer. It does not submit hardware queries.

Run `blood --frozen test pkg/render/scene_v2_raster_tests.blood pkg/render/scene_v2_visibility_tests.blood pkg/render/scene_v2_native_tests.blood` to check triangle coverage, nearest hits and all pixels at the two production extents on the CPU.
