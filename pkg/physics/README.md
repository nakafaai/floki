# Physics

[WorldSolver](world_solver.blood) advances the state of one room at 240 Hz. Use `WorldSolver.for_scene(room, seed)` to select the same grid footprint as the CLI. Use `for_room` when the caller owns the cell size. Time advances in integer ticks. The [strand solver](hair.blood) computes both components of an angular step with `std.f64.sin_cos` and normalizes the composed rotation. The shot on the right owns a cut.

Call `preflight_directives(world)` on a validated manifest before processing a job. It checks every part in shot order and prepares each room's forcing inputs without advancing time. This catches inputs even in shots shorter than one tick. Replay validates the selected interval and leaves other rooms to their own solvers.

| Input | Room solver behavior |
| --- | --- |
| Wind and rain | Act on the room footprint. Wind can affect the field without emitting particles. |
| Smoke, fire and fluid | Resolve sources against the current shot's actors and the authored props in its room. A source from another room or a different shot cannot stand in for a missing ID. |
| Cloth, hair, contact and fracture | Return `Unsupported` until the manifest can supply the bindings for each solver. The report includes part, shot, set, start time in nanoseconds, directive index, kind and target. A zero strength still requires a recognized binding. |

Run `blood test pkg/physics/world_directive_tests.blood` for preflight, cut boundaries, target scope and unchanged checkpoints after rejection.

## Sample sparse signed distances

Create an [`SdfAtlas`](atlas.blood) from an origin, cell spacing and band in metres. The origin is the position of voxel zero. The default window contains 1,024 samples along each axis, from -512 inclusive to 512 exclusive. At most 65,536 bricks can be resident. Each brick owns eight samples along each axis plus a halo one sample thick.

1. Bake a distance function, fill a brick or write individual samples. Signed values outside the band are clamped. Constant inactive bricks retain their sign without a resident payload. A write beyond the resident budget fails before changing the atlas.
2. Call `exchange_halos()` after the edits. [Sampling](atlas_sampling.blood) refuses stale data. Missing donors outside the window contribute positive band. Queries outside the window fail.
3. Call `sample(point)` for the trilinear distance and world-space gradient. A clipped or flat region can have zero gradient. Check before normalizing.

For a snapshot, traverse `next_tile` in order, keep the specification and copy each core with `read_brick`. The linear index is `x + 8*z + 64*y`. Rebuild halos on restore. Pool slots are transient. For an atomic multi-brick edit, publish a second atlas only after the entire update succeeds.

Run `blood test pkg/physics/atlas_tests.blood` for capacity, signs, halo exchange, interpolation and rollback checks. The two-generation payload and directory budget at full expansion is 528 MiB before allocator overhead. This is a layout calculation. The checkerboard test exercises the resident limit with compact bricks.

For a point on a layered midsurface, [`atlas.contact(point, material)`](atlas_contact.blood) subtracts the [inner offset and thickness](contact.blood) from the signed distance. Outside the barrier zone it returns no contact. Inside, it returns the signed gap, normalized gradient and barrier response. Penetration has infinite barrier energy and needs a solver correction. The call refuses insufficient bands, saturated interiors and unresolvable normals. It is a point sample, so use a separate swept test for moving features.
