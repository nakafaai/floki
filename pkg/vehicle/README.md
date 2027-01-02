# Wheeled vehicles, aircraft flight dynamics, and Archimedes marine vessels

`floki_vehicle` is a [Layer 4](../../docs/adr/0002-unified-game-cinema-companion.md) Pure Blood library with no host capabilities. Its procedural APIs integrate wheeled chassis, aircraft and vessels in double precision. They use `floki_core`, `floki_math`, `floki_rigid` and `floki_graph` for errors, geometry, rigid-body inertia tensors (`floki_math.Mat3.transform` via `floki_rigid.world_inertia` and `floki_rigid.world_inv_inertia`) and world-partition poses.

Callers supply the step duration, controls and environmental samples. The tests exercise 240 Hz stepping and longer flight and marine trajectories at 120 Hz. Tracked vehicles are outside this package’s scope. The [game driving controller](../game/interact.blood) uses its own bicycle model.

## Coordinate convention

All three domains use Floki's right-handed Y-up body frame.

- `+X` forward (nose / bow), `+Y` up (roof / dorsal / deck), `+Z` right (starboard).
- Positive pitch (`+Z`) raises the nose or bow. Positive roll (`+X`) drops the right side. Positive yaw (`+Y`) turns left (`-Z`), and negative yaw turns right (`+Z`).

## Pacejka MF5.2 / PAC2002 combined-slip tire model

[wheeled/tire.blood](wheeled/tire.blood) implements pure-slip and combined-slip tire forces (`TireParams`, `TireContactState`, `TireForces`, `SurfaceKind`).

- Pure longitudinal `F_x0(kappa, F_z)` and pure lateral `F_y0(alpha, F_z)` Magic Formula curves with vertical load sensitivity `mu(F_z)` and surface friction/rolling-resistance multipliers (`Asphalt`, `WetAsphalt`, `Gravel`, `Snow`, `Ice`).
- PAC2002 cosine combined-slip weighting (`G_xa`, `G_yk`) paired with strict friction-ellipse enforcement (`sqrt((F_x/D_x)^2 + (F_y/D_y)^2) <= 1.0`).
- Exponential relaxation-length transient slip lag and low-speed velocity floor (`v_denom = max(|v_x|, low_speed_epsilon_mps)`) for braking near standstill, plus pneumatic-trail self-aligning torque `M_z`.
- Both shape factors must be in `(0, 2]` so the pure curves retain the sign of slip. An axis with at most `1e-12 N` of grip transmits no combined force, including viscous damping.
- The three presets are `TireParams.sport_asphalt()`, `TireParams.offroad_allterrain()`, and `TireParams.drift_street()`.

## Multi-wheel suspension, drivetrain, differential, and ABS/TCS/ESC

[`wheeled/config.blood`](wheeled/config.blood), [`wheeled/presets.blood`](wheeled/presets.blood), [`wheeled/drivetrain.blood`](wheeled/drivetrain.blood), and [`wheeled/solver.blood`](wheeled/solver.blood) provide a 6-DoF N-wheel vehicle solver (`WheeledVehicleConfig`, `WheelSpec`, `WheelState`, `DrivetrainConfig`, `DifferentialKind`, `VehicleInput`, `WheeledVehicle`, `GroundSample`).

- Arbitrary N-wheel topologies with presets for 4-wheel RWD sedan (`sport_sedan_4w`), 6x6 truck (`truck_6x6`), 8x8 armored carrier (`armored_8x8`), and 2-wheel motorcycle (`motorcycle_2w`).
- Asymmetric bump/rebound spring-damper struts, progressive bump-stops, axle anti-roll bars, and Ackermann steering geometry (`atan(L / (R +/- W/2))`).
- Piecewise-linear RPM torque curve, implicitly-damped clutch, automatic/manual multi-gear transmission with shift hysteresis, `Open` / `LimitedSlip` / `Locked` differentials, and semi-implicit wheel spin. Limited-slip coupling uses bounded implicit pair impulses. Locked wheels share a momentum-weighted axle speed before phase integration.
- The clutch and driven wheels solve together. Transmission efficiency follows signed power at the final mean driven-wheel speed, including rollback in either gear direction. At zero speed the gearbox can hold the axle within the two directional torque bounds without transmitting power. The engine’s idle and redline limits apply after the coupling solve.
- Each loaded tire uses a share of chassis mass and rotational inertia to bound the longitudinal impulse at rolling speed, including after the tire force peak.
- ABS limits brake torque, TCS measures driven slip along travel, and ESC selects wheels by braking moment in forward and reverse. The final longitudinal force uses the remaining friction ellipse at the evaluated lateral force. Its reaction drives wheel spin. Rolling resistance acts once on the chassis.
- Terrain callbacks and pre-sampled batches supply a local tangent plane per strut. Compression rate includes the rotating strut direction. Rejected steps preserve the vehicle state.

## Four-wheel traction trials

[Vehicle trials](../cli/torture/vehicle/trial.blood) start the production sport sedan at static sag with synchronized rolling speeds. Each recipe advances 1,200 ticks at 240 Hz with four ground queries per tick. The road is fixed in world coordinates. The chassis and wheel mounts determine which tires encounter ice, the bank and the kerb.

| ID | Input | Required response |
| --- | --- | --- |
| V01 | Throttle from rest | Rear traction and forward travel after release |
| V02 | Brake from 18 m/s with ABS off | Front lock, then a stop within the dry braking bound |
| V03 | Reverse at -3 m/s, then ease the throttle | Negative rear traction and increasing backward speed |
| V04 | Cut throttle at tick 72 | Engine braking and a loss of kinetic energy |
| V05 | Brake with the left tires on ice | Split braking force and yaw |
| V06 | Steer while braking | A loaded tire develops braking and cornering slip together |
| V07 | Turn on a 7% cross slope | Positive heading and travel down the bank |
| V08 | Cross a 200 mm left kerb | Bump stop engagement, front lift and reloading |

The [observer](../cli/torture/vehicle/metrics.blood) reconstructs the rays, damper rates, anti-roll forces, relaxed slip, friction ellipse and chassis impulse from the preceding state. A compressed bump stop is legal. A stop error means the measured load or travel contradicts the spring and damper law. [Response checks](../cli/torture/vehicle/response.blood) use the first decline after a substantial traction peak, or the first lost front-left contact after a stop strike in V08.

The 26 series contain longitudinal and lateral force in N, slip ratio, slip angle in radians, normal load in N and stop errors for each wheel, followed by horizontal path length in metres and translational kinetic energy in joules. Path length starts at brake application or power cut for V02 and V04 to V06, otherwise at launch. It freezes at the first speed below 0.1 m/s on a rolling start. A trial still moving reports distance so far. The [binary trace](../cli/torture/vehicle/record.blood) retains the full pose, velocity, gearbox, wheel phase, contact and tire histories for each tick.

The [reaction checks](../cli/torture/vehicle/reactions.blood) reconstruct the combined-slip curve from normalized forces and apply the ellipse, wheel inertia and rolling limit. They use final shaft speed to recover the clutch torque, undo the limited-slip transfer in each rear wheel and verify the angular impulse against the brake and ABS limits. Opposite forces that cancel on the chassis must still agree with the individual contact laws.

### Numerical comparison

CPU verification retains the exact binary64 state digest for each tick. For the shared physical reference, the [absolute terms](../cli/torture/vehicle/record.blood) describe local binary32 resolution near zero. The relative limit remains 0.001. Tick, event, wheel topology and stop errors remain exact.

| Channel | Absolute term, rounded for display | Scale |
| --- | --- | --- |
| Slip ratio and angle | 4.77 × 10⁻⁷ in ratio or radians | Eight binary32 unit roundoffs for rim speed, projection and filtering |
| Longitudinal and lateral force | 0.0443 N and 0.0311 N | Nominal small-slip slopes plus creep |
| Strut load | 0.189 N | Mount length, stop and bar stiffness, rebound damping |
| Travel | 0.0000119 m | Two position samples at the 100 m travel scale |
| Energy | 0.00143 J | Translational kinetic energy at the 2 m/s regularization speed |

The [binary32 controls](../cli/torture/vehicle/device_tests.blood) independently evaluate the first V05 ice contact from the initial buffers, rotated straight-line projections, endpoint subtraction and low-speed energy. The rounded-trace tests separately exercise the readback protocol. These checks do not measure error accumulated by a GPU trajectory.

### Packed wheeled solver

The [recorder](../cli/torture/vehicle/record.blood) checks the catalog recipe, starting state and sedan configuration before packing or accepting a step. Each observation binds the contact topology, state identity, source and all 26 values. Reference export verifies the complete history and requires a CPU run.

[Generated HLSL and Metal](vehicle_kernels.blood) specialize the same sport sedan, asphalt compound, four mounts, limited-slip rear axle and eight driving scenarios. The entry `floki_vehicle_step` runs one 64-thread group per tick. Lane zero advances the coupled chassis. Each tick solves the four wheel reactions and clutch together before advancing the chassis.

| D3D12 | Metal buffer | Contents in little-endian binary32 words |
| --- | --- | --- |
| `t0` | 3 | Bind one 8-word row per tick with tick, case number, seconds per tick, throttle, brake, steer, wheel count and frame width |
| `t1` | 4 | Immutable 120-word starting state |
| `u0` | 6 | 1,200 consecutive 120-word results, 576,000 bytes total |

A frame has a 24-word header and four 24-word wheel records. The header includes time, identity, gear, engine, fault, chassis pose and twist and control echoes. The wheel records include contact and strut state, tire response, spin, steering and assistance flags. Tick one reads the initial state. Later ticks read the preceding history row after a write barrier. The kernel queries the road, solves the struts, contact forces, spin and transmission, then integrates the full chassis twist and rotation.

The [reader](../cli/torture/vehicle/device.blood) checks each complete frame in order and runs the same physical checks as the CPU observer. The [packed tests](../cli/torture/vehicle/device_tests.blood) round CPU frames to binary32 to test the protocol. Device execution and numerical comparisons require separate backend captures.

## Multi-surface aircraft aerodynamics and 6-DoF RK4 flight dynamics

[aircraft.blood](aircraft.blood) provides strip/panel aerodynamics and RK4 flight integration (`AirfoilSpec`, `AeroSurface`, `PropulsionSpec`, `FlightControls`, `AircraftConfig`, `Aircraft`).

- International Standard Atmosphere (`isa_air_density`) covering troposphere lapse and lower-stratosphere exponential decay.
- Local panel airspeed `v_local = v_cm + omega x r_cp - v_wind`, exact angle of attack `alpha = atan2(-v_up, v_forward)`, pre-stall `2*pi` linear lift slope, smooth stall break, post-stall flat-plate `sin(2*alpha)` lift, induced drag `C_L^2 / (pi * AR * e)`, parasitic drag `C_D0`, and control surface deflections (ailerons, elevator, rudder, flaps).
- Jet and constant-power propeller thrust lapse with altitude, straight-and-level cruise trim solver (`compute_level_trim`), and 4th-order Runge-Kutta (RK4) 6-DoF integration with quaternion renormalization.
- Trim refines pitch, elevator and throttle in still air until the coupled force and moment residuals converge. It rejects solutions whose net force or torque magnitude exceeds `1e-7` of weight or weight times one metre, respectively. It does not adjust lateral controls.
- The trainer tests distinguish a nose-down pitch response from recovery. At 120 and 240 Hz they start recovery with both main wings stalled, restore cruise airspeed under power and check both wings for three seconds after returning to trim.

## Archimedes marine buoyancy and hydrodynamics

[`marine/hydrostatics.blood`](marine/hydrostatics.blood), [`marine/config.blood`](marine/config.blood), and [`marine/vessel.blood`](marine/vessel.blood) provide pontoon/voxel and submerged-triangle marine simulation (`WaterSurfaceSample`, `BuoyancyPoint`, `HullTriangle`, `MarineHullConfig`, `MarineControls`, `MarineVessel`).

- Wave surface abstraction (`WaterSurfaceSample` with height, normal, and orbital velocity) plus progressive gravity-wave helper (`plane_wave`).
- Pontoons use submerged cell volumes, anisotropic drag and entry damping. Closed, outward-wound meshes use signed tetrahedra when the entire hull lies below the lowest water sample. Partial immersion uses signed vertical columns for volume and all three first moments. Upward buoyancy acts at the displaced-volume centroid. Mixed hulls add the two contributions, so model distinct volumes.
- `step_with_water` samples the three corners and three edge midpoints of each triangle. [Water mesh integration](marine/water_mesh.blood) triangulates the projected samples into one piecewise-linear height field shared by overlapping panels. The sweep sorts horizontal coordinates and resolves turns with exact orientation signs before omitting triangles too thin to distinguish at projection precision. Panel bounds and edge clipping allow for rotation roundoff. Volume and buoyancy moments use the shared water surface even for steep walls, so raising water above an already submerged column adds no displacement. Subdivide the hull to resolve shorter waves. `step_with_samples` accepts one sample per pontoon followed by optional groups of six per triangle (A, B, C, AB, BC, CA). Repeated horizontal locations must agree on height. Without these groups the stern sample defines uniform mesh water.
- Mesh resistance uses dynamic pressure on leading panels. If a panel’s projected area can lose half or more of its precision, the solver clips its four subtriangles directly in 3D for wetted area, drag and entry. This uses only the panel’s six samples and counts wall pressure once even if the horizontal projection disappears. The relative velocity at each clipped centroid accounts for local water flow, hull translation and hull rotation. Newly wet area adds normal momentum flux estimated from the previous depth on the local tangent plane. This is a panel approximation without skin friction or a wake solver.
- Both representations support wetted angular damping, submerged propeller thrust and a propwash-coupled stern rudder. Drag, water entry and angular damping share one impulse limit based on their work relative to the water and the hull’s translational and rotational inertia.

## Replay

[replay.blood](replay.blood) defines a versioned BLAKE3 identity for each vehicle domain. The digest includes the ordered configuration, simulation clock, motion, controller state, wind, contact history and telemetry as applicable. It encodes binary64 values in little-endian order and normalizes signed zero. Version 2 changes the previous digest values. Record control inputs, terrain and water samples separately to reproduce future steps.

## Verification

From the workspace root, set `BLOOD_NO_VERDICT_CACHE=1` for fresh results and run the native vehicle suite.

```sh
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store test --release --engine native pkg/vehicle
```
