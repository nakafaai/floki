# Open-world terrain, voxel caves, erosion, foliage, FFT ocean, and atmosphere

`floki_terrain` is a Layer 3 Pure Blood environment library for open-world CDLOD heightfields, Surface Nets voxel caves, hydraulic/thermal erosion and splines, foliage scatter and wind, Tessendorf 2D FFT ocean + buoyancy + GPU passes, and Hillaire (2020) atmosphere/clouds/ephemeris.

- **Capabilities (`package.blood`):** `caps: []` (zero host capabilities, zero FFI, zero `std.Unsafe`).
- **Dependencies:** `floki_core`, `floki_math`, `floki_graph`.

## Module map

| Area | Modules | Purpose |
| --- | --- | --- |
| Heightfield and caves | [`heightfield/grid.blood`](heightfield/grid.blood), [`heightfield/cdlod.blood`](heightfield/cdlod.blood), [`heightfield/caves.blood`](heightfield/caves.blood) | `TerrainHeightfield.from_cell`, `HoleMask`, `CdlodQuadtree`/`CdlodSelection`, `VoxelCaveField` CSG + `extract_surface_nets` |
| Erosion and splines | [`erosion/hydraulic.blood`](erosion/hydraulic.blood), [`erosion/thermal.blood`](erosion/thermal.blood), [`erosion/splines.blood`](erosion/splines.blood) | Droplet `erode_hydraulic`, 8-neighbor `erode_thermal`, road/river `carve_spline` with monotonic drainage |
| Foliage and wind | [`foliage.blood`](foliage.blood) | Halton + Bridson Poisson `FoliageScatterField`, `ExclusionMask`, chunked LOD, hierarchical `WindField` sway |
| FFT ocean and compute | [`ocean.blood`](ocean.blood), [`ocean_kernels.blood`](ocean_kernels.blood) | `fft_1d`/`fft_2d`, Phillips `OceanSpectrum`, damped-Newton `sample_buoyancy`, HLSL/Metal `ocean_hlsl`/`ocean_metal` |
| Sky, clouds, ephemeris | [`atmosphere/lut.blood`](atmosphere/lut.blood), [`atmosphere/sky.blood`](atmosphere/sky.blood), [`atmosphere/clouds.blood`](atmosphere/clouds.blood), [`atmosphere/ephemeris.blood`](atmosphere/ephemeris.blood) | Hillaire Rayleigh/Mie/ozone `AtmosphereLut`, `eval_sky`/`eval_aerial_perspective`, `march_clouds`, `compute_ephemeris` |

## Heightfields, voxel caves, erosion, and foliage

- **CDLOD heightfields (`heightfield/`):** `TerrainHeightfield.from_cell` derives exact integer millimetre bounds from `floki_graph.CellCoord`. Internal grid lines belong to the positive side; the last cell owns the outer edge; `HoleMask` cutouts return `.None` from `sample_height_strict`. `sample_gradient`/`sample_normal` use central differences and quadratic boundary stencils (matching across tiles on quadratic surfaces when each tile has `>= 3` samples per axis). Renderers must stitch shared CDLOD edges and clip hole triangles.
- **Voxel caves ([`heightfield/caves.blood`](heightfield/caves.blood)):** `VoxelCaveField` supports smooth/sharp CSG (`carve_sphere`, `carve_capsule_tunnel`, `carve_box`, `add_stalactite_column`) and `extract_surface_nets` with consistent outward orientation on ceilings (`normal.y < -0.5`) and floors (`normal.y > 0.5`).
- **Erosion and splines (`erosion/`):** `erode_hydraulic` conserves elevation within rounding (`total_eroded = total_deposited + total_exported`; multiply by cell area for m^3). `erode_thermal` clamps transfers by the smaller of donor/receiver weights and reports elevation residual. `carve_spline` grades roads or cuts parabolic riverbeds; `enforce_monotonic_bed` uses local chord offsets to preserve shallow downstream drainage far from origin (and reports extra lowered corners).
- **Foliage and wind ([`foliage.blood`](foliage.blood)):** Filters Halton/Bridson scatter by spacing, altitude, slope, moisture, cave holes, and conservative `ExclusionMask` buffers. `WindField` separates `(h/H)^2` cantilever trunk bending, secondary branch sway, and leaf flutter anchored at zero for `height_ratio == 0.0`.

## Tessendorf 2D FFT ocean and coupled GPU passes

- **CPU spectrum and buoyancy ([`ocean.blood`](ocean.blood)):** `fft_1d`/`fft_2d` use `-exp` forward and normalized `+exp` inverse. `OceanGrid.disp_x`/`disp_z` are unscaled (multiply by `choppiness` once; velocities and `OceanSample.displacement_xz` are already scaled). `OceanGrid.sample_buoyancy` inverts periodic bilinear displacement via damped Newton within `64 * f64_eps * domain_size_m`, requiring positive horizontal determinants on incident cells and returning `ocean.sample_buoyancy.ill_conditioned` if error exceeds `sqrt(f64_eps)` cells (local inversion does not prove uniqueness in breaking waves).
- **Coupled ocean GPU passes ([`ocean_kernels.blood`](ocean_kernels.blood)):** `ocean_hlsl()` and `ocean_metal()` target a periodic 128 m tile (`N in 8..=256`, power of two; 64 lanes/group) with storage barriers between every pass and tick. Bind 16 B-vector inputs at `t0..2` (Metal `3..5`: per-tick 32 B drive, spectrum modes, 21-vector hull) and storage at `u0..2` (Metal `6..8`: 88 B/node rows, 48 B/node surface, `128 + N^2` f32-word frame history):

| Entry | Groups | Role |
| --- | ---: | --- |
| `floki_ocean_rows` | `N` | 11 unnormalized complex row FFTs from drive and initial modes |
| `floki_ocean_columns` | `N` | Column FFTs writing height, displacement, normal, orbital velocity, Jacobian, foam, residual, elevations |
| `floki_ocean_vessel` | `1` | 4-pontoon hull water probes, buoyancy, slamming, rudder/thrust, and 6-DoF state step |

The eight 1,200-tick 240 Hz ocean trials (`O01..O08`), recorders, and independent `f64` verifiers live in [`../cli/torture/ocean/trial.blood`](../cli/torture/ocean/trial.blood), [`../cli/torture/ocean/record.blood`](../cli/torture/ocean/record.blood), and [`../cli/torture/ocean/device.blood`](../cli/torture/ocean/device.blood).

## Hillaire atmosphere, volumetric clouds, and ephemeris

- **`AtmosphereLut` ([`atmosphere/lut.blood`](atmosphere/lut.blood), [`atmosphere/sky.blood`](atmosphere/sky.blood)):** Precomputes Rayleigh, Mie, ozone transmittance, and isotropic multi-scattering (altitude in km, zenith cosine; planet hits return `0`, shell misses return `1`). `eval_sky` and `eval_aerial_perspective` operate in local Y-up metres (negative observer heights clamp to sea level).
- **Clouds and ephemeris ([`atmosphere/clouds.blood`](atmosphere/clouds.blood), [`atmosphere/ephemeris.blood`](atmosphere/ephemeris.blood)):** `march_clouds` raymarches 3D Worley-Perlin density in `[altitude_min_m, altitude_max_m]` with sun optical depth, dual-lobe Henyey-Greenstein phase, and Beer-Powder lighting. `compute_ephemeris` provides seasonal solar declination and a 29.530588-day lunar cycle.

## Verification

Run from the workspace root after `blood --frozen check`:

```sh
blood --frozen --read-only-store test pkg/terrain --release --engine native
```
