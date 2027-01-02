# Floki continuum

`floki_continuum` provides 240 Hz liquid, solid and combustion models. Use the [resident sparse solver](#resident-sparse-continuum) for device simulation. The standalone shader declarations, CPU worlds and bounded dam and plume trials have separate layouts and evidence.

It declares zero host capabilities (`caps: []`), zero FFI imports, and zero `std.Unsafe`, building directly on `abi`, `floki_core`, `floki_math`, and `floki_sim_core` (`SolverBudget` ceilings and two-way Newton's 3rd Law `CouplingLedger`).

## Exports

- **Cross-backend GPU ABI ([`abi.blood`](abi.blood)):** `@repr(C) @derive(Copy, Eq, abi.C, abi.Metal, abi.Hlsl)` records with exact 4-byte scalar layouts and little-endian codecs: `ContinuumParticle` (64 B), `SparseBrickHeader` (32 B), `PyroVoxelCell` (32 B), and `ContinuumDispatchParams` (48 B), plus `c_header()`, `hlsl_header()`, and `metal_header()`.
- **Pure Blood GPU compute shaders ([`shaders/headers.blood`](shaders/headers.blood), [`shaders/hlsl.blood`](shaders/hlsl.blood), [`shaders/metal.blood`](shaders/metal.blood)):** standalone C11 header (`CONTINUUM_C_HEADER`), HLSL ABI header (`HLSL_CONTINUUM_ABI_HEADER`), Direct3D 12 `cs_5_1` and `cs_6_0` compute kernels (`floki_continuum_p2g`, `floki_continuum_grid_step`, `floki_continuum_g2p`, `floki_pyro_advect`), and Metal 3 compute translation unit (`MSL_CONTINUUM_SRC`).
- **Sparse `8x8x8` voxel brick grid ([`sparse_grid.blood`](sparse_grid.blood)):** deterministic spatial-hashed sparse brick allocator with negative-coordinate floor division, strict `floki_sim_core.SolverBudget` brick and VRAM enforcement, quadratic B-spline weights, and trilinear sampling without allocating unoccupied bricks.
- **CPU APIC/FLIP and MLS-MPM reference ([`mpm/constitutive.blood`](mpm/constitutive.blood), [`mpm/world.blood`](mpm/world.blood), [`mpm/step.blood`](mpm/step.blood)):** built directly on `floki_math.Mat3` and `floki_math.svd3`, providing APIC/FLIP liquid with sparse pressure projection, free-surface handling, buoyancy, drag, and two-way `floki_sim_core.CouplingLedger` Newton's 3rd Law impulse exchange with rigid bodies and cloth; plus MLS-MPM snow (3x3 SVD singular-value clamping), wet mud and sand (Drucker-Prager yield projection), and Neo-Hookean elastic solids with `det(F) > 0` clamping and machine-precision linear momentum conservation.
- **CPU sparse Pyro solver and BLAKE3 checkpoints ([`pyro/state.blood`](pyro/state.blood), [`pyro/step.blood`](pyro/step.blood), [`pyro/checkpoint.blood`](pyro/checkpoint.blood)):** sparse `8x8x8` brick smoke and fire solver with semi-Lagrangian and clamped MacCormack advection, thermal buoyancy, vorticity confinement, combustion heat release, OpenVDB-ready sorted sparse brick iteration, and bit-exact BLAKE3-verified `ContinuumCheckpoint` serialization and restore.

## Resident sparse continuum

The [Blood API](resident/topology.blood) advances one medium on a fixed set of 1 to 64 disjoint or adjacent 8 × 8 × 8 bricks for 1 to 1,200 ticks at 240 Hz. Select [the generated source](resident/program.blood) and a matching `SparsePhase` in [the sealed solver](../gpu/solver/sparse.blood). The checked examples in [fixtures_tests.blood](../cli/continuum/fixtures_tests.blood) construct all three inputs. These are procedural API calls. The world JSON and the E01 and E02 trials below keep their own contracts.

1. Choose unique brick coordinates in −4096 through 4095 and a pitch of 0.01 through 1 m. Include every particle's quadratic support for its entire trajectory and the positive pressure faces. An unallocated gas face is closed except at the top, where outward flow vents. The domain stays sparse throughout the run.
2. Call `SparseDomain.encode(medium, particle_count)`. Each 40-byte record includes signed coordinates, counts, pitch, FLIP weight and six neighbor slots. Pass zero particles for fire. Within each brick X advances first, then Y, then Z.
3. Append 1 to 65,536 [points](resident/particle.blood) in ID order with `point.encode(mut state)?`, or one `CombustionCell` per node with `cell.encode(id, mut state)?`. Start at tick zero. Positions use metres, velocities m/s, masses kg, rest volumes m³ and affine rates s⁻¹. Use identity deformation and a plastic volume ratio of one for undeformed points. Liquid has material 0. Snow, wet mud, dry sand and rubber use 1, 2, 3 and 4 respectively.
4. Call `floki_gpu.solver_sparse(target, move input, budget)?` with `.Dxil` or `.MetalSource`. The [device tests](../cli/continuum/device_tests.blood) submit that plan with `solver_windows_batched` or `apple_probe.run_solver`. Each stage depends on the preceding storage barrier. The host supplies no intermediate state. SPIR-V is unsupported by this recorder.
5. Read the terminal state using `plan.outputs()` after `plan.verify(completion)?`. A 4-byte fault word follows the point or gas rows. Particle runs also return 32 bytes per grid node and liquid adds 16 bytes per pressure row. These are endpoints. Multi-tick execution checks clock continuity at the endpoint and pass order throughout the run. It does not record every intermediate field.

### Equations and limits

The [transfer kernels](resident/transfer.blood) use the quadratic basis and affine moments of [Jiang et al.](https://www.andyselle.com/papers/24/). The grid accumulates mass and separate positive and negative momentum in units of 2⁻²⁰ kg and 2⁻²⁰ kg m/s. A magnitude or accumulated lane above 2³⁰ − 1 sets a persistent fault. Gravity acts at 9.81 m/s². FLIP weight zero gathers the new grid velocity and one adds the interpolated change to the prior particle velocity.

The [two-level pressure solve](resident/multigrid.blood) uses forward divergence and backward gradient, with zero pressure outside occupied nodes. Each of six V-cycles applies two fine sweeps, four coarse sweeps and three fine sweeps. The fine grid uses red-black successive over-relaxation with a factor of 1.25. The coarse grid uses red-black Gauss-Seidel. The 126 passes fit in a single submission per tick. Each 4 × 4 × 4 coarse tile covers one fine brick. Restriction averages the residual with a factor of four for squared spacing. Exposed fine cells receive weight 2/3 during restriction and prolongation. Pressure is stored as Δt p / (ρ Δx), in m/s. See [Bridson and Müller-Fischer](https://www.cs.ubc.ca/~rbridson/fluidsimulation/) and the [multigrid pressure study](https://www.cs.cit.tum.de/fileadmin/w00cfj/cg/Research/Publications/2015/Fluid_simulation/MG-Poisson.pdf). The fixed sweep count is a bounded solve. The reader rejects excessive residual or divergence.

[MLS-MPM](https://yuanming.taichi.graphics/publication/2018-mlsmpm/) adds the stress impulse before scatter. The [material model](resident/constitutive.blood) uses corotated [snow](https://www.andyselle.com/papers/21/) with principal stretches limited to 0.975 through 1.0075, compressible Neo-Hookean rubber, a von Mises return for mud and a [Drucker-Prager return](https://www.cs.ucr.edu/~craigs/papers/2016-sand/paper.pdf) at 32° for sand. These are model parameters, without measured calibration for a particular specimen. Trial or returned determinants at or below 10⁻⁵ reject the run.

[Combustion](resident/combustion.blood) transports fuel, smoke including soot, and heat above 300 K by first-order face flux in three dimensions. Each pair of neighbors computes the same transferred amount from the donor value and face speed before subtracting or adding it. The shader corrects the quotient with the division remainder so a rounded reciprocal does not bias every face in the same direction. At an open top face the outgoing amount also feeds the vent counters. At 450 K and above, the burn rate is 8 s⁻¹, limited by available fuel. Each kg/m³ burned yields 1 kg/m³ smoke, including 0.6 kg/m³ soot, and 1,800 K of excess heat. The velocity update uses buoyancy and [vorticity confinement](https://graphics.stanford.edu/papers/smoke/). The final channels include cumulative vent losses and soot-weighted Planck radiance at 610, 550 and 465 nm, relative to 550 nm at 2,000 K. Outgoing flux above one cell volume per tick is a fault. This bounded model has no oxygen chemistry or radiative cooling.

### Numerical verification

The [independent checks](../cli/continuum/oracle_tests.blood) reconstruct the 3D contraction, affine moments, diagonal stress and return maps, signed boundary crossings and open vent. The [dense reference](../cli/continuum/pressure_tests.blood) deposits a 64 kg cube at 125 and 62.5 mm pitch, then solves its Dirichlet pressure equation in double precision by conjugate gradients. Both resolutions require relative L² pressure error below 0.0001, residual and divergence below 1% of the initial norm, peak absolute divergence below 0.0001 s⁻¹ and nonzero coarse correction. These exactly representable deposits must preserve total mass within 10⁻¹² kg and net momentum within 10⁻⁶ kg m/s per axis.

The general endpoint reader combines a 5% relative norm with a 10⁻⁵ m/s RMS floor over occupied nodes only. The reader derives the shell weight from the six neighboring masses. Deposited mass error is bounded by 27 half-quanta per particle plus one part per million for FP32 conversion. The reader checks all projected velocity components including exposed negative faces on empty bricks. It recomputes radiance in double precision with a 2 × 10⁻⁵ relative tolerance plus 1.2 × 10⁻³⁸ for subnormal flush. Zero soot requires zero emission.

The [negative-flow fixture](../cli/continuum/transport_tests.blood) moves hot, soot-free smoke west, down and back at 125, 62.5 and 31.25 mm pitch. The [reader controls](../gpu/continuum/observations_tests.blood) bracket the 5% projection and scatter quantization limits. The device controls include reversed particle order, missing support, overflowing scatter, unstable transport and rehashed corrupt endpoints. Test-only double-precision [pressure](reference/pressure_tests.blood), [transfer](reference/transfer_tests.blood), [material](reference/plasticity_tests.blood) and [gas](reference/combustion_tests.blood) calculations never generate device state.

With exclusive access to the selected device after the workspace check, run the matching native test below. A compiler result alone establishes no device behavior.

```sh
blood --frozen --read-only-store test --release --engine native --show-output pkg/cli/continuum/device_tests.blood
```

The [CPU reaction test](reference/combustion_tests.blood) isolates one hot cell for 1/240 s without advection or cooling. Starting at 1 kg/m³ of fuel and 1,200 K, it compares one, two and four Euler steps against exponential decay at 8 s⁻¹. The absolute fuel error must decrease with each halving. The test checks heat and soot against fuel consumed and keeps a 400 K control below ignition. This [time step comparison](../cli/README.md#compare-cpu-time-steps) is independent of the three spatial pitches in the transport test.

## Bounded liquid and fire trials

The [dam](effects/dam.blood) and [plume](effects/plume.blood) have fixed domains and a 1,200-tick clock at 240 Hz. Their integer layouts allow exact CPU replay. Call `DamBreak.new()` or `RisingPlume.new()`, advance with `step_tick()` and inspect `particles()` or `cells()`. A step beyond five seconds fails. These specializations have their own feedback layouts. The sparse world and checkpoint layouts above remain separate.

The dam starts with 32 by 48 by 16 water particles at 25 mm pitch. Gravity loads a closed gate for 48 ticks, then its lower edge rises one 50 mm grid row every six ticks. The liquid uses the quadratic spline and nonnegative pressure law from the MPM solver with a 36 kPa bulk modulus, zero viscosity and pure APIC transfer. A 48 by 32 by 16 grid includes the support halo. Each particle sends exactly 4,096 integer mass units to its 27-node stencil. The grid integrates gravity and slip boundaries before the return transfer reconstructs the full affine velocity and updates volume.

The plume fills a 32 by 64 by 32 volume at 25 mm pitch. A circular bottom burner injects fuel and smoke, heats the gas and entrains it at 0.6 m/s until tick 564. The bounded solver uses the Pyro ignition, burn, heat release, soot, buoyancy and cooling coefficients. It transports fuel, smoke and excess heat by upward face flux and lateral diffusion with insulated sides and an open top. Only vertical velocity is evolved. Each cell reports the fuel burned and the mass vented through the top so a reader can balance the tracer budget independently.

### Compute contract

Use [`effect_hlsl_source(plume)` or `effect_metal_source(plume)`](effects/kernels.blood) with `false` for the dam and `true` for the plume. Dispatch 64 threads per group along X. Each row contains little-endian signed 32-bit words. Site IDs run from zero with X fastest, then Y, then Z. The tick begins at zero and advances in the kernel. Bind storage at Metal slots 6 and 7 or HLSL u0 and u1 respectively.

| Entry | Groups | First buffer | Second buffer |
| --- | ---: | --- | --- |
| `floki_dam_clear` | 384 | Unbound | Clear 24,576 nodes of 16 bytes |
| `floki_dam_scatter` | 384 | Read liquid | Accumulate node mass and momentum atomically |
| `floki_dam_grid` | 384 | Read tick | Normalize and update node velocities |
| `floki_dam_gather` | 384 | Update liquid in place | Read nodes |
| `floki_dam_observe` | 6 | Read updated liquid | Unbound |
| `floki_plume_step` | 1,024 | Read prior cells | Write next cells |
| `floki_plume_observe` | 16 | Unbound | Read updated cells |

Insert a storage barrier after each pass. The [observation kernels](effects/observation.blood) write a separate 32-byte record per lane at Metal slot 8 or HLSL u2. Bind a new range on each tick, 12,288 bytes for the dam or 32,768 for the plume. Observe the dam after gather and the plume before swapping its two cell buffers. Each lane visits 64 sites at a stride of 384 or 1,024. The first two unsigned words record the absolute tick and the lane index.

* The dam records particle mass, deposited grid mass, the leading X coordinate, the largest absolute velocity component and both extremes of the volume ratio.
* The plume records fuel plus smoke, vented mass, burned fuel, generated soot, peak heat and the highest hot, smoky layer, counting from one. A height of zero means that no layer qualified.

The [resident reader](../gpu/solver/transport.blood) checks each tick against the mass balance and reconciles the last observation with the complete terminal field. Return the field first, then the observation records in tick order. Neither solve requires an intermediate host transfer.

* Each 80-byte liquid row holds tick, ID, milligrams, grid mass at the matching node index, XYZ position, volume ratio, XYZ velocity and a row-major 3 by 3 affine matrix. Subtract one grid unit from each position coordinate to place the tank origin. Positions, velocities, affine rates and grid masses use 12 fractional bits in units of cells, cells per tick, inverse ticks and particle masses. The volume ratio uses 14 fractional bits.
* Each 32-byte plume row holds tick, ID, fuel, smoke, excess temperature, upward velocity, burned fuel and vented material. Densities have 16 fractional bits in kg/m³. Temperature has eight fractional bits in kelvin above 300 K. Velocity has 12 fractional bits in cells per tick.

The [integration law](effects/kernels.blood) in `effect_evolution_source` identifies the equations in the physical reference. Each [device plan](../gpu/solver/continuum.blood) also pins the complete shader, including its observation pass. Changing the measurement code therefore requires a new shader check even when every simulated state is identical.

The [CPU reference observer](../cli/torture/continuum/metrics.blood) reads the raw rows after every tick. E01 records the first crossing of a plane 1.2 m from the left tank wall. E02 records the first cell at or above 0.4 m with both smoke and a temperature at least 10 K above ambient. The particle counter includes all liquid IDs from tick one. The plume has zero particles and 65,536 fixed cells. [Regression tests](../cli/torture/continuum/trial_tests.blood) pin the CPU reference including every state digest. Compiling these sources checks the offline interface. Device evidence requires a completed dispatch history and verification of every returned row.

## Offline verification

Run the CPU torture suite without a GPU or host capabilities:

```sh
blood --frozen test pkg/continuum
```
