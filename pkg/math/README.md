# Geometry and cameras

The [vector types](math.blood) use double precision. `axis_angle` takes radians and uses `std.f64.sin_cos` on the half angle to construct its quaternion. Use `Vec3.is_finite()` to check all three coordinates at an input boundary. A finite vector can still have zero length. Call `normalized()` when a direction is required and handle its error.

[Camera matrices](camera.blood) store rows and multiply column vectors. The view looks down negative Z. Supply a vertical field of view in radians to `perspective`. Depth runs from zero to one. `project_point` returns normalized coordinates with a top-left origin and keeps offscreen coordinates for measurement.

`reproject_vertical_vframe` takes the horizontal anchor in the master image and a field-of-view increase in degrees. The resulting 9:16 lens keeps the anchor ray centered. Both lenses use the same world pose.

Run `blood --frozen test pkg/math` to check vector limits, camera projection and interpolation.
