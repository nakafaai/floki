# Physics

[WorldSolver](world_solver.blood) advances the state of one room at 240 Hz on the shared [simulation primitives](simulation.blood). Use `WorldSolver.for_scene(room, seed)` to select the same grid footprint as the CLI. Use `for_room` when the caller owns the cell size. Time advances in integer ticks. The [strand solver](hair.blood) computes both components of an angular step with `std.f64.sin_cos` and normalizes the composed rotation. The shot on the right owns a cut.

Call `preflight_directives(world)` on a validated manifest before processing a job. It checks every part in shot order and prepares each room's forcing inputs without advancing time. This catches inputs even in shots shorter than one tick. Replay validates the selected interval and leaves other rooms to their own solvers.

| Input | Room solver behavior |
| --- | --- |
| Wind and rain | Act on the room footprint. Wind can affect the field without emitting particles. |
| Smoke, fire and fluid | Resolve sources against the current shot's actors and the authored props in its room. A source from another room or a different shot cannot stand in for a missing ID. |
| Cloth, hair, contact and fracture | Return `Unsupported` until the manifest can supply the bindings for each solver. The report includes part, shot, set, start time in nanoseconds, directive index, kind and target. A zero strength still requires a recognized binding. |

Run `blood test pkg/physics/world_directive_tests.blood` for preflight, cut boundaries, target scope and unchanged checkpoints after rejection.

## Simulate a drop and a wet wick

The [capillary solver](capillary.blood) propagates a localized impact across a finite water depth. Pass metres and seconds to `DropImpact.waves` and sample its profile by radial distance. `SplashBead.downward` returns the later crossing of a horizontal plane. Use that time and the arriving mass to drive the [wick source](wick.blood). Check the energy budget across unburned fuel, heat, vaporization, radiation and cooling.

For a drop striking a flat glass surface, use [`DropImpact.spread`](drop_sheet.blood). Supply absolute seconds and the radius of a sphere with the water still attached. The output gives the circular contact radius, the height of a cap enclosing that volume, the Weber number, capillary time and a weight for the temporary rim. The model assumes a normal strike on a smooth surface. [Patina](../../docs/patina.md) uses the weight to redistribute water in the moving mesh.

## Follow smoke from a split log

The [Cinder vent model](studies/cinder/vent.blood) tracks oxygen-limited combustion, soot, heat loss and buoyant transport in metres at 240 Hz. Sample `CinderVent.plume(seconds)` at a shutter time from 0 through 5. The first parcel is at the vent and the remaining parcels are ordered by age. Air entrainment changes with the passing eddies. Look for blue emission near fresh fuel and stronger soot emission as the reaction develops. Run `blood --frozen test pkg/physics/studies/cinder/vent_tests.blood --engine native` to check conservation and replay.

For [airborne flakes](studies/cinder/spark.blood), pass a stable `floki_core.Seed` to `CinderVent.sparks`. The two-stage pressure release sets the distribution of launch times. The flight model applies quadratic drag, gravity, surface oxidation and heat loss through both faces. Run `blood --frozen test pkg/physics/studies/cinder/spark_tests.blood --engine native` to check the cluster and the fractional final step.

`cinder_afterglow(seconds)` integrates the fraction of the pressure pulse still heating nearby coals. The model uses a 280 ms cooling time. The [reference test](studies/cinder/vent_tests.blood) compares the closed form with a sum of individual heat deposits.

## Follow a breaking wave across a sill

[Spindrift](studies/spindrift/breaker.blood) solves one shoreward transect at 240 Hz. Build `floki_physics.spindrift.Breaker.solve()?` once and sample `at(z, seconds)` for the elevation above still water and the signed current in metres per second. Positive velocity points toward the rock wall. The strongest jet reaches its ballistic apex at 2 seconds. Run `blood --frozen test pkg/physics/studies/spindrift/breaker_tests.blood` for the still lake, open boundary and return flow.

[Air pockets](studies/spindrift/air.blood) use the same local clock and current. `Pocket.surfaced(age)` gives the fraction of the bubble volume that has emerged on its return. The [shot guide](../../docs/spindrift.md) describes the water surface, optical boundaries and film inputs.

## Release welded bodies at 240 Hz

Use the [release solver](release/solver.blood) alongside the room solver when the caller can supply rigid bodies, welds and measured loads. A manifest fracture declaration alone does not provide these bindings. Keep the two solvers on the same tick and store their checkpoints separately.

1. Give each [rigid body](release/body.blood) a stable ID, mass in kilograms, inertia about its centre of mass, world pose and velocities. Count each mass once. Use `locked_to` to initialize a weld. A moving hinge can supply its solved velocity directly or use `hinged_to` once. For a fractured sheet, `Shard.rigid_body(id)` retains the solved velocities and product of inertia.
2. Call `ReleaseSolver.new(clock, origin, move bodies, move bonds)` with a fixed world origin and an input revision. Each bond joins two body IDs and locates its anchor in the first body's local frame.
3. Pass one `BondDrive` per intact weld to `step(clock, drives, environment)`. [Section loads](release/stress.blood) use tension along local X and shear in YZ. `BondReading.from_constraint` converts measured impulses to loads. A kick is a separate, new impulse. A reaction gives opposite impulses at one world point. An external kick contributes to the momentum balance. The default environment is vacuum with zero gravity.
4. Consume each report once. A cut at the end of a tick belongs to the next tick at fraction zero. Use `event.time.time_ns()` for the absolute event time. Simultaneous events share the states before and after the cuts and appear in bond ID order. Fracture work is measured in joules.
5. Save `solver.encode()` at a tick boundary. [Restore](release/checkpoint.blood) with `ReleaseSolver.restore(bytes, expectedClock)`. Use `replay(report, drives, environment)` to check the entire record before advancing. Stale clocks, malformed inputs and mismatches leave the solver unchanged.

Run `blood --frozen test pkg/physics/release/station_tests.blood --engine native` for a two-panel example. At 4 seconds the two cuts land on physics tick 960, frame 120 at 30 fps and sample 192000 at 48 kHz. The test restores both sides of the cut and checks identical checkpoint bytes at tick 1920.

## Sample sparse signed distances

Create an [`SdfAtlas`](atlas/sdf.blood) from an origin, cell spacing and band in metres. The origin is the position of voxel zero. The default window contains 1,024 samples along each axis, from -512 inclusive to 512 exclusive. At most 65,536 bricks can be resident. Each brick owns eight samples along each axis plus a halo one sample thick.

1. Bake a distance function, fill a brick or write individual samples. Signed values outside the band are clamped. Constant inactive bricks retain their sign without a resident payload. A write beyond the resident budget fails before changing the atlas.
2. Call `exchange_halos()` after the edits. [Sampling](atlas/sampling.blood) refuses stale data. Missing donors outside the window contribute positive band. Queries outside the window fail.
3. Call `sample(point)` for the trilinear distance and world-space gradient. A clipped or flat region can have zero gradient. Check before normalizing.

For a snapshot, traverse `next_tile` in order, keep the specification and copy each core with `read_brick`. The linear index is `x + 8*z + 64*y`. Rebuild halos on restore. Pool slots are transient. For an atomic multi-brick edit, publish a second atlas only after the entire update succeeds.

Run `blood test pkg/physics/atlas/sdf_tests.blood` for capacity, signs, halo exchange, interpolation and rollback checks. The two-generation payload and directory budget at full expansion is 528 MiB before allocator overhead. This is a layout calculation. The checkerboard test exercises the resident limit with compact bricks.

For a point on a layered midsurface, [`atlas.contact(point, material)`](atlas/contact.blood) subtracts the [inner offset and thickness](contact.blood) from the signed distance. Outside the barrier zone it returns no contact. Inside, it returns the signed gap, normalized gradient and barrier response. Penetration has infinite barrier energy and needs a solver correction. The call refuses insufficient bands, saturated interiors and unresolvable normals. It is a point sample, so use a separate swept test for moving features.

## Exchange water with a local FLIP window

Use [FlipWindow](flip/window.blood) for a bounded 3D pool. The [liquid guide](../../docs/fluid.md) covers the particle budget, signed distance fields, moving wet surfaces and offline compute passes. This CPU example transfers 0.0625 m³ from a room sheet and advances both owners by one tick. Run it in a Blood test or function that propagates `floki_core.FlokiError`.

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

## Trace a pulse of burning gas

Use [Pyro](pyro/solver.blood) alongside the room solver when you have an obstacle atlas, a source schedule and thermal contacts. Each call to `step` advances 1/240 second. Take a [volume snapshot](../../docs/volumes.md) after the step and share it across cameras. Save the gas checkpoint separately from the room checkpoint.

For a thermal grid, call `pyro.incandescent_volume(optics)?` and read each signed lattice site with [thermal_cell](pyro/volume.blood). The pair contains extinction in inverse metres and the Planck-weighted XYZ emission coefficient before filtering. The [simulation benchmark](../render/transport/sim_volume.blood) converts each donor to AP1 once. A scalar snapshot cannot supply thermal color.

This test uses the public API from a package that depends on `floki_physics` and `floki_math`. Save it as `pkg/cinema/pyro_pulse_tests.blood` and run `blood --frozen test pkg/cinema/pyro_pulse_tests.blood --engine native` from the workspace root.

```blood
namespace floki_cinema

test "one fuel pulse warms a wall and leaves a quarter metre of smoke" {
    let origin = floki_math.vec3(0.0, 0.0, 0.0)
    let atlas = floki_physics.SdfAtlas.new(floki_physics.AtlasSpec {
        origin, cell: 0.25, band: 0.5, radius: 2, brick_limit: 64
    })?
    atlas.write_voxel(0, -1, 0, -0.25)?
    let air = floki_physics.PyroSite { x: 0, y: 0, z: 0 }
    let gas = floki_physics.Pyro.new(atlas, floki_physics.PyroConfig {
        gravity: 0.0, cooling: 0.0, burn_rate: 240.0, smoke_yield: 1.0, heat_per_kg: 10000.0
    })?
    gas.attach(atlas, floki_physics.PyroWall {
        solid: floki_physics.PyroSite { x: 0, y: -1, z: 0 }, air,
        capacity: 20.0, conductance: 100.0
    })?
    let sources = [floki_physics.PyroSource {
        id: 1, site: air, stop: 1, fuel_rate: 240.0,
        heat_rate: 300.0 * floki_physics.PYRO_CAPACITY / floki_physics.DT
    }]
    let first = gas.step(atlas, sources)?
    assert first.burned == 0.015625 && first.after.fuel == 0.0
    assert first.wall_transfer > 0.0 && first.after.wall == first.wall_transfer
    let volume = gas.volume(floki_physics.PyroOptics { extinction: 8.0, filter: .Cell })?
    let bounds = volume.majorants()
    bounds[0].extinction = 7.0
    assert (try volume.set_majorants(bounds)).is_err()
    let ray = floki_math.Ray { origin, direction: floki_math.vec3(1.0, 0.0, 0.0) }
    let beam = volume.integrate(ray, 0.25)?
    assert std.f64.abs(beam.transmittance - std.f64.exp(-2.0)) < 1e-12
    assert beam.emission > 0.0
    assert gas.step(atlas, sources)?.burned == 0.0
    assert gas.tick() == 2 && volume.tick() == 1
}
```

The pulse burns 0.015625 kg in one cell. At a smoke yield of one, the density is 1 kg/m³. The extinction is 8 m⁻¹, so a bound of 7 m⁻¹ fails and the original table stays in force. Over 0.25 m the optical depth is 2. Composite the result as `beam.emission + beam.transmittance * background`. Clip each ray at the nearest opaque surface.

For [thermal source color](../../docs/volumes.md#preserve-the-color-of-a-flame), build `gas.incandescent_volume(optics)?` after the step. The snapshot integrates temperature-dependent XYZ and keeps the original scalar energy ledger. [Fire controls](pyro/thermal_tests.blood) compare two temperatures in both ray directions.

## Cloth and hair at 240 Hz

[TextileSolver](textile/solver.blood) advances cloth panels and hair guides together in world space. Use metres, seconds, kilograms and radians. Bind a revision to the topology, materials and input streams. Keep the solver beside the room solver on the same integer tick. The room manifest still needs explicit bindings for textile directives.

### Catch a spray drop as cloth lands

This example starts at three seconds, frame 90 at 30 fps and sample 144000 at 48 kHz. A panel catches one drop at vertex 100 and hits the floor during the next tick. The room advances only after the textile step succeeds.

```blood
test "a spray drop wets the landing panel at tick 720" {
    let grid = floki_physics.GridSpec {
        origin: floki_math.vec3(-0.5, 0.0, -0.5), cell: 0.25, width: 4, height: 8, depth: 4,
    }
    let room = floki_physics.WorldSolver.new(grid, floki_core.Seed { state: 47 })?
    room.advance_to(720, [])?
    let corner = floki_math.vec3(0.0, 0.0023, 0.0)
    let panel = floki_physics.Cloth.grid(corner, floki_math.vec3(0.1, 0.0, 0.0),
        floki_math.vec3(0.0, 0.0, 0.1), 2, 2, floki_physics.ContactMaterial { thickness: 0.002 })?
    let fall = floki_math.vec3(0.0, -0.25, 0.0)
    for node in mut panel.nodes { node.velocity = fall }
    room.fluid.pour(corner, fall, 1e-8)?
    let clock = floki_physics.TextileClock { revision: 1, tick: room.tick }
    let solver = floki_physics.TextileSolver.new(clock, 100, [panel], [])?
    let hit = floki_physics.TextilePickup { node_id: 100, spray_id: room.fluid.spray[0].id }
    let scene = floki_physics.ContactScene { bodies: [] }
    let drive = solver.drive()
    let report = solver.step_spray(move drive, scene, mut room, [hit])?
    assert report.accepted && report.contacts.contacts > 0
    assert room.fluid.spray.is_empty() && report.reactions.len() == 1
    assert std.f64.abs(solver.water_mass(100)? - 0.00001) < 1e-16
    room.advance_to(report.clock.tick, [])?
    assert room.tick == 721 && room.tick == solver.clock().tick
}
```

[step_spray](textile/spray.blood) takes whole drops already touching a free vertex at the opening boundary. Supply unique spray IDs in increasing node ID order and leave the drive's loads empty. The solver checks the sum of the vertex and drop radii. Use a separate collision query for drops that arrive between boundaries.

On acceptance the room loses the selected drops. Each reaction records the mass and momentum already removed at the drop centre. Keep the remaining `spin` in the angular momentum ledger. Point particles cannot store it. For an off-centre pickup the total angular impulse about the origin is `point.cross(momentum).add(spin)`.

### Bind, step and replay

- Build panels with `Cloth.grid` or `Cloth.garment` and mark pins before binding. Use `Strand.new` or import equally spaced [guide points](strand/guide.blood) with `Strand.from_guide` and a material director. Attach kinematic tips at bind time. Reserve consecutive IDs for panel vertices followed by guide vertices. Face indices address `nodes()`.
- Use [bind_volume](textile/volume.blood) for signed tetrahedra between noncoplanar panel nodes. Use [bind_clump](textile/strands.blood) (backed by [clump constraints](strand/clump.blood)) for a tension link that acts only when both guides are wet. Each surface contributes its own half-thickness to [contact separation](textile/contact.blood).
- Start each [step](textile/step.blood) with `drive()`. Update world pin targets and scalp rotations. Provide both endpoints of moving obstacles in `ContactScene`. A successful solve advances one tick. On rejection the solver keeps the opening state and emits no reactions or support impulse. Inspect `accepted` even if contacts converged.
- For arbitrary [water transfers](textile/water.blood), use `step` with at most one load per free vertex in increasing ID order. Absorption takes cubic metres at the donor velocity. Drainage leaves at the node velocity before any separate impulse. Apply each accepted reaction once to the liquid ledger, including signed kilograms, momentum and spin. Keep attached mass out of that ledger. Wetness saturates at the dry mass.
- Share [primitives and strand samples](textile/strands.blood) ([angle records](strand/samples.blood)) and `follow()` across cameras. Followers interpolate matched guides and have no independent collisions. Save `encode()` beside the room checkpoint at a common boundary. [Restore](textile/checkpoint.blood) against the original bindings and expected revision and tick.

Run `blood --frozen test pkg/physics/textile/spray_tests.blood --engine native` for a simultaneous panel and guide pickup, swept contact, runoff, rollback and byte-exact replay. The [motion tests](textile/motion_tests.blood) cover 2,400 ticks with a rotating shoulder and a separate two-layer drape.

For deterministic graph-colored 0-ULP GPU compute cloth XPBD batches, `floki_physics` imports [`floki_cloth_xpbd`](../cloth_xpbd/README.md) via the [cloth XPBD bridge](cloth_xpbd_bridge.blood) and verifies 240 Hz clock, mass, and solver parity in [cloth XPBD parity checks](cloth_xpbd_parity_tests.blood).

## Commit a shared room tick

Use [RoomEffects](room/effects.blood) when a room sheet, a local FLIP window, cloth or guides and a sparse gas domain must agree on one 240 Hz boundary. Construct all four at tick zero or restore the same boundary. Keep the textile revision tied to the input streams, including obstacle geometry. A separate [integration test](room/effects_tests.blood) demonstrates the full setup and replay.

1. Prepare `EffectsDrive` from `effects.textile.drive()`, total liquid acceleration and optional room directives and gas sources. List any opening spray pickups explicitly. Leave textile loads empty for a spray pickup. A `ColumnExchange` can move a requested volume between one aligned sheet column and the window. Any residual stays with the donor. Record the reaction impulse once.
2. Call `effects.step(move drive, contacts, obstacles)?` once per interval. Cloth first consumes touching spray, then the window exchanges water with the sheet. Advance the window and room before the gas solve. A rejected textile solve returns `.Rejected` with diagnostics. Both a rejection and a later error preserve all four opening states. A retry must reuse the opening clock.
3. On `.Advanced`, the gas report identifies the starting tick. The textile and liquid reports identify the new tick. Save the room, window, textile and gas checkpoints together at that boundary. Share the result across cameras. To replay, restore the same bindings, revision, obstacle atlas and tick before calling `step` again.

This CPU path stages copies of the room, liquid and textiles. Allow working memory for those copies in addition to the individual solver budgets. Gas commits last through its own transactional step. The tick coordinates water ownership and time. It does not derive inter-domain heat transfer, infer between-tick spray hits or bind unsupported world directives. Manifest replay and directive preflight tests construct `floki_graph.calibration_studio()` directly in memory.
