# Physics

`floki_physics` advances room-scale 240 Hz solvers in Pure Blood: room wind/rain/fluid, capillary drops and wet wicks, Cinder and Spindrift study solvers, welded rigid-body release, sparse `SdfAtlas` fields, local FLIP liquid windows, sparse pyro gas/volumes, coupled textiles, and the unified `RoomEffects` tick.

- **Capabilities (`package.blood`):** `caps: []` (`test_caps: [.Fs]`).
- **Dependencies:** `floki_core`, `floki_math`, `floki_cloth_xpbd`, `floki_graph`.
- **Canonical guides:** [fluid](../../docs/fluid.md), [volumes](../../docs/volumes.md), [direct compute](../../docs/direct-compute.md), [Patina](../../docs/patina.md), [Cinder](../../docs/cinder.md), [Spindrift](../../docs/spindrift.md), [Kestrel station](../../docs/station.md), [cloth XPBD](../cloth_xpbd/README.md).

## Module map

| Area | Modules | Purpose |
| --- | --- | --- |
| Room solver and core | [`world_solver.blood`](world_solver.blood), [`simulation.blood`](simulation.blood), [`fluid.blood`](fluid.blood), [`cloth.blood`](cloth.blood), [`cloth_xpbd_bridge.blood`](cloth_xpbd_bridge.blood), [`hair.blood`](hair.blood), [`contact.blood`](contact.blood), [`fracture.blood`](fracture.blood), [`thermal.blood`](thermal.blood), [`weather.blood`](weather.blood) | 240 Hz `WorldSolver`, `preflight_directives`, shared primitives, `floki_cloth_xpbd` 0-ULP bridge |
| Drops, wicks, studies | [`capillary.blood`](capillary.blood), [`drop_sheet.blood`](drop_sheet.blood), [`wick.blood`](wick.blood), [`studies/cinder/vent.blood`](studies/cinder/vent.blood), [`studies/cinder/spark.blood`](studies/cinder/spark.blood), [`studies/spindrift/breaker.blood`](studies/spindrift/breaker.blood), [`studies/spindrift/air.blood`](studies/spindrift/air.blood) | `DropImpact.waves`/`spread`, `wick`, `CinderVent` plume/sparks/afterglow, `Spindrift` breaker and air pockets |
| Welded body release | [`release/solver.blood`](release/solver.blood), [`release/body.blood`](release/body.blood), [`release/stress.blood`](release/stress.blood), [`release/islands.blood`](release/islands.blood), [`release/checkpoint.blood`](release/checkpoint.blood) | 240 Hz `ReleaseSolver`, tension/shear weld failure, momentum-preserving release events, checkpoint replay |
| Sparse SDF atlas | [`atlas/sdf.blood`](atlas/sdf.blood), [`atlas/sampling.blood`](atlas/sampling.blood), [`atlas/contact.blood`](atlas/contact.blood) | Brick-sparse 8x8x8 `SdfAtlas`, halo exchange, layered midsurface barrier contact |
| Local FLIP window | [`flip/window.blood`](flip/window.blood), [`flip/step.blood`](flip/step.blood), [`flip/exchange.blood`](flip/exchange.blood), [`flip/mac.blood`](flip/mac.blood), [`flip/pressure.blood`](flip/pressure.blood), [`flip/transport.blood`](flip/transport.blood), [`flip/checkpoint.blood`](flip/checkpoint.blood), [`flip/dispatch.blood`](flip/dispatch.blood), [`flip/kernels.blood`](flip/kernels.blood) | Bounded 3D `FlipWindow`, conservative sheet/window exchange, MAC pressure, checkpoints, GPU dispatch |
| Sparse pyro volumes | [`pyro/solver.blood`](pyro/solver.blood), [`pyro/step.blood`](pyro/step.blood), [`pyro/volume.blood`](pyro/volume.blood), [`pyro/ray.blood`](pyro/ray.blood), [`pyro/thermal.blood`](pyro/thermal.blood), [`pyro/checkpoint.blood`](pyro/checkpoint.blood), [`pyro/dispatch.blood`](pyro/dispatch.blood), [`pyro/kernels.blood`](pyro/kernels.blood) | 240 Hz `Pyro` combustion/smoke, majorant-checked scalar & incandescent XYZ volume snapshots, checkpoints |
| Textiles and room tick | [`textile/solver.blood`](textile/solver.blood), [`textile/step.blood`](textile/step.blood), [`textile/spray.blood`](textile/spray.blood), [`textile/water.blood`](textile/water.blood), [`textile/contact.blood`](textile/contact.blood), [`textile/strands.blood`](textile/strands.blood), [`textile/checkpoint.blood`](textile/checkpoint.blood), [`strand/guide.blood`](strand/guide.blood), [`strand/clump.blood`](strand/clump.blood), [`room/effects.blood`](room/effects.blood) | `TextileSolver` cloth/hair coupling, spray/water mass/spin transfer, wet clumping, atomic `RoomEffects` tick |

## Room solver and manifest directives

[`WorldSolver`](world_solver.blood) advances one room on integer 240 Hz ticks (`for_scene` matches the CLI footprint; `for_room` uses caller cell size). The shot on the right owns a cut. Always call `preflight_directives(world)` before stepping so even sub-tick shots are checked:

| Directive class | `WorldSolver` behavior |
| --- | --- |
| Wind and rain | Act on the room footprint (wind can drive the field without particles). |
| Smoke, fire, fluid | Resolve sources against the current shot's actors and room props only; missing IDs fail. |
| Cloth, hair, contact, fracture | Return `Unsupported` (part, shot, set, timestamp, kind, target) until explicit solver bindings exist, even at zero strength. |

## Core solver contracts

- **Drops, wicks, and studies:** [`DropImpact.waves`](capillary.blood) and [`DropImpact.spread`](drop_sheet.blood) compute capillary profiles and glass-strike rim weights ([Patina](../../docs/patina.md)) driving [`wick.blood`](wick.blood). [`CinderVent`](studies/cinder/vent.blood) models oxygen-limited combustion, `sparks`, and 280 ms `cinder_afterglow` ([Cinder](../../docs/cinder.md)). [`Spindrift.Breaker`](studies/spindrift/breaker.blood) solves a 240 Hz shoreward wave transect and surfacing air pockets ([Spindrift](../../docs/spindrift.md)).
- **Welded release ([`release/solver.blood`](release/solver.blood)):** Runs on the same 240 Hz clock as `WorldSolver` with separate checkpoints (`encode`/`restore`/`replay`). Tests local-X tension and YZ shear in [`release/stress.blood`](release/stress.blood); cuts at tick end land on the next tick at fraction zero in bond ID order. Stale clocks or bad replays leave state untouched.
- **Sparse SDF atlas ([`atlas/sdf.blood`](atlas/sdf.blood)):** Default `[-512, 512)^3` window, up to 65,536 8x8x8 bricks + 1-voxel halo (528 MiB two-generation ceiling). Call `exchange_halos()` after edits; [`atlas/sampling.blood`](atlas/sampling.blood) refuses stale halos. [`atlas.contact`](atlas/contact.blood) is point-sampled (use swept tests for moving features).
- **Local FLIP window ([`flip/window.blood`](flip/window.blood)):** Moves water conservatively via `pool.exchange(mut room.fluid, col, dir, vol)` before advancing both solvers at 240 Hz and checking `step.balance.verify()`. Store/restore room and FLIP checkpoints together ([fluid guide](../../docs/fluid.md), [`flip/exchange_tests.blood`](flip/exchange_tests.blood)).
- **Sparse pyro ([`pyro/solver.blood`](pyro/solver.blood), [`pyro/volume.blood`](pyro/volume.blood)):** Advances 1/240 s against an `SdfAtlas`, sources, and `PyroWall` thermal contacts (separate checkpoint). Capture immutable `volume(optics)` or `incandescent_volume(optics)` (Planck XYZ converted to AP1 once in [`../render/transport/sim_volume.blood`](../render/transport/sim_volume.blood)) to share across cameras. `set_majorants` rejects under-bounding tables without mutation; composite as `beam.emission + beam.transmittance * background`. See [volumes guide](../../docs/volumes.md), [`pyro/solver_tests.blood`](pyro/solver_tests.blood), and [`pyro/thermal_tests.blood`](pyro/thermal_tests.blood).
- **Textiles and shared room tick ([`textile/solver.blood`](textile/solver.blood), [`room/effects.blood`](room/effects.blood)):** `TextileSolver` couples cloth panels and hair guides (`Strand.from_guide`, wet `bind_clump`, transactional rollback). [`step_spray`](textile/spray.blood) consumes touching drops at tick boundaries in ascending node order, recording mass, momentum, and `spin` for the liquid angular-momentum ledger; [`cloth_xpbd_bridge.blood`](cloth_xpbd_bridge.blood) bridges 0-ULP GPU cloth. `RoomEffects` commits spray pickup -> FLIP exchange -> FLIP & room advance -> transactional pyro on one atomic 240 Hz boundary (preserving all four states on rejection or error; see [`room/effects_tests.blood`](room/effects_tests.blood)).

## Verification

Run from the workspace root (manifest replay and directive tests construct `floki_graph.calibration_studio()` in memory):

```sh
blood --frozen test pkg/physics
blood --frozen test pkg/physics/world_directive_tests.blood pkg/physics/atlas/sdf_tests.blood
blood --frozen test pkg/physics/release/station_tests.blood pkg/physics/textile/spray_tests.blood --engine native
blood --frozen test pkg/physics/studies/cinder/vent_tests.blood pkg/physics/studies/cinder/spark_tests.blood --engine native
blood --frozen test pkg/physics/studies/spindrift/breaker_tests.blood
```
