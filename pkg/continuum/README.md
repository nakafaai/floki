# Floki continuum

`floki_continuum` is the canonical 100% Pure Blood library package for Floki's unified sparse GPU continuum physics: 240 Hz APIC/FLIP incompressible liquid, Hu et al. SIGGRAPH 2018 MLS-MPM elastoplastic solids (snow, wet mud, sand, and Neo-Hookean elastic media), and sparse `8x8x8` brick smoke/fire/pyro combustion.

It declares zero host capabilities (`caps: []`), zero FFI imports, and zero `std.Unsafe`, building directly on `abi`, `floki_core`, `floki_math`, and `floki_sim_core` (`SolverBudget` ceilings and two-way Newton's 3rd Law `CouplingLedger`).

## Exports

- **Cross-backend GPU ABI (`abi.blood`):** `@repr(C) @derive(Copy, Eq, abi.C, abi.Metal, abi.Hlsl)` records with exact 4-byte scalar layouts and little-endian codecs: `ContinuumParticle` (64 B), `SparseBrickHeader` (32 B), `PyroVoxelCell` (32 B), and `ContinuumDispatchParams` (48 B), plus `c_header()`, `hlsl_header()`, and `metal_header()`.
- **Pure Blood GPU compute shaders (`shaders.blood`):** standalone C11 header (`CONTINUUM_C_HEADER`), HLSL ABI header (`HLSL_CONTINUUM_ABI_HEADER`), Direct3D 12 `cs_5_1` and `cs_6_0` compute kernels (`floki_continuum_p2g`, `floki_continuum_grid_step`, `floki_continuum_g2p`, `floki_pyro_advect`), and Metal 3 compute translation unit (`MSL_CONTINUUM_SRC`).
- **Sparse `8x8x8` voxel brick grid (`sparse_grid.blood`):** deterministic spatial-hashed sparse brick allocator with negative-coordinate floor division, strict `floki_sim_core.SolverBudget` brick and VRAM enforcement, quadratic B-spline weights, and trilinear sampling without allocating unoccupied bricks.
- **Unified 240 Hz APIC/FLIP and MLS-MPM solver (`mpm_apic.blood`):** APIC/FLIP liquid with sparse pressure projection, free-surface handling, buoyancy, drag, and two-way `floki_sim_core.CouplingLedger` Newton's 3rd Law impulse exchange with rigid bodies and cloth; plus MLS-MPM snow (3x3 SVD singular-value clamping), wet mud and sand (Drucker-Prager yield projection), and Neo-Hookean elastic solids with `det(F) > 0` clamping and machine-precision linear momentum conservation.
- **Sparse Pyro solver and BLAKE3 checkpoints (`pyro.blood`):** sparse `8x8x8` brick smoke and fire solver with semi-Lagrangian and clamped MacCormack advection, thermal buoyancy, vorticity confinement, combustion heat release, OpenVDB-ready sorted sparse brick iteration, and bit-exact BLAKE3-verified `ContinuumCheckpoint` serialization and restore.

## Offline verification

Run the CPU torture suite without a GPU or host capabilities:

```sh
blood --frozen test pkg/continuum
```
