# GPU compute particles, curl turbulence, ribbons, beams, and projected decals

`floki_vfx` is a Layer 3 zero-capability (`caps: []`) 100% Pure Blood library package for Niagara-class GPU compute VFX built on `abi`, `floki_core`, `floki_math`, `floki_sim_core`, `floki_graph`, and `floki_gpu`. Every GPU buffer record derives C11, HLSL, and Metal 3 layouts directly from `@repr(C)` Blood definitions, and all HLSL (`cs_6_0`/`cs_6_6`) and Metal 3 compute shaders are emitted purely from Blood with zero `.hlsl`, `.metal`, `.c`, or `.h` source files.

## GPU particle pool, modular emitter stack, and dual collision

[particles.blood](particles.blood) implements the GPU-ready particle pool (`GpuParticle`, `VfxEmitterUniforms`, `VfxCameraUniforms`, `VfxIndirectDrawArgs`, `VfxDecalGpu`, `EmitterConfig`, `ParticlePool`) and both live collision backends:

- **Modular Niagara emitter stack:** continuous rate + scheduled bursts, point/sphere/cone/box/area-weighted mesh-triangle spawn shapes, `OnDeath` and `OnCollision` sub-emitters, gravity, wind-relative linear and quadratic drag, point attractors/repulsors, swirl vortices, 3D divergence-free curl turbulence, over-life size/opacity/color curves, flipbook atlas frame interpolation (`FlipbookSpec`), and 3D quaternion-spinning mesh particles (`MeshParticleConfig`).
- **Brick SDF Atlas collision (`VfxBrickSdfAtlas`):** sparse 8x8x8 signed-distance bricks governed by `floki_sim_core.SolverBudget`, trilinear distance interpolation, central-difference surface normals, analytic plane/SDF/AABB fallback colliders, restitution + tangential friction reflection, and optional two-way Newton's 3rd Law `floki_sim_core.CouplingLedger` impulse recording (`step_with_coupling`).
- **Reversed-Z Depth Buffer collision (`ReversedZDepthBuffer`):** projects particles through Floki's `perspective_reversed_z_infinite` view-projection matrix, detects crossings inside the `[depth_rev_z - thickness, depth_rev_z]` slab, reconstructs camera-facing world normals from closest-depth neighboring pixels, and reflects or kills colliding particles.
- **Determinism:** deterministic PCG32 with `u64` state and bit-exact 64-hex BLAKE3 pool digests (`ParticlePool.blake3_hex`).

A tick rounds age in binary32 before testing expiry. Size curves multiply the original spawn size, including after a zero. The SDF reserves `+band` for exterior or saturated samples. Choose a band wider than the particle radius for complete brick coverage. Analytic colliders remain available outside the bricks. Each impact records incoming minus outgoing velocity so the target impulse includes friction.

## 3D divergence-free curl noise and GPU bitonic sort

[curl_sort.blood](curl_sort.blood) provides incompressible turbulence and back-to-front alpha-blending order:

- **Analytic 3D curl noise (`curl_noise_3d`, `curl_potential_3d`, `curl_noise_divergence`):** multi-octave C2-continuous 3D quintic gradient vector potential with exact analytic spatial derivatives and time evolution, satisfying `|div(curl(psi))| < 1e-6` numerically across 3D probe grids.
- **Bitonic sort network (`VfxSortEntry`, `bitonic_sort_schedule`, `bitonic_sort_step`, `bitonic_sort_particles`):** GPU-exact power-of-two compare-and-swap schedule (`k = 2, 4, ..., N`; `j = k/2, ..., 1`) sorting back-to-front by camera depth with deterministic tie-breaking, arbitrary non-power-of-two sentinel padding, and strict NaN/Inf rejection.

## Camera-facing ribbons, lightning beams, and projected decals

[ribbons_decals.blood](ribbons_decals.blood) provides trail meshes, procedural beams, and spatially partitioned decals:

- **Ribbons and beams (`build_ribbon_mesh`, `build_beam_mesh`):** age-sorted camera-facing trails (`tangent x view_dir`) with stretch-free cumulative arc-length UVs, width/color-over-length curves, clamped miter joins at corners and separate incoming and outgoing pairs at 180-degree hairpins, plus pinned-endpoint lightning/laser beams with midpoint displacement and 3D curl-noise jitter.
- **Projected decals (`DecalVolume`, `project_decal_from_depth`, `DecalPool`):** oriented decal boxes reconstructing world positions and surface normals from `ReversedZDepthBuffer` into local cube `[-0.5, 0.5]^3` with normal angle-fade attenuation, atlas sub-UV slicing, hole reuse before FIFO eviction, linear lifetime fade and expiration, and `floki_graph.CellCoord` spatial queries.

## Pure Blood HLSL SM 6.x and Metal 3 compute shaders

[vfx_shaders.blood](vfx_shaders.blood) emits derived C11/HLSL/Metal ABI headers (`vfx_c_header`, `vfx_hlsl_header`, `vfx_metal_header`), D3D12-safe 2D (`<= 65535` per axis) dispatch sizing via `floki_gpu.IndirectDispatchArgs`.

## Verification

Run the VFX verification suite after syncing the workspace with `blood --frozen check`:

```sh
blood --frozen --read-only-store test --release --engine native pkg/vfx
```
