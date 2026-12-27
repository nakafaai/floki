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
