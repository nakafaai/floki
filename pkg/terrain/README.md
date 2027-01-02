# Open-world terrain, voxel caves, erosion, foliage, FFT ocean, and atmosphere

`floki_terrain` is a Layer 3 zero-capability (`caps: []`) Pure Blood library built on `floki_core`, `floki_math`, and `floki_graph` providing deterministic open-world landscape, cavern, foliage, ocean, and atmospheric simulation.

## Open-world CDLOD heightfield and Surface Nets voxel caves

[`heightfield/grid.blood`](heightfield/grid.blood), [`heightfield/cdlod.blood`](heightfield/cdlod.blood), and [`heightfield/caves.blood`](heightfield/caves.blood) provide:

- **Heightfield.** `TerrainHeightfield.from_cell` uses integer millimetre bounds from `floki_graph.CellCoord`. Both tile endpoints are valid for `sample_height_strict`. CDLOD bounds and height queries share a grid projection, including fractional millimetre lines. Internal grid lines belong to the positive side and the last cell owns the outer edge. `HoleMask` cutouts return `.None`. `sample_height` clamps and interpolates bilinearly.
- **Slopes and normals.** `sample_gradient` and `sample_normal` use central differences and quadratic boundary stencils. For a common quadratic surface, derivatives agree across neighbouring tiles when each has at least three samples along the differentiated axis. Two samples give a secant. For example, the secants of `x²` on `[-1, 0]` and `[0, 1]` are -1 and +1. General terrain can need neighbouring samples for matching normals.
- **CDLOD quadtree.** `CdlodQuadtree` builds height bounds and hole flags. `CdlodSelection` provides frustum and distance selection, partial quadrants and per-node morph factors. A renderer must stitch shared edges and apply hole cutouts to its triangles.
- **Voxel Cave & Overhang Field (`VoxelCaveField`, `CaveMesh`, `extract_surface_nets`):** 3D signed-distance density volume supporting smooth and sharp CSG operations (`carve_sphere`, `carve_capsule_tunnel`, `carve_box`, `add_stalactite_column`) and a Surface Nets iso-surface extractor placing each active cell vertex at the mean of its sign-changing edge zero-crossings and emitting consistently oriented triangles for overhanging ceilings (`normal.y < -0.5`) and cave floors (`normal.y > 0.5`).

## Hydraulic erosion, thermal talus relaxation, and road/river splines

[`erosion/hydraulic.blood`](erosion/hydraulic.blood), [`erosion/thermal.blood`](erosion/thermal.blood), and [`erosion/splines.blood`](erosion/splines.blood) provide:

- **Hydraulic erosion.** `erode_hydraulic` uses deterministic droplets, a radial erosion brush and bilinear deposition. Expiry and evaporation deposit the remaining sediment at the last interior position. Reaching any edge exports the load. `HydraulicErosionReport` records summed elevation changes in metres. Within rounding error, `total_eroded = total_deposited + total_exported`. Multiply by the cell area to convert the ledger to cubic metres.
- **Thermal erosion.** `erode_thermal` redistributes material along eight neighbour directions. Each transfer uses the smaller of the donor and receiver weights, limiting aggregate motion at either end to the relaxation fraction of its largest excess over the local talus threshold. The report measures the residual in the sum of elevations.
- **Road and river splines.** `sample_spline_polyline` includes both terminal controls. `carve_spline` grades road decks and shoulders or cuts parabolic channels. Widths and endpoint caps include their boundaries. Each segment accounts for rounding in the local control span, world coordinates and grid spacing.
- **Drainage.** With `enforce_monotonic_bed`, existing depressions constrain the excavated bed downstream along the sampled polyline. Each segment's direction comes from local spline offsets before translation to world coordinates. Samples on opposite sides of a span join use the nearer endpoint and the same integer subdivision grid. The rounding allowance includes the magnitudes of the interpolated chord terms, so a cancellation at a knot does not route water sideways. Shallow slopes remain measurable far from the origin. The solver lowers the contributing grid edges of crossed cells. This can deepen a channel beyond its nominal depth and affect corners outside a narrow outline. The report includes these extra cuts.

## Foliage instances and hierarchical wind

[foliage.blood](foliage.blood) provides:

- **Scatter and culling.** `FoliageScatterField.scatter` combines Halton seeds with Bridson Poisson-disc sampling and filters by spacing, altitude, slope, moisture and cave holes. `ExclusionMask` expands circle and spline radii by half a cell diagonal with an allowance for world-coordinate rounding, then checks the candidate's surrounding corners. This conservative buffer can reject nearby points outside the outline. The output consists of instance records partitioned into chunks for frustum culling and distance-based LOD and fade.
- **Hierarchical Wind Sway (`WindField`, `WindDisplacement`):** Travelling directional gust wave and sinusoidal curl turbulence separating quadratic cantilever trunk bending (`(h/H)^2`), secondary branch sway, and high-frequency leaf flutter, anchored cleanly to zero at `height_ratio == 0.0`.

## Tessendorf Phillips-spectrum 2D FFT ocean and buoyancy

[ocean.blood](ocean.blood) provides:

- **Fourier transforms.** `fft_1d` and `fft_2d` use the negative exponential for the forward transform. The inverse uses the positive exponential and normalizes by the sample count. [Ocean tests](ocean_tests.blood) compare complex inputs against direct sums, round trips and Parseval energy.
- **Displaced surface.** `OceanSpectrum.evaluate` evolves a deterministic Phillips spectrum using finite-depth dispersion. With positive choppiness a cosine height mode has negative sine displacement along its wave vector, concentrating foam near compressed crests. `OceanGrid.disp_x` and `disp_z` are unscaled. Multiply by `choppiness` once for world displacement. Velocities and `OceanSample.displacement_xz` already include that scale. Grid normals come from the displaced tangents and the signed horizontal Jacobian controls foam.
- **Buoyancy.** `OceanGrid.sample_buoyancy` inverts the periodic bilinear displacement with a damped Newton solve. Both the world-space residual and the full correction in rest coordinates must be within `64 * f64 epsilon * domain_size_m`. The solver requires a positive horizontal determinant in each incident bilinear cell, including both sides of a seam and all four cells at a vertex.
- **Inverse precision.** The solver propagates coordinate roundoff through each row of the inverse Jacobian. If a rest coordinate could lie on a grid line within that axis's estimated error and solver tolerance, it checks the neighbouring cell as well. If the estimated error exceeds `sqrt(f64 epsilon)` of a grid cell on either axis, it returns `FlokiError.Invalid` with field `ocean.sample_buoyancy.ill_conditioned`. Folded or singular patches and stalled solves have separate error fields. A successful local solve does not establish global uniqueness in breaking waves.
- **Spectral samples.** `OceanSample.jacobian` interpolates the signed spectral vertex determinants. `OceanSample.normal` interpolates the spectral normals and normalizes the result. A coarse grid can yield a valid bilinear inverse at a crest where the spectral Jacobian is negative and the normal points down.

### Coupled ocean compute passes

[ocean_kernels.blood](ocean_kernels.blood) exports `ocean_hlsl()` and `ocean_metal()`. Each returns one translation unit for a periodic 128 m tile with 8 to 256 samples per axis, in powers of two. Use 64 lanes per group and a storage barrier between consecutive passes, including between ticks. The four-pontoon fixture has a centred rudder, forward thrust and a moving centre of mass for the ballast trial.

| Entry | Groups | Reads | Writes |
| --- | --- | --- | --- |
| `floki_ocean_rows` | N | Tick drive and initial Fourier modes | Eleven unnormalised row transforms |
| `floki_ocean_columns` | N | Tick drive and rows | Height, displacement, normal, orbital velocity, Jacobian, foam, imaginary residual and frame heights |
| `floki_ocean_vessel` | 1 | Tick drive, hull, surface and previous frame | Transformed water probes, submersions, buoyancy, slamming and updated position, orientation and velocities |

Bind the drive, spectrum and hull at `t0..2` (Metal 3 to 5) as 16-byte vectors. Rebind the next 32-byte drive at each tick. The two spectrum vectors per mode hold the complex seed, angular frequency, reciprocal wave number and horizontal wave vector. The hull uses 21 vectors. Storage slots `u0..2` (Metal 6 to 8) hold complex rows (88 bytes per node), the surface (48 bytes per node) and frame history. A frame contains 128 little-endian binary32 words followed by N² row-major binary32 elevations. The first 32 words hold the clock, vessel, residual and controls. The other 96 hold eight probes covering the hull, stern, centre and two periodic images.

The [ocean trials](../cli/torture/ocean/trial.blood) advance 1,200 ticks at 240 Hz. O01 uses a 2,000 kg hull at 0.5 m static draft. O02 crosses the tile boundary. O03 through O06 encounter head, beam, following and oblique waves. O07 moves ballast to starboard and O08 drives a raised bow back into the water.

Each trial retains the original catalog entry and spectrum. Before accepting a CPU frame, the [recorder](../cli/torture/ocean/record.blood) checks every elevation against the solve, samples the surface again and repeats the hull step from the last verified pose. The [packed verifier](../cli/torture/ocean/device.blood) checks each returned elevation, probe and six-axis step at the previous returned pose. It also integrates a separate double-precision trajectory from launch. This bounds accumulated motion even when the error in each step is small. The attitude tolerance uses the catalog position budget at a 2.5 m lever arm.

The binary32 inverse uses a convergence bound of 2 micrometres. [Generator tests](ocean_kernels_tests.blood) check layouts and shared arithmetic. Hardware execution and timing require separate device records.

## Hillaire (2020) atmospheric sky, volumetric clouds, and ephemeris

[`atmosphere/lut.blood`](atmosphere/lut.blood), [`atmosphere/sky.blood`](atmosphere/sky.blood), [`atmosphere/clouds.blood`](atmosphere/clouds.blood), and [`atmosphere/ephemeris.blood`](atmosphere/ephemeris.blood) provide:

- **Atmospheric scattering.** `AtmosphereLut` precomputes Rayleigh, Mie and ozone transmittance and Hillaire isotropic multi-scattering. `sample_transmittance` accepts altitude in kilometres and a zenith cosine. Rays through the planet return zero. At sea level a horizontal ray reaches the sky. Above the atmosphere, a ray that misses the shell has unit transmittance. For a ray that enters the shell, the lookup uses its zenith cosine at entry.
- **Local sky and aerial perspective.** `eval_sky` and `eval_aerial_perspective` take a local Y-up frame in metres. Only the observer's altitude changes the radial origin, with negative heights clamped to sea level. The cloud field retains horizontal world coordinates.
- **Volumetric Cloud Raymarcher (`CloudLayerConfig`, `march_clouds`):** 3D multi-octave Worley-Perlin density field inside `[altitude_min_m, altitude_max_m]` with sun-direction optical depth marching, dual-lobe Henyey-Greenstein phase, and Beer-Powder lighting.
- **Time of day.** `compute_ephemeris` uses seasonal solar declination and a simplified 29.530588-day lunar cycle. In this model the new moon aligns with the sun and the full moon points opposite it. Use these directions and irradiance scales for lighting.

## Verification

Run `blood --frozen --read-only-store test pkg/terrain --release --engine native` after syncing the workspace with `blood --frozen check`.
