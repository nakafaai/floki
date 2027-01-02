# Wheeled vehicles, aircraft flight dynamics, and Archimedes marine vessels

`floki_vehicle` is a [Layer 4](../../docs/adr/0002-unified-game-cinema-companion.md) Pure Blood library integrating wheeled chassis, fixed-wing aircraft, and marine vessels in double precision (`f64`).

- **Capabilities (`package.blood`):** `caps: []` (zero host capabilities, zero FFI, zero `std.Unsafe`).
- **Dependencies:** `floki_core`, `floki_math`, `floki_rigid` (`world_inertia` / `world_inv_inertia`), `floki_graph`.
- **Coordinate convention:** right-handed Y-up body frame (`+X` forward/nose/bow, `+Y` up/roof/deck, `+Z` right/starboard; `+Z` pitch nose-up, `+X` roll drops right side, `+Y` yaw turns left).
- **Scope:** callers supply `dt`, controls, and ground/wind/water samples (tests cover 240 Hz wheeled and 120/240 Hz flight/marine runs). Tracked vehicles are out of scope; the [game driving controller](../game/interact.blood) maintains its own bicycle model.

## Module map

| Area | Modules | Purpose |
| --- | --- | --- |
| Wheeled vehicles | [`wheeled/tire.blood`](wheeled/tire.blood), [`wheeled/config.blood`](wheeled/config.blood), [`wheeled/presets.blood`](wheeled/presets.blood), [`wheeled/drivetrain.blood`](wheeled/drivetrain.blood), [`wheeled/solver.blood`](wheeled/solver.blood) | Pacejka MF5.2/PAC2002 combined-slip tires, N-wheel suspension/Ackermann/drivetrain/differentials/ABS/TCS/ESC 6-DoF solver |
| GPU wheeled kernel | [`vehicle_kernels.blood`](vehicle_kernels.blood) | Specialized HLSL/Metal `floki_vehicle_step` compute kernels for the V01-V08 240 Hz traction trials |
| Aircraft flight | [`aircraft.blood`](aircraft.blood) | ISA atmosphere, strip/panel aerodynamics with stall & control surfaces, jet/propulsion, cruise trim, 6-DoF RK4 |
| Marine vessels | [`marine/config.blood`](marine/config.blood), [`marine/hydrostatics.blood`](marine/hydrostatics.blood), [`marine/water_mesh.blood`](marine/water_mesh.blood), [`marine/vessel.blood`](marine/vessel.blood) | `WaterSurfaceSample`/`plane_wave`, pontoon & exact submerged-triangle Archimedes buoyancy, shared water-surface triangulation, hydrodynamic resistance |
| Replay identity | [`replay.blood`](replay.blood) | Versioned (v2) little-endian BLAKE3 state digests across all three vehicle domains (normalizing signed zero) |

## Wheeled vehicles and traction trials

- **Pacejka MF5.2 / PAC2002 tires ([`wheeled/tire.blood`](wheeled/tire.blood)):** Computes pure/combined longitudinal and lateral forces (`G_xa`, `G_yk`) with load sensitivity `mu(F_z)`, surface multipliers (`Asphalt`, `WetAsphalt`, `Gravel`, `Snow`, `Ice`), strict friction-ellipse clamping (`<= 1.0`), relaxation-length transient lag, standstill velocity floor, and self-aligning torque `M_z`. Shape factors must lie in `(0, 2]`; axes with `<= 1e-12 N` grip transmit zero combined force. Presets: `sport_asphalt`, `offroad_allterrain`, `drift_street`.
- **N-wheel chassis and drivetrain ([`wheeled/solver.blood`](wheeled/solver.blood), [`wheeled/drivetrain.blood`](wheeled/drivetrain.blood)):** Supports arbitrary wheel topologies (`sport_sedan_4w`, `truck_6x6`, `armored_8x8`, `motorcycle_2w`), asymmetric bump/rebound struts, bump-stops, anti-roll bars, Ackermann steering, piecewise-linear torque curves, coupled clutch + driven-wheel solve, `Open`/`LimitedSlip`/`Locked` differentials, ABS/TCS/ESC, and rolling resistance applied once on the chassis. Rejected steps preserve prior state.
- **V01-V08 traction trials and packed compute kernel ([`vehicle_kernels.blood`](vehicle_kernels.blood)):** Eight 1,200-tick 240 Hz sport-sedan scenarios (launch, dry ABS-off braking, reverse, engine braking, split-mu ice, trail-braking, 7% bank, 200 mm kerb) live in [`../cli/torture/vehicle/trial.blood`](../cli/torture/vehicle/trial.blood) with independent observers in [`../cli/torture/vehicle/metrics.blood`](../cli/torture/vehicle/metrics.blood) and [`../cli/torture/vehicle/reactions.blood`](../cli/torture/vehicle/reactions.blood). `floki_vehicle_step` runs one 64-lane group/tick (lane 0 solves coupled chassis/wheels/clutch) binding per-tick 8-word drive at `t0`/Metal 3, immutable 120-word start state at `t1`/Metal 4, and 1,200 x 120-word output rows (576,000 B) at `u0`/Metal 6 with write barriers between ticks. CPU runs verify exact `f64` digests; binary32 tolerance constants and protocol checks live in [`../cli/torture/vehicle/record.blood`](../cli/torture/vehicle/record.blood), [`../cli/torture/vehicle/device.blood`](../cli/torture/vehicle/device.blood), and [`../cli/torture/vehicle/device_tests.blood`](../cli/torture/vehicle/device_tests.blood).

## Aircraft aerodynamics and 6-DoF RK4

[`aircraft.blood`](aircraft.blood) models troposphere/lower-stratosphere `isa_air_density`, panel local velocity `v_cm + omega x r_cp - v_wind`, exact `atan2(-v_up, v_forward)` AoA, `2*pi` linear lift transitioning smoothly into post-stall `sin(2*alpha)`, induced + parasitic drag, aileron/elevator/rudder/flap deflections, altitude-lapsed jet/constant-power propulsion, and RK4 6-DoF integration with quaternion renormalization.

`compute_level_trim` refines pitch, elevator, and throttle in still air (no lateral controls) and fails unless residual force is within `1e-7 * weight` and torque within `1e-7 * weight * 1 m`. See [`aircraft_tests.blood`](aircraft_tests.blood) for 120/240 Hz stall recovery checks.

## Marine buoyancy and hydrodynamics

[`marine/hydrostatics.blood`](marine/hydrostatics.blood), [`marine/water_mesh.blood`](marine/water_mesh.blood), and [`marine/vessel.blood`](marine/vessel.blood) integrate pontoon cells and closed outward-wound hull meshes against `WaterSurfaceSample` / `plane_wave` fields:

- **Submerged volume:** Fully immersed meshes integrate signed tetrahedra; partially immersed meshes integrate vertical columns against one shared triangulated piecewise-linear water surface (built from 6 samples/triangle via exact orientation predicates in [`marine/water_mesh.blood`](marine/water_mesh.blood)), so raising water above a submerged column adds zero displacement. Mixed pontoon + mesh hulls sum both volumes (keep volumes disjoint).
- **Resistance and propulsion:** Dynamic pressure on leading panels falls back to 3D subtriangle clipping when horizontal projection loses precision; newly wetted area adds normal entry flux (panel approximation: no skin friction or wake solver). Drag, entry, and wetted angular damping share one work-bounded impulse clamp. Supports submerged propeller thrust and propwash-coupled rudder.

## Replay and verification

[`replay.blood`](replay.blood) computes version-2 BLAKE3 state digests over configuration, clock, motion, controls, wind, and telemetry (store control/terrain/water inputs separately for future replay).

Run the native CPU suite from the workspace root with `BLOOD_NO_VERDICT_CACHE=1`:

```sh
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store test --release --engine native pkg/vehicle
```
