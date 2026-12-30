# Open-world terrain, voxel caves, erosion, foliage, FFT ocean, and atmosphere

`floki_terrain` is a Layer 3 zero-capability (`caps: []`) Pure Blood library built on `floki_core`, `floki_math`, and `floki_graph` providing deterministic open-world landscape, cavern, foliage, ocean, and atmospheric simulation.

## Open-world CDLOD heightfield and Surface Nets voxel caves

[terrain.blood](terrain.blood) provides:

- **Large World Coordinates heightfield (`TerrainHeightfield`, `HoleMask`):** `i64` millimetre origin bridged to `floki_graph.CellCoord` (`from_cell`, `origin_relative_to`), cave-mouth cutout mask (`carve_hole_circle`, `sample_height_strict`), exact bilinear elevation interpolation (`sample_height`), analytical central-difference gradients and unit normals (`sample_gradient`, `sample_normal`, `sample_slope_rad`), and local `[min_y, max_y]` bounds (`local_bounds`, `world_aabb`).
- **Filip Strugar CDLOD Quadtree (`CdlodQuadtree`, `CdlodNode`, `CdlodSelection`):** Bottom-up min/max height mip hierarchy with `floki_math.Frustum` AABB culling, distance-dependent LOD selection with partial-quadrant coverage, and continuous smooth morph bands `[morph_start, morph_end]` (`morph_k in [0.0, 1.0]`, `eval_morph_k`) eliminating LOD popping and T-junction cracking.
- **Voxel Cave & Overhang Field (`VoxelCaveField`, `CaveMesh`, `extract_surface_nets`):** 3D signed-distance density volume supporting smooth and sharp CSG operations (`carve_sphere`, `carve_capsule_tunnel`, `carve_box`, `add_stalactite_column`) and a Surface Nets iso-surface extractor placing each active cell vertex at the mean of its sign-changing edge zero-crossings and emitting consistently oriented triangles for overhanging ceilings (`normal.y < -0.5`) and cave floors (`normal.y > 0.5`).

## Hydraulic erosion, thermal talus relaxation, and road/river splines

[erosion_splines.blood](erosion_splines.blood) provides:

- **Particle Hydraulic Erosion (`HydraulicErosionConfig`, `erode_hydraulic`):** Deterministic Halton/SplitMix64 droplet simulation with bilinear height/gradient sampling, inertia blending, downhill sediment capacity, radial cone erosion brush, bilinear deposition, evaporation, and boundary clamping.
- **Thermal Talus Erosion (`ThermalErosionConfig`, `erode_thermal`):** Double-buffered Musgrave 8-connected slope relaxation lowering slopes above `tan(talus_angle) * step_distance` while strictly conserving total terrain volume (`|sum(h_after) - sum(h_before)| < 1e-6`).
- **Road & River Spline Carving (`TerrainSpline`, `SplineCarveKind`, `carve_spline`):** Evaluates `floki_math.CatmullRom3` curves to grade flat road carriageways with smoothstep embankments and carve recessed parabolic river channels with monotonic downstream bed enforcement.

## GPU-instanced foliage scatter and hierarchical wind

[foliage.blood](foliage.blood) provides:

- **Blue-noise ecological scatter (`FoliageSpecies`, `BiomeRule`, `ExclusionMask`, `FoliageScatterField`):** Deterministic Bridson Poisson-disc + `floki_math.halton2d` placement honoring minimum spacing, altitude, slope, moisture/water proximity, cave holes, and spline/circle exclusion masks, partitioned into `floki_graph.CellCoord` chunks with `floki_math.Frustum` + distance-band LOD culling and density fade.
- **Hierarchical Wind Sway (`WindField`, `WindDisplacement`):** Travelling directional gust wave and sinusoidal curl turbulence separating quadratic cantilever trunk bending (`(h/H)^2`), secondary branch sway, and high-frequency leaf flutter, anchored cleanly to zero at `height_ratio == 0.0`.

## Tessendorf Phillips-spectrum 2D FFT ocean and buoyancy

[ocean.blood](ocean.blood) provides:

- **Radix-2 Cooley-Tukey 1D/2D FFT (`Complex`, `fft_1d`, `ifft_1d`, `fft_2d`, `ifft_2d`):** Double-precision power-of-two spectral transforms achieving `< 1e-11` round-trip error and exact Parseval energy conservation.
- **Tessendorf (2001) Phillips Ocean (`OceanConfig`, `OceanSpectrum`, `OceanGrid`, `OceanSample`):** Finite-depth dispersion `omega(k) = sqrt(g * |k| * tanh(|k| * depth))`, Hermitian-symmetric time evolution (`|Im| < 1e-9`), spectral gradients for exact unit normals, choppy horizontal displacement, Jacobian determinant whitecap foam folding, orbital fluid velocities, and periodic fixed-point-inverted buoyancy sampling (`sample_buoyancy`).

## Hillaire (2020) atmospheric sky, volumetric clouds, and ephemeris

[atmosphere.blood](atmosphere.blood) provides:

- **Atmospheric scattering.** `AtmosphereLut` precomputes Rayleigh, Mie and ozone transmittance and Hillaire isotropic multi-scattering. `sample_transmittance` accepts altitude in kilometres and a zenith cosine. Rays through the planet return zero. At sea level a horizontal ray reaches the sky.
- **Local sky and aerial perspective.** `eval_sky` and `eval_aerial_perspective` take a local Y-up frame in metres. Only the observer's altitude changes the radial origin, with negative heights clamped to sea level. The cloud field retains horizontal world coordinates.
- **Volumetric Cloud Raymarcher (`CloudLayerConfig`, `march_clouds`):** 3D multi-octave Worley-Perlin density field inside `[altitude_min_m, altitude_max_m]` with sun-direction optical depth marching, dual-lobe Henyey-Greenstein phase, and Beer-Powder lighting.
- **Time of day.** `compute_ephemeris` uses seasonal solar declination and a simplified 29.530588-day lunar cycle. In this model the new moon aligns with the sun and the full moon points opposite it. Use these directions and irradiance scales for lighting.

## Verification

Run `blood --frozen --read-only-store test pkg/terrain --release --engine native` after syncing the workspace with `blood --frozen check`.
