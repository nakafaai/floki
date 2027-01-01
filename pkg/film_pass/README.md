# Shared film passes

The [Metal recorder](../film_metal/README.md) and [Direct3D recorder](../film_gpu/README.md) share the [scene scissors, turbulence tables and stitch frequencies](scene.blood), [entry names](kernels.blood) and [contact shading program](contact.blood). These pure operations depend on ink and visibility. They have no device bindings.

[Vis3dTiming](evidence.blood) reports visibility and ink GPU time in nanoseconds, ray-query activation and triangle count. To inspect sample evidence, use the recorder's `visibility_counts` call with the original surface table. It returns `VisibilityCounts` for all four lanes of every pixel. The shared strip reader verifies the plane sizes and table digest before counting paint, misses, ambiguities and inconsistent witnesses. It processes at most 64 rows at a time in each recorder.

Run `blood --frozen test pkg/film_pass pkg/film_gpu/film_gpu_tests.blood --engine native` to check scene math, evidence and shader entries without a device.
