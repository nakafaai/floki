# Physics

[WorldSolver](world_solver.blood) advances the state of one room at 240 Hz. Use `WorldSolver.for_scene(room, seed)` to select the same grid footprint as the CLI. Use `for_room` when the caller owns the cell size. Time advances in integer ticks. The shot on the right owns a cut.

Call `preflight_directives(world)` on a validated manifest before processing a job. It checks every part in shot order and prepares each room's forcing inputs without advancing time. This catches inputs even in shots shorter than one tick. Replay validates the selected interval and leaves other rooms to their own solvers.

| Input | Room solver behavior |
| --- | --- |
| Wind and rain | Act on the room footprint. Wind can affect the field without emitting particles. |
| Smoke, fire and fluid | Resolve sources against the current shot's actors and the authored props in its room. A source from another room or a different shot cannot stand in for a missing ID. |
| Cloth, hair, contact and fracture | Return `Unsupported` until the manifest can supply the bindings for each solver. The report includes part, shot, set, start time in nanoseconds, directive index, kind and target. A zero strength still requires a recognized binding. |

Run `blood test pkg/physics/world_directive_tests.blood` for preflight, cut boundaries, target scope and unchanged checkpoints after rejection.
