# Scene rendering

The [scene builder](scene_builder.blood) resolves mesh and material choices. The [NPR pipeline](npr_pipeline.blood) assembles the view, camera effects, light records and geometry that the active backend consumes.

## Material calibration

Smoke and hard surfaces use the [neutral calibration ramp](../core/calibration.blood). Named chromatic samples retain explicit tests for blue glass, red lacquer, fire and warm light. Input colors use packed sRGB. Shading uses linear RGB. Rig tints pass through the same transfer function.

Run `blood test pkg/render` for scene assembly and reference checks. On Windows, hardware pair rendering is opt-in through `FLOKI_RENDER_GPU` with `vulkan` or `d3d12`. The [Vulkan setup](../gpu/vulkan/README.md) describes the separate driver build.
