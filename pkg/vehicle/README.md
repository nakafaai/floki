# Wheeled vehicles, aircraft flight dynamics, and Archimedes marine vessels

`floki_vehicle` is a Layer 3 zero-capability (`caps: []`) Pure Blood library for land, air, and marine 6-DoF vehicle dynamics built on `floki_core`, `floki_math`, `floki_rigid`, and `floki_graph`. All modules use double-precision (`f64`) rigid-body integration, validate physical parameters strictly with `floki_core.FlokiError`, export `floki_graph.TransformMm` / `CellCoord` world-partition poses, and produce bit-exact BLAKE3 replay digests.

## Coordinate convention

All vehicle domains share Floki's right-handed Y-up body frame:

- `+X` forward (nose / bow), `+Y` up (roof / dorsal / deck), `+Z` right (starboard).
- Positive pitch (`+Z`) raises the nose/bow; positive roll (`+X`) drops the right/starboard side; positive yaw (`+Y`) turns left (`-Z`), and negative yaw turns right/starboard (`+Z`).

## Pacejka MF5.2 / PAC2002 combined-slip tire model

[tire.blood](tire.blood) implements pure-slip and combined-slip tire forces (`TireParams`, `TireContactState`, `TireForces`, `SurfaceKind`):

- Pure longitudinal `F_x0(kappa, F_z)` and pure lateral `F_y0(alpha, F_z)` Magic Formula curves with vertical load sensitivity `mu(F_z)` and surface friction/rolling-resistance multipliers (`Asphalt`, `WetAsphalt`, `Gravel`, `Snow`, `Ice`).
- PAC2002 cosine combined-slip weighting (`G_xa`, `G_yk`) paired with strict friction-ellipse enforcement (`sqrt((F_x/D_x)^2 + (F_y/D_y)^2) <= 1.0`).
- Exponential relaxation-length transient slip lag and low-speed velocity floor (`v_denom = max(|v_x|, low_speed_epsilon_mps)`) for zero-oscillation braking to standstill, plus pneumatic-trail self-aligning torque `M_z`.
- Both shape factors must be in `(0, 2]` so the pure curves retain the sign of slip. An axis with at most `1e-12 N` of grip transmits no combined force, including viscous damping.
- Presets: `TireParams.sport_asphalt()`, `TireParams.offroad_allterrain()`, and `TireParams.drift_street()`.

## Multi-wheel suspension, drivetrain, differential, and ABS/TCS/ESC

[wheeled.blood](wheeled.blood) provides a 6-DoF N-wheel vehicle solver (`WheeledVehicleConfig`, `WheelSpec`, `WheelState`, `DrivetrainConfig`, `DifferentialKind`, `VehicleInput`, `WheeledVehicle`, `GroundSample`):

- Arbitrary N-wheel topologies with presets for 4-wheel RWD sedan (`sport_sedan_4w`), 6x6 truck (`truck_6x6`), 8x8 armored carrier (`armored_8x8`), and 2-wheel motorcycle (`motorcycle_2w`).
- Asymmetric bump/rebound spring-damper struts, progressive bump-stops, axle anti-roll bars, and Ackermann steering geometry (`atan(L / (R +/- W/2))`).
- Piecewise-linear RPM torque curve, implicitly-damped clutch, automatic/manual multi-gear transmission with shift hysteresis, `Open` / `LimitedSlip` / `Locked` differentials, and semi-implicit wheel spin. Limited-slip coupling uses bounded implicit pair impulses. Locked wheels share a momentum-weighted axle speed before phase integration.
- ABS limits brake torque, TCS measures driven slip along travel, and ESC selects wheels by braking moment in forward and reverse. The final longitudinal force uses the remaining friction ellipse at the evaluated lateral force. Its reaction drives wheel spin. Rolling resistance acts once on the chassis.
- Terrain callbacks and pre-sampled batches supply a local tangent plane per strut. Compression rate includes the rotating strut direction. Rejected steps preserve the vehicle state.

## Multi-surface aircraft aerodynamics and 6-DoF RK4 flight dynamics

[aircraft.blood](aircraft.blood) provides strip/panel aerodynamics and RK4 flight integration (`AirfoilSpec`, `AeroSurface`, `PropulsionSpec`, `FlightControls`, `AircraftConfig`, `Aircraft`):

- International Standard Atmosphere (`isa_air_density`) covering troposphere lapse and lower-stratosphere exponential decay.
- Local panel airspeed `v_local = v_cm + omega x r_cp - v_wind`, exact angle of attack `alpha = atan2(-v_up, v_forward)`, pre-stall `2*pi` linear lift slope, smooth stall break, post-stall flat-plate `sin(2*alpha)` lift, induced drag `C_L^2 / (pi * AR * e)`, parasitic drag `C_D0`, and control surface deflections (ailerons, elevator, rudder, flaps).
- Jet and constant-power propeller thrust lapse with altitude, straight-and-level cruise trim solver (`compute_level_trim`), and 4th-order Runge-Kutta (RK4) 6-DoF integration with quaternion renormalization.
- Trim adjusts pitch, elevator and throttle in still air. It rejects solutions whose net force or torque magnitude exceeds `1e-7` of weight or weight times one metre, respectively. It does not adjust lateral controls.

## Archimedes marine buoyancy and hydrodynamics

[marine.blood](marine.blood) provides pontoon/voxel and submerged-triangle marine simulation (`WaterSurfaceSample`, `BuoyancyPoint`, `HullTriangle`, `MarineHullConfig`, `MarineControls`, `MarineVessel`):

- Wave surface abstraction (`WaterSurfaceSample` with height, normal, and orbital velocity) plus progressive gravity-wave helper (`plane_wave`).
- Pontoons use submerged cell volumes, anisotropic drag and entry damping. Closed, outward-wound meshes integrate signed vertical columns for volume and all three first moments. Upward buoyancy acts at the displaced-volume centroid. Mixed hulls add the two contributions, so model distinct volumes.
- `step_with_water` samples the three corners and three edge midpoints of each triangle. Four subtriangles approximate the wave with piecewise-linear height and flow. Subdivide the hull to resolve shorter waves. `step_with_samples` accepts one sample per pontoon followed by optional groups of six per triangle (A, B, C, AB, BC, CA). Without these groups the stern sample defines uniform mesh water.
- Mesh resistance uses leading-panel dynamic pressure at the clipped centroid, relative to local water velocity including the hull’s angular motion. Newly wet area adds normal momentum flux estimated from the previous depth on the local tangent plane. This is a panel approximation without skin friction or a wake solver.
- Both representations support wetted angular damping, submerged propeller thrust and a propwash-coupled stern rudder.

## Verification

Run the vehicle unit and physics verification suite after syncing the workspace with `blood --frozen check`:

```sh
blood --frozen --read-only-store test pkg/vehicle --release --engine native
```
