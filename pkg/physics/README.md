# Physics

[WorldSolver](world_solver.blood) advances the state of one room at 240 Hz. Use `WorldSolver.for_scene(room, seed)` to select the same grid footprint as the CLI. Use `for_room` when the caller owns the cell size. Time advances in integer ticks. The [strand solver](hair.blood) computes both components of an angular step with `std.f64.sin_cos` and normalizes the composed rotation. The shot on the right owns a cut.

Call `preflight_directives(world)` on a validated manifest before processing a job. It checks every part in shot order and prepares each room's forcing inputs without advancing time. This catches inputs even in shots shorter than one tick. Replay validates the selected interval and leaves other rooms to their own solvers.

| Input | Room solver behavior |
| --- | --- |
| Wind and rain | Act on the room footprint. Wind can affect the field without emitting particles. |
| Smoke, fire and fluid | Resolve sources against the current shot's actors and the authored props in its room. A source from another room or a different shot cannot stand in for a missing ID. |
| Cloth, hair, contact and fracture | Return `Unsupported` until the manifest can supply the bindings for each solver. The report includes part, shot, set, start time in nanoseconds, directive index, kind and target. A zero strength still requires a recognized binding. |

Run `blood test pkg/physics/world_directive_tests.blood` for preflight, cut boundaries, target scope and unchanged checkpoints after rejection.

## Release welded bodies at 240 Hz

Use the [release solver](release.blood) alongside the room solver when the caller can supply rigid bodies, welds and measured loads. A manifest fracture declaration alone does not provide these bindings. Keep the two solvers on the same tick and store their checkpoints separately.

1. Give each [rigid body](release_body.blood) a stable ID, mass in kilograms, inertia about its centre of mass, world pose and velocities. Count each mass once. Use `locked_to` to initialize a weld. A moving hinge can supply its solved velocity directly or use `hinged_to` once. For a fractured sheet, `Shard.rigid_body(id)` retains the solved velocities and product of inertia.
2. Call `ReleaseSolver.new(clock, origin, move bodies, move bonds)` with a fixed world origin and an input revision. Each bond joins two body IDs and locates its anchor in the first body's local frame.
3. Pass one `BondDrive` per intact weld to `step(clock, drives, environment)`. [Section loads](release_stress.blood) use tension along local X and shear in YZ. `BondReading.from_constraint` converts measured impulses to loads. A kick is a separate, new impulse. A reaction gives opposite impulses at one world point. An external kick contributes to the momentum balance. The default environment is vacuum with zero gravity.
4. Consume each report once. A cut at the end of a tick belongs to the next tick at fraction zero. Use `event.time.time_ns()` for the absolute event time. Simultaneous events share the states before and after the cuts and appear in bond ID order. Fracture work is measured in joules.
5. Save `solver.encode()` at a tick boundary. [Restore](release_checkpoint.blood) with `ReleaseSolver.restore(bytes, expectedClock)`. Use `replay(report, drives, environment)` to check the entire record before advancing. Stale clocks, malformed inputs and mismatches leave the solver unchanged.

Run `blood --frozen test pkg/physics/release_station_tests.blood --engine native` for a two-panel example. At 4 seconds the two cuts land on physics tick 960, frame 120 at 30 fps and sample 192000 at 48 kHz. The test restores both sides of the cut and checks identical checkpoint bytes at tick 1920.

## Sample sparse signed distances

Create an [`SdfAtlas`](atlas.blood) from an origin, cell spacing and band in metres. The origin is the position of voxel zero. The default window contains 1,024 samples along each axis, from -512 inclusive to 512 exclusive. At most 65,536 bricks can be resident. Each brick owns eight samples along each axis plus a halo one sample thick.

1. Bake a distance function, fill a brick or write individual samples. Signed values outside the band are clamped. Constant inactive bricks retain their sign without a resident payload. A write beyond the resident budget fails before changing the atlas.
2. Call `exchange_halos()` after the edits. [Sampling](atlas_sampling.blood) refuses stale data. Missing donors outside the window contribute positive band. Queries outside the window fail.
3. Call `sample(point)` for the trilinear distance and world-space gradient. A clipped or flat region can have zero gradient. Check before normalizing.

For a snapshot, traverse `next_tile` in order, keep the specification and copy each core with `read_brick`. The linear index is `x + 8*z + 64*y`. Rebuild halos on restore. Pool slots are transient. For an atomic multi-brick edit, publish a second atlas only after the entire update succeeds.

Run `blood test pkg/physics/atlas_tests.blood` for capacity, signs, halo exchange, interpolation and rollback checks. The two-generation payload and directory budget at full expansion is 528 MiB before allocator overhead. This is a layout calculation. The checkerboard test exercises the resident limit with compact bricks.

For a point on a layered midsurface, [`atlas.contact(point, material)`](atlas_contact.blood) subtracts the [inner offset and thickness](contact.blood) from the signed distance. Outside the barrier zone it returns no contact. Inside, it returns the signed gap, normalized gradient and barrier response. Penetration has infinite barrier energy and needs a solver correction. The call refuses insufficient bands, saturated interiors and unresolvable normals. It is a point sample, so use a separate swept test for moving features.

## Exchange water with a local FLIP window

Use [FlipWindow](flip.blood) for a bounded 3D pool. The [liquid guide](../../docs/fluid.md) covers the particle budget, signed distance fields, moving wet surfaces and offline compute passes. This CPU example transfers 0.0625 m³ from a room sheet and advances both owners by one tick. Run it in a Blood test or function that propagates `floki_core.FlokiError`.

```blood
let zero = floki_math.vec3(0.0, 0.0, 0.0)
let grid = floki_physics.GridSpec { origin: zero, width: 2, height: 2, depth: 1, cell: 0.5 }
let spec = floki_physics.FlipSpec { grid, particle_limit: 8 }
let room = floki_physics.WorldSolver.new(grid, floki_core.Seed { state: 17 })?
let pool = floki_physics.FlipWindow.new(spec, room.tick)?
room.fluid.deposit(grid.center(0), 0.125, zero)?
let moved = pool.exchange(mut room.fluid, 0, .IntoWindow, 0.0625)?
assert moved.retained == 0.0 && room.fluid.volume() == 0.0625
let step = pool.advance(floki_math.vec3(0.0, -floki_physics.GRAVITY, 0.0))?
room.advance_to(step.tick, [])?
step.balance.verify()?
let saved = room.checkpoint()
let resumed = floki_physics.FlipWindow.restore(spec, saved.tick, pool.checkpoint())?
assert resumed.tick() == 1 && step.end_ns == 4166666
```

Save the room and liquid records together at the same tick. Restore the room with `floki_physics.WorldSolver.restore(saved)`. Keep both previous records until both advances succeed. The caller schedules each 240 Hz tick and supplies total acceleration. The room checkpoint does not contain the liquid window.
