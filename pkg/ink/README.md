# Floki ink

Use `chart(scope, key)` with a permanent instance name and an unambiguous anatomical part, asset and chart name. The result preserves both words of `floki_core.StableId.named(.Submesh, scope, key)`. Keep camera and triangle order out of the name.

Collect the fitted primitive ranges, then call [Vis3dScene.bind_surfaces](../visibility/surface.blood) once. A [BoundPath](binding.blood) retains its rest coordinates, oriented tangent frame, material, local order and coverage role. Lower it with `path.tag(scene.surfaces)` and preserve local paint order. Use `Mark.Screen` only for intentional screen artwork. A detached physical path, singular frame or mismatched material fails before rasterization.

Run `blood --frozen test pkg/ink pkg/visibility` for the CPU contract. Device validation requires a renderer with a leased hardware backend.
