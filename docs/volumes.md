# Sparse smoke, heat and volume transport

Use [Pyro](../pkg/physics/pyro/solver.blood) to advance sparse gas on a signed distance atlas. The caller supplies sources, obstacles and wall contacts independently of the room solver. A tick produces a balance report. An optical snapshot lets several cameras trace the same tick without touching the solver.

## Run one pulse

This Blood 0.0.30 example is a package test. Save it as `pkg/physics/pulse_tests.blood` and run `blood --frozen test pkg/physics/pulse_tests.blood --engine native` from the workspace root.

```blood
namespace floki_physics

test "a quarter metre of smoke transmits exp(-2)" {
    let origin = floki_math.vec3(0.0, 0.0, 0.0)
    let atlas = SdfAtlas.new(AtlasSpec {
        origin, cell: 0.25, band: 0.5, radius: 2, brick_limit: 64
    })?
    let gas = Pyro.new(atlas, PyroConfig { gravity: 0.0, cooling: 0.0, burn_rate: 0.0 })?
    let pulse = PyroSource {
        id: 1, site: PyroSite { x: 0, y: 0, z: 0 }, stop: 1, smoke_rate: 240.0
    }
    let sources = [pulse]
    let first = gas.step(atlas, sources)?
    assert first.after.smoke == 0.015625
    let volume = gas.volume(PyroOptics { extinction: 8.0, filter: .Cell })?
    let ray = floki_math.Ray {
        origin: floki_math.vec3(-0.5, 0.0, 0.0), direction: floki_math.vec3(1.0, 0.0, 0.0)
    }
    let beam = volume.integrate(ray, 1.0)?
    assert beam.optical_depth == 2.0
    assert std.f64.abs(beam.transmittance - std.f64.exp(-2.0)) < 1e-12
    let second = gas.step(atlas, sources)?
    assert second.injected.smoke == 0.0 && second.after.smoke == first.after.smoke
    assert volume.tick() == 1 && gas.tick() == 2
}
```

The pulse adds 1 kg/m³ in one tick. A cell holds 0.25³ m³, so the injected mass is 0.015625 kg. The ray crosses 0.25 m at an extinction of 8 m⁻¹. Its optical depth is 2.

## Advance the field

Use [`Pyro.new`](../pkg/physics/pyro/solver.blood) with the same atlas specification for every step. The origin locates sample zero. A signed sample index spans `[-8 * radius, 8 * radius)` on each axis. Cell spacing may range from 0.0001 to 10,000 metres. Samples in an 8³ brick use X-fast, then Z, then Y order.

| Quantity | Unit | Meaning |
| --- | --- | --- |
| `smoke`, `fuel` | kg/m³ | Nonnegative concentrations |
| `heat` | J/m³ | Sensible energy above ambient |
| `temperature()` | K | 293.15 plus heat divided by the air's volumetric heat capacity |
| `velocity` | m/s | Gas velocity with positive Y upward |
| `radiation` | J/m³ | Energy emitted in the most recent tick |
| `smoke_rate`, `fuel_rate` | kg/(m³ s) | Source concentrations added per second |
| `heat_rate` | W/m³ | Sensible power supplied by a source |

Supply unique source IDs and half-open tick intervals `[start, stop)`. A source may stay in the array after it stops. An active source must be in fluid. A zero or negative signed distance blocks a face, including inside a uniform solid brick whose active mask is clear. Gas occupies its own sparse storage. Its density and heat are independent of the atlas distance band.

[Each step](../pkg/physics/pyro/step.blood) advances exactly 1/240 second.

1. Clear the previous radiation, validate occupied sites and inject sources in ID order.
2. At or above ignition, burn at most `min(fuel, burn_rate * DT)`. Convert the dose to smoke and energy using the configured yields. Debit the radiated fraction once and cool the remaining sensible heat exponentially.
3. Exchange heat with attached walls in coordinate order. Each `PyroWall` links one solid voxel to a face-adjacent air voxel. Register it with `attach` before the first step. Capacity is in J/K, conductance in W/K and energy in J above ambient. The analytic two-capacity exchange uses `expm1` to preserve weak transfers. Contacts stay sorted by solid Y, then Z, then X, so restoring tick zero preserves the summation order.
4. Apply upward acceleration from heat and downward loading from smoke. [Project face velocities](../pkg/physics/pyro/transport.blood) with weighted Jacobi iterations, then transport concentrations and radiation by upwind flux and optional diffusion. Velocity mixes by tracer and hot-air weight. This is a reduced model with a fixed air heat capacity.
5. Validate the [balance report](../pkg/physics/pyro/balance.blood) and publish the candidate. A failed tick leaves the clock, gas and wall energies unchanged.

The default boundaries are closed. With `open_top`, only the positive Y boundary exhausts gas. Interior obstacles can contain openings. Adjacent clear cells can receive material immediately, including across brick boundaries. Outside the active gas, pressure is zero and velocity is extrapolated from the occupied side. The Courant limit of 0.9 includes diffusion. A split tick applies the source and reaction once.

`max_cells`, `max_bricks` and `max_substeps` are hard limits. If a step exceeds a limit, adjust the inputs and retry from the unchanged state. To change a budget, start a new solver and replay from the beginning. Checkpoints require matching budgets. Before moving an obstacle into occupied gas, arrange to move the gas away. Overlap is rejected. Read `active_cells()`, `active_bricks()`, `cell(site)`, `wall_energy(site)` and `totals()` for diagnostics.

## Check mass and energy

Report masses are in kg and energies are in J. `wall_transfer` is positive into the wall. The fuel, smoke and energy equations are checked separately.

```text
fuel_before + injected_fuel = fuel_after + vented_fuel + burned
smoke_before + injected_smoke + burned * smoke_yield = smoke_after + vented_smoke
released = burned * heat_per_kg
emitted = radiation_after + vented_radiation = released * radiant_fraction
heat_before + injected_heat + released = heat_after + vented_heat + emitted + cooled + wall_transfer
wall_before + wall_transfer = wall_after
```

The preceding tick's radiation is an observation. Adding it to the next tick's available heat would count the same energy twice. These balances cover sensible heat and reaction energy. The model omits oxygen chemistry, mechanical work and kinetic energy accounting. Inspect the peak RMS divergence before and after projection, the number of substeps and the maximum outgoing fraction for transport quality.

## Resume at a tick boundary

Save [`gas.checkpoint(revision)?`](../pkg/physics/pyro/checkpoint.blood) alongside the scene revision and `gas.tick()`. Restore with `Pyro.restore(bytes, atlas, config, revision, tick)?` and supply the same source schedule on the next step. The revision is a caller-owned identifier. Change it when the source timeline or obstacle geometry changes.

The little-endian record stores the atlas specification, material settings, integration limits, tick, active cells in atlas order and sorted wall contacts. It preserves the last radiation field for immediate rendering. The reader checks the version, expected inputs, bounded counts, CRC32C, finite values and current obstacle contacts. The checksum detects accidental damage. Keep the matching scene inputs separately because the record omits the obstacle field, future sources and camera sampling streams.

## Trace the volume

Build a [snapshot](../pkg/physics/pyro/volume.blood) with `gas.volume(PyroOptics { extinction: coefficient })?`. The mass extinction coefficient is in m²/kg. `sample(point)` returns extinction in m⁻¹ and isotropic emission in W/(m³ sr). Emission comes from the current tick's radiated energy divided by `4 * pi * DT`. The snapshot owns its data, so it remains valid after another simulation step.

- `.Cell` holds the value at index `i` over the interval `[i, i + 1)` on each axis. Use this mode to compare a piecewise constant field with a dense solver.
- `.Linear` is the default. It interpolates eight samples and uses clear exterior donors. A sample at a brick corner may raise the extinction bound of seven neighboring bricks.
- `majorants()` returns the complete table in atlas order. `set_majorants(rows)` accepts looser bounds, checks all tiles and installs the table atomically. Missing, duplicate, foreign, nonfinite and underestimated bounds fail. A failed replacement leaves the previous table intact. Ray traversal checks each stored bound against the required extinction before skipping a transparent interval.

[`integrate(ray, metres)`](../pkg/physics/pyro/ray.blood) normalizes the direction and clips the finite interval to the atlas. Use the nearest opaque surface distance as the upper limit. The volume owns only the medium. Geometry visibility remains with the caller. A miss returns zero optical depth, unit transmittance and zero emission.

The camera receives `beam.emission + beam.transmittance * background`. The cell filter uses the homogeneous solution, including its limit at zero extinction. For linear reconstruction, extinction is cubic along a ray inside each cell. Two Gauss nodes integrate that optical depth per subinterval. Emission uses four homogeneous subintervals per crossed cell and is approximate when the source changes spatially. This is unscattered transport.

[`track(ray, metres, mode, seed, budget)`](../pkg/physics/pyro/tracking.blood) provides two seeded estimators using the same verified bounds. `.Ratio` multiplies null-event weights. `.Delta` reports the first accepted event in metres from the ray origin and returns a zero visibility weight on a hit. For independent rays, advance the seed with the returned `seed` or assign separate streams. The candidate budget ranges from 1 to 1,048,576. Exhaustion returns an error. Discard the failed sample and retry from its original seed with a sufficient budget.

### Preserve the color of a flame

Use [`gas.incandescent_volume(optics)?`](../pkg/physics/pyro/thermal.blood) for a greybody approximation. Then `volume.integrate_light(ray, metres)?` returns the scalar `energy` record plus `xyz` and a `thermal` flag. The scalar `integrate`, `sample` and `majorants` APIs retain their units and results. An ordinary `gas.volume` has `thermal == false` and zero XYZ. A non-emitting cell contributes no light, even when hot.

The burn sets the bolometric source power. The [temperature of each cell](../pkg/physics/pyro/solver.blood) sets the spectral shape. Weight each source before spatial filtering. Heating an unresolved mixture to the average temperature would change its spectrum. Extinction attenuates all three tristimulus channels along the same ray as total energy.

- Compute the relative photopic Y response by integrating the normalized Planck spectrum from 360 to 830 nm in 5 nm steps. For wavelength `w`, absolute temperature `T` and [second radiation constant](https://physics.nist.gov/cuu/Constants/Table/allascii.txt) `c2` in matching units, use `q = c2 / (w * T)`. The normalized weight per unit wavelength is `15 * q^4 / (pi^4 * w * expm1(q))`. The [observer fit](https://jcgt.org/published/0002/02/01/) supplies relative Y. No luminous efficacy multiplier or extra heat source is applied.
- Use the [Krystek locus](https://doi.org/10.1002/col.5080100109) for CIE 1960 chromaticity. Hold hue at the nearest endpoint outside 1,000 to 15,000 K. Y still follows the actual temperature. Gas-specific emission lines and wavelength-dependent absorption are outside this model.
- The [reference tests](../pkg/physics/pyro/thermal_tests.blood) compare eight temperatures against independent 1 nm integrations using the [CIE 1931 two-degree observer](https://www.cie.co.at/datatable/cie-1931-colour-matching-functions-2-degree-observer) from the International Commission on Illumination, 2019. Check each chromaticity coordinate to 0.0004 and relative Y to 0.9 percent. Separate controls reverse the ray through hot and cool cells and compare interpolation against a sum of spectra.

[Camera transport](indirect.md#smoke-fire-and-liquid) converts XYZ once to linear AP1. Add that color to the attenuated background. The scalar energy record is useful for accounting. Adding it to the same image would count the source twice.

## Prepare a compute pass

Call [`gas.dispatch(atlas, sources, pass)`](../pkg/physics/pyro/dispatch.blood) before advancing the tick. It captures the selected phase without mutating gas, walls or time. Earlier phases run on the CPU to establish that input. Use `batch.validate(batch.fields)?` before upload, `batch.reference(batch.fields)?` for one packed CPU evaluation and `batch.program.slang()?` to produce the [Slang source](../pkg/physics/pyro/slang.blood) from [Blood instructions](../pkg/physics/pyro/kernels.blood).

| Pass | Code | Input and output |
| --- | --- | --- |
| `.Reaction` | 1 | Reads injected gas. Writes smoke, remaining fuel, cooled heat, radiation and burned concentration in motion W. |
| `.Buoyancy` | 2 | Reads the gas after reaction and wall exchange. Changes vertical velocity and preserves the other lanes. |
| `.Pressure` | 3 | Reads a face stencil from the first transport substep. Writes one new weighted Jacobi generation. |

Dispatch `flokiPyro` with `(batch.groups(), 1, 1)` workgroups of 64 threads. Skip an empty batch. Use separate input and output buffers. Synchronize before consuming a result, including between pressure iterations. The count guard covers a partial last group.

| Set 0 slot | Slang register | Element | Contents |
| --- | --- | --- | --- |
| 0 | b0 | uint4 | Count, pass code, tick low word, tick high word |
| 1 | t1 | float4 | Smoke, fuel, heat, radiation |
| 2 | t2 | float4 | Velocity X, Y, Z and burn dose |
| 3 | t3 | uint4 | Pressure only, two elements per cell |
| 4 | u4 | float4 | Output scalars |
| 5 | u5 | float4 | Output motion |

Pressure reuses the scalar and motion streams. Scalar X holds the negative sum of unprojected outward face speeds, scalar Y the count of nonsolid faces, and motion X the previous pressure impulse, initially zero. Other lanes are zero. Swap the two stream pairs after each iteration. Treat the captured topology as immutable for this solve.

The link array stores compact indices for `-X, +X, -Y, +Y, -Z, +Z`, then the atlas address `tile * 512 + core` and a zero padding word. Reserved indices are `0xffffffff` for solid, `0xfffffffe` for exhaust and `0xfffffffd` for ambient. All three have no pressure donor. A solid face also contributes nothing to the diagonal. Each stream row is 16 bytes, with two rows per link record. Use compiler reflection for backend-specific resource indices and alignment.

The simulation uses binary64. The packed reference rounds each instruction to binary32. Check tolerances at ignition thresholds and near underflow on the target device. The API prepares and interprets individual passes. It leaves device submission, readback and synchronization to the host. Sparse admission, wall exchange, adaptive substeps and face transport run on the CPU.

For the default material without thermal wall exchange, the [Windows compute queue](direct-compute.md#pyro) starts with the reaction packet. It builds the pressure stencil from the lifted field on the device, alternates the pressure streams and returns projected motion and final scalars.

The [Vulkan chain](vulkan-compute.md) runs reaction into buoyancy and solves a separately prepared pressure stencil on the same command buffer. The pressure input comes from the physics packet on the host. The Vulkan diagnostic checks the impulse before face projection. The DirectCompute diagnostic checks velocity after projection. Compare outputs at matching stages only.

## Focused checks

Run the following command at the workspace root after fetching the locked packages.

```sh
blood --frozen test pkg/physics/pyro/solver_tests.blood pkg/physics/pyro/transport_tests.blood pkg/physics/pyro/volume_tests.blood pkg/physics/pyro/thermal_tests.blood pkg/physics/pyro/dispatch_tests.blood pkg/physics/pyro/checkpoint_tests.blood --engine native
```

The tests cover source shutoff, fuel exhaustion, hot and cold walls, weak heat transfer, failed-tick rollback, checkpoint replay, signed seams, ventilation, a dense two-puff reference, optical slabs, interpolation bounds, damaged majorants, seeded tracking, packed buffers and pressure convergence. The CPU transport tests exercise emitted color and extinction alongside water. Device execution needs separate verification.
