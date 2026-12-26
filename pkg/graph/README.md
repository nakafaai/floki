# Procedural geometry and stages

## Construct a solid

Use [`extrude`](extrude.blood) to turn a counterclockwise, convex profile into an indexed solid. [`box_mesh`](extrude.blood) accepts room slabs and boxes. Positions use metres. Each [mesh](mesh.blood) stores logical point and face identifiers, origin IDs, point weights, per-face styles and per-corner UVs and creases. Moving a profile knot keeps its logical identity.

[`clip_mesh`](cut.blood) intersects the solid with a plane, interpolates split edges and creates a sealed cap with its own face style. The supported profile is a convex cut with one rim. Open, orphaned or misoriented geometry fails validation.

`GraphId.from_stable` and `GraphId.stable` preserve both 64-bit words across the graph boundary. A [geometry binding](binding.blood) carries the provider ID, mesh ID, bounds and content digest. Use the digest when checking an exact revision. Vertex and GPU buffer indices can change when a mesh is rebuilt.

Run `blood test pkg/graph/mesh_tests.blood` for geometry validation, material transfer, placement and cut volume.
