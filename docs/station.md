# Kestrel orbital station

Kestrel is a procedural eight-second study of a spinning instrument bus and two solar wings. In a local free-fall frame, two spring jacks pull against sacrificial links. The survey camera retreats to follow the departing wings. A second camera stays on the starboard socket.

The [Blood API](../pkg/cli/station/core.blood) lives in `floki_cli`. It produces simulation states, camera and scene data, a volume, structural Foley and numeric CPU checks. Call the API directly or run the CPU check with the [built CLI](../README.md#get-started).

## Inspect a complete take

Run `./floki station-audit` from the repository root. This command accepts no options or media inputs. The [JSON report](../pkg/cli/station/report.blood) combines the release in vacuum with two controls at the boundary. One holds the wings in place. The other adds drag. All three use seed 4197.

For the release the command checks six surface samples per frame, five from Survey and one from Joint. It compares all 240 separately generated stereo blocks against the eight-second track, including its silence and final sample. It measures the dry program with the [BS.1770-4 meter](../pkg/audio/meter.blood). The report includes SHA-256 over interleaved little-endian float32 PCM and a separate digest of the final checkpoint. The two momentum residuals use N s and N m s. Pixel coordinates start at the upper left.

## Try the load boundary

Use Blood 0.0.30 with its matching standard library and the workspace lock. From the repository root, run `blood pkg fetch` once. With a populated package cache, `blood pkg fetch --offline` works offline. Run the focused CPU tests with this command.

```sh
blood --frozen test pkg/cli/station/dynamics_tests.blood pkg/cli/station/cloud_tests.blood pkg/cli/station/scene_tests.blood pkg/cli/station/foley_tests.blood pkg/cli/station/acceptance_tests.blood pkg/cli/station/report_tests.blood --engine native
```

This example fits in a Blood test in the CLI package. Both cameras share the same world upload.

```blood
namespace floki_cli

test "Kestrel boundary" {
    let take = StationTake.solve(StationConfig { branch: .Release, atmosphere: .Vacuum })?
    let wide = floki_core.Extent { width: 1290, height: 900 }
    let close = floki_core.Extent { width: 540, height: 960 }
    let e = take.exposure(120)?
    let world = e.scene.pack()
    let survey = e.scene.pack_view(e.view(.Survey, wide)?)?
    let joint = e.scene.pack_view(e.view(.Joint, close)?)?
    assert world.draws.len() == 144 && survey != joint
    let observed = take.evidence(wide, close)?
    let balance = take.accept(wide, close, observed)?
    assert balance.momentum.conserved() && observed.contacts.len() == 2
    assert e.tick == 960 && e.audio.first_sample == 192000
}
```

Change `branch` to `.Hold` and expect zero contacts. Change `atmosphere` to `.Drag` to measure a controlled drag case after separation. The default seed is 4197. Changing it changes the cloud and acoustic detail while preserving the rigid trajectories.

## Clocks and rigid motion

| Quantity | Range | Threshold boundary |
| --- | --- | --- |
| Solver states at 240 Hz | 0 through 1920 | tick 960 |
| Exposures at 30 Hz | 0 through 239 | frame 120 |
| Stereo frames at 48 kHz | 0 through 383999 | sample 192000 |
| Absolute time | 0 through 8 seconds | 4000000000 ns |

`state(tick)` and `frame(index)` borrow solved poses. The final state is the closing boundary. Each exposure begins at tick `8 * index`. Its `audio_span(index)` contains 1600 stereo frames. The last exposure ends at sample 384000, exclusive.

The [load model](../pkg/cli/station/dynamics.blood) uses the [welded rigid-body solver](../pkg/physics/release/solver.blood). The bus weighs 18 kg. Each 2.4 kg wing starts 3 m from its centre. At 2 rad/s the required centripetal force is 28.8 N per wing. The link carries the opposite reaction plus the jack preload. The reaction comes from the current angular velocity crossed with the wing's velocity relative to the bus. The actuator commands displacement. The section solver decides whether the weld opens.

The effective elastic modulus is 1.25 GPa. Each link has a 0.12 m gauge length, 160 mm² section and 1200 N tensile limit. The jack stiffness is 200000 N/m. The stroke rises from zero at tick 720 to 6.5088 mm at tick 959. The final increment is instantaneous.

| Branch | Final stroke | Tension per link | Outcome |
| --- | --- | --- | --- |
| `.Hold` | 6.5088 mm | 1188 N, 99% | Attached, amber warning |
| `.Release` | 6.6432 mm | 1212 N, 101% | Two cuts, red discharge |

The warning begins at tick 937. Gauges retain the last loaded reading on the cut boundary. Spent links carry zero load from the next tick. Bonds 10 and 20 release in that order. Their world anchors are at X = −1.70 and +1.70 m. At the cut, the bus velocity is (1, 0, 0) m/s. Wing centres inherit (1, −6, 0) and (1, 6, 0) m/s, while the weld points move at (1, −3.4, 0) and (1, 3.4, 0) m/s. All three bodies retain the same 2 rad/s spin. There is no second impact impulse.

The springs store 7.8811776 J in total at separation. The pair of fractures consumes 5.12 J. The model assigns the balance to damping. The [energy and momentum checks](../pkg/cli/station/balance.blood) keep that debit separate from rigid kinetic energy. The [pose audit](../pkg/cli/station/audit.blood) checks a conservative planar clearance envelope at every boundary. It assumes principal-axis spin and rigid welds. This is a reduced effects model with lumped inertias and elastic gauges.

Use `checkpoint(tick)` at 959, 960 or 1920. Save the bytes and configuration together. `verify_restart(tick, bytes)` restores either 959 or 960 and compares every subsequent boundary, ordered release and final encoded state against the original take. `verify_events(events)` checks the release ledger, including the anchor velocities. A checkpoint from another seed or control fails validation.

## Atmosphere and lighting

Local vacuum is the default. The optional still-air experiment applies quadratic drag to the free wings only, with density 1.225 kg/m³ and effective projected area 0.14 m² per wing. The bus stays ballistic. For elapsed flight time `t`, initial speed `v0` and `k = density * area * v0 / (2 * mass)`, the continuous speed is `v0 / (1 + k*t)`. Distance along the flight line is `v0 * ln(1 + k*t) / k`. The discrete audit permits at most 0.0034 m position error and 0.0011 m/s velocity error over four seconds. It checks each external impulse, its moment about the fixed world origin and the signed drag work.

The [distant aerosol layer](../pkg/cli/station/cloud.blood) is a separate, compressed scenic volume. A 6 m lattice translates at (0.62, −0.15, 0) m/s, with its centre 36 m behind the assembly. It carries a seeded curved cloud band by uniform, divergence-free advection. `cloud(tick)` samples the absolute time directly. `cells()` exposes density in kg/m³ at signed integer sites. A site is at `grid.origin + grid.cell * site`. The local [Pyro](volumes.md) step deposits tracer mass once in the moving frame. Its step count is local to volume construction. Use `StationCloud.tick` for synchronization.

`volume()` exposes trilinear extinction and brick majorants. `medium()` binds the layer to transport with a mass extinction coefficient of 85 m²/kg, scattering albedo (0.78, 0.86, 0.96), anisotropy 0.52 and a 24% Rayleigh share. The gas emits no light. A numeric column test integrates the linear basis and checks transmission against the exponential of negative optical depth.

## Scene and receiver data

[Geometry](../pkg/cli/station/geometry.blood) uses 2132 triangles and three opaque draws. Instance low words 1, 2 and 3 identify the bus, port and starboard wings. Both wings share the same source ID. Use the complete stable IDs for matching. Current and previous vertex positions are already in world metres. The opening frame uses its own pose for both samples.

- `exposure(index)` builds one [scene](../pkg/cli/station/scene.blood) at the display boundary. `lens(camera)` exposes the optical frame. `view(camera, extent)` returns a scene view. Survey uses ID 1 and a 28 mm lens. Joint uses ID 2 and a 43 mm lens. Custom extents preserve the gate's vertical angle of view.
- `scene.pack()` supplies the common geometry and material records. `scene.pack_view(view)` supplies each independent lens. Resolve a one-based hit slot with `scene.identify(slot)`. Inside `pkg/cli`, the package-private `station_exposure_bindings(e)` helper returns the physical paint parameters for in-package tests; `materials()` and `pbr(...)` use those bindings for public callers. The flat scene colour already includes the indicator signal.
- `pbr(camera, extent)` binds the physical surfaces and lamps. Supply `materials()` and `cloud.medium()` to [camera transport](indirect.md) with the bound scene's frame and seed. Count emission once. Setting `Shading.emission` to false disables the material signal on matched paths.
- `visibility(wide, close)` casts [six sparse centre rays](../pkg/cli/station/visibility.blood). Five survey rays identify the instrument, both wings and both indicators. The close ray must see the same starboard face. Each sight contains its pixel and the nearest hit, including depth, previous position and barycentrics. A clipped, occluded or unresolved mark fails. `verify_visibility(wide, close, observed)` checks the two packets and all six observations.

## Structural sound and acceptance

[Two bonded pickups](../pkg/cli/station/foley.blood) record port on the left and starboard on the right. Each metal excitation uses its weld ID, world point, measured relative speed, section area and the final supported interval's 4.95 N s impulse. The instantaneous step adds no duration. The signals start at the actual release sample without simulated air propagation. `.Hold` is silent. Use `contacts()` for the event data, `foley_span(span)` for a nonempty random-access block, `foley()` for the full interleaved stereo buffer and `verify_foley(contacts, span, pcm)` to check a block.

[CPU acceptance](../pkg/cli/station/acceptance.blood) combines the rigid-body checks and both restarts with a two-view observation at frame 120. `evidence(wide, close)` collects the picks, three matched lighting comparisons, cloud column, contacts and a 40-frame stereo window starting at sample 191992. `accept(wide, close, observed)` recomputes these observations and rejects mismatches. It returns a `StationBalance` with momentum residuals, peak flight and kinetic energy errors, signed drag work, released preload and fracture work.

These checks cover numeric simulation and selected CPU rays. Image quality, hardware execution, encoded audio and final movie playback require separate verification.
