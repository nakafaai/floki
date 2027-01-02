# GPU compute particles, curl turbulence, ribbons, beams, and projected decals

`floki_vfx` is a zero-capability (`caps: []`) Blood library for particle simulation and geometry built on `abi`, `floki_core`, `floki_math`, `floki_sim_core`, `floki_graph`, [`floki_pass`](../pass/README.md) for shader target selection, and `floki_gpu`. The `floki_gpu` edge grants its declared FFI when Blood locks the graph. VFX declares no symbols or callbacks of its own. Shared records derive C11, HLSL, and Metal 3 layouts directly from `@repr(C)` Blood definitions.

## GPU particle pool, modular emitter stack, and dual collision

[particles/](particles/) implements the GPU-ready particle pool (`GpuParticle`, `VfxEmitterUniforms`, `VfxCameraUniforms`, `VfxIndirectDrawArgs`, `VfxDecalGpu`, `EmitterConfig`, `ParticlePool`) using `floki_core`'s little-endian binary codecs (`push_f32_le`, `read_f32_le`, `read_u32_le`) directly across particle records, compute upload packing, and effect kernel batches, alongside both live collision backends across [`records.blood`](particles/records.blood), [`emitter.blood`](particles/emitter.blood), [`atlas.blood`](particles/atlas.blood), [`depth_buffer.blood`](particles/depth_buffer.blood), [`pool.blood`](particles/pool.blood), and [`step.blood`](particles/step.blood) (with colocated [`pool_tests.blood`](particles/pool_tests.blood)):

- **Modular emitter stack:** continuous rate + scheduled bursts, point/sphere/cone/box/area-weighted mesh-triangle spawn shapes, `OnDeath` and `OnCollision` sub-emitters, gravity, wind-relative linear and quadratic drag, point attractors/repulsors, swirl vortices, 3D divergence-free curl turbulence, over-life size/opacity/color curves, flipbook atlas frame interpolation (`FlipbookSpec`), and 3D quaternion-spinning mesh particles (`MeshParticleConfig`).
- **Brick SDF Atlas collision (`VfxBrickSdfAtlas`):** sparse 8x8x8 signed-distance bricks governed by `floki_sim_core.SolverBudget`, trilinear distance interpolation, central differences for brick normals, analytic plane, sphere, box and capsule gradients, restitution + tangential friction reflection, and optional two-way Newton's 3rd Law `floki_sim_core.CouplingLedger` impulse recording (`step_with_coupling`).
- **Reversed-Z Depth Buffer collision (`ReversedZDepthBuffer`):** projects the endpoint with Floki's `perspective_reversed_z_infinite` matrix. Its binary32 depth must lie in the inclusive `[depth_rev_z - thickness, depth_rev_z]` slab. Reconstruct each sample by transforming `(ndc_x, ndc_y, 0, 1)` with the inverse matrix to get the world ray, multiplying its XYZ by `near_plane / depth_rev_z` and adding the eye position in binary32. Compute tangents from the camera-relative offsets before adding the eye. Test the incoming velocity against the normal with an ordered binary32 dot product. Tangential motion makes no impact. The segment must move into and reach or cross the tangent plane reconstructed at that pixel, using the closest valid depth neighbors or the camera direction when neighbors are missing. This screen-space test can miss surfaces at other pixels or beyond the slab. It cannot certify a continuous sweep through the scene.
- **Determinism:** deterministic PCG32 with `u64` state and bit-exact 64-hex BLAKE3 pool digests (`ParticlePool.blake3_hex`).

Particle sampling rounds the PCG fraction, range endpoints, scaled offsets and sums to binary32. Spawn shapes combine uploaded vertices or dimensions with the uploaded origin before the first force step. A tick rounds age in binary32 before testing expiry. [Particle motion](particles/step_vector.blood) uses the same binary32 attractor and vortex nodes as the upload. [Particle curl](particles/step_curl.blood) accumulates the gradient contributions and octaves in binary32. The public curl functions retain double precision. A coincident point exerts no pull. A positive maximum radius includes the boundary. Velocity, displacement and the new position round separately before collision tests. Flipbook lookup rounds age times frame rate before wrapping or clamping the phase. Size curves multiply the original spawn size, including after a zero. The SDF reserves `+band` for exterior or saturated samples. Grid coordinates, interpolation along X, Y and Z, and half-cell normal differences use binary32. Interior box face ties prefer X, then Y, then Z. Choose a band wider than the particle radius for complete brick coverage. Analytic colliders remain available outside the bricks. Particle simulation evaluates their uploaded coefficients and compares distance strictly below the uploaded radius. Tangency produces no SDF event. `query_surface`, `reconstruct_world_pos` and `reconstruct_world_normal` are double-precision host geometry queries. Decals compare neighbor depth differences in double precision and retain details smaller than a binary32 world-space step at a distant camera. Particles compare in binary32. Each path prefers the positive axis on an exact tie. Each impact records incoming minus outgoing velocity so the target impulse includes friction.

The host stops both particle paths at the first octave whose binary32 amplitude is zero. A disabled field uploads zero octaves. For active octaves, the host checks the range of the scaled derivatives before weighting them. It bounds each curl component by 18 times the octave frequency. A frame also checks the time shift and the squared velocity contribution of the accumulated curl before advancing the pool or the emission schedule. Keep the transformed noise coordinates within the signed 32-bit lattice.

## 3D divergence-free curl noise and GPU bitonic sort

[particles/curl_sort.blood](particles/curl_sort.blood) provides incompressible turbulence and back-to-front alpha-blending order:

- **Analytic 3D curl noise (`curl_noise_3d`, `curl_potential_3d`, `curl_noise_divergence`):** multi-octave C2-continuous 3D quintic gradient vector potential with exact analytic spatial derivatives and time evolution, satisfying `|div(curl(psi))| < 1e-6` numerically across 3D probe grids.
- **Bitonic sort network (`VfxSortEntry`, `bitonic_sort_schedule`, `bitonic_sort_step`, `bitonic_sort_particles`):** power-of-two compare-and-swap schedule (`k = 2, 4, ..., N`; `j = k/2, ..., 1`) sorting back-to-front by camera depth with deterministic tie-breaking, arbitrary non-power-of-two sentinel padding, and strict NaN/Inf rejection.

## Camera-facing ribbons, lightning beams, and projected decals

[ribbons_decals.blood](ribbons_decals.blood) provides trail meshes, procedural beams, and spatially partitioned decals:

- **Ribbons and beams (`build_ribbon_mesh`, `build_beam_mesh`):** age-sorted camera-facing trails (`tangent x view_dir`) with stretch-free cumulative arc-length UVs, width/color-over-length curves, clamped miter joins at corners and separate incoming and outgoing pairs at reversals or whenever a miter would invert a camera-facing triangle, plus pinned-endpoint lightning/laser beams with midpoint displacement and 3D curl-noise jitter.
- **Projected decals (`DecalVolume`, `project_decal_from_depth`, `DecalPool`):** oriented decal boxes reconstructing world positions and surface normals from `ReversedZDepthBuffer` into local cube `[-0.5, 0.5]^3` with normal angle-fade attenuation, atlas sub-UV slicing, hole reuse before FIFO eviction, linear lifetime fade, expiration, and `floki_graph.CellCoord` spatial queries. `DecalPool.push` rejects already expired decals before changing a slot or the eviction order. Nonpositive lifetimes remain permanent.

## Compute upload and dispatch

[particles/upload.blood](particles/upload.blood) packs the authored modules. [vfx_shaders.blood](vfx_shaders.blood) assembles the stage modules under [shaders/](shaders/) (`spawn.blood`, `forces.blood`, `collision.blood`, `sort.blood`, `sim.blood`) and emits the complete translation units with `vfx_hlsl_source()` and `vfx_metal_source()`. The functions `vfx_c_header()`, `vfx_hlsl_header()` and `vfx_metal_header()` expose the scalar ABI. The host owns allocation, uploads, command recording, fences, draw consumption and readback. Ribbon triangles and decal descriptors have separate consumers.

### Initialization

Use a positive particle capacity `N <= 2^30` and `P = next_power_of_two(N)`. Check device buffer and memory limits before allocating. Sizes below are bytes. Layouts are little-endian, with 4-byte scalar fields. Use each backend's required allocation and binding alignment. For example, round a 320-byte D3D12 constant buffer view to 512 bytes.

1. Call `vfx_upload(config, N, atlas, width, height)` when the authored configuration, atlas or depth dimensions change. Use an empty atlas and zero depth dimensions for disabled collision inputs. Keep one `EmissionSchedule {}` per emitter. Call `schedule.frame(upload, config, tick, end_time, dt)` exactly once per simulated tick, with times in seconds and the end time including this step. Bind the returned uniforms, the upload's nodes and voxels, and the matching depth and camera data. The camera must use Floki's infinite reversed-Z perspective. Its clip W gives signed forward depth. Use `VfxCameraUniforms.from_matrices` to pack the forward row. It divides XYZ by the largest absolute component before narrowing the ratios and scale to binary32, then multiplies them to store the row. [Depth projection](particles/depth.blood) and sorting recover the ratios from that uploaded row, accumulate XYZ products in order, restore the scale and add the translation. Equal binary32 keys use ascending slot order. An analytical tie can still produce unequal keys after rounding. Even a one-bit difference in positive depth orders the farther particle first.
2. Seed counters with `vfx_initial_counters(N, seed)`. Initialize the free stack to `[N-1, ..., 0]` and particles to `GpuParticle.dead()`. Live input and output buffers must be distinct. Empty bindings still need valid descriptors with room for at least one element. Empty ranges are never sampled.
3. Compute the particle grid with `vfx_dispatch_args_for_count(N)` and the sort grid with `vfx_dispatch_args_for_count(P)`. Use 64 threads along X per group, Z extent one, and each grid's group count X as its `dispatch_stride_x`. The two-dimensional linear index is `(groupY * strideX + groupX) * 64 + lane`. Set `sort_count = N`, `padded_count = P`, zero the two padding words, and set `draw_vertex_count` to the desired non-indexed vertex count per instance (zero selects six).

### Bindings

| HLSL | Metal buffer | Element and count | Contents |
| --- | ---: | --- | --- |
| b0 | 0 | VfxEmitterUniforms, 320 | Tick, counts, flags, ranges, shapes, forces, collision, curves and mesh settings |
| b1 | 1 | VfxCameraUniforms, 144 | Row-major view-projection and inverse, eye, near distance |
| b2 | 2 | VfxBitonicSortUniforms, 32 | Capacity, padded count, current k and j, grid stride and draw count |
| t0 | 3 | VfxNode, 64 each | Upload nodes in element order |
| t1 | 4 | float, 4 × width × height | Reversed depth at x + width × y, top left origin, zero for no surface |
| t2 | 5 | float, 4 × 512 × brick count | Signed distances in metres, X fastest |
| u0 | 6 | uint, 4 × 10 | Persistent counters and RNG state |
| u1 | 7 | uint, 4 × N | Free stack |
| u2 | 8 | uint, 4 × N | Live input indices |
| u3 | 9 | GpuParticle, 96 × N | Persistent particle slots |
| u4 | 10 | VfxParticleAux, 16 × N | Spawn size and angular velocity XYZ in radians per second |
| u5 | 11 | VfxEvent, 64 × 2 × N | Two records per simulation lane |
| u6 | 12 | uint, 4 × N | Live output indices |
| u7 | 13 | uint2, 8 × N | Child jobs with event and rule indices |
| u7 | 13 | VfxSortEntry, 8 × P | Rebind for key preparation and sort |
| u1 | 7 | VfxIndirectDrawArgs, 16 | Rebind for indirect argument generation |
| u2 | 8 | IndirectDispatchArgs, 12 | Rebind for indirect argument generation |

Node offsets count records. Triangle nodes start at zero. Each stores the cumulative area in `aw` and the inclusive upper PCG word in `tag`, calculated as `min(2^32 - 1, floor(cumulative / total * 2^32))` in double precision. An all-degenerate mesh selects its first triangle. Both samplers select the first threshold greater than or equal to the raw word. Size, opacity and RGBA keys, attractors, vortices and child rules follow in order. The next base ends each range. Analytic nodes use kind 1 for planes, 2 for spheres, 3 for boxes and 4 for capsules. The final sorted brick directory stores signed XYZ as three two's-complement words and a float-element offset in `tag`. Voxel indexing within a brick is `x + 8 * (y + 8 * z)`. The dense inspection window from `export_dense_grid` is separate from this upload.

### Ordered stages

Use a UAV barrier or the backend's equivalent write-to-read synchronization between stages and between every sort pass. Keep constants stable until the dispatch consuming them has completed.

| Entry point | Grid | HLSL bindings | Operation |
| --- | --- | --- | --- |
| `vfx_emit_particles` | N | b0, t0, u0-4 | Spawn the first min(requested, free) ordinals by deterministic free-stack position and PCG skip ahead |
| `vfx_simulate_particles` | N | b0-1, t0-2, u0, u2-5 | Advance previous and newly emitted particles, record deaths and contacts |
| `vfx_compact_particles` | One group | b0, t0, u0-3, u5-7 | One lane walks input order, appends freed slots and survivors, reserves child jobs and commits counts |
| `vfx_emit_children` | N | b0, t0, u0-1, u3-7 | Spawn accepted children after survivors in event, rule and child order |
| `vfx_prepare_sort` | P | b1-2, u0, u3, u6-7 | Write clip W and slot for live entries, then sentinel index 0xffffffff for every remaining lane |
| `vfx_bitonic_sort_step` | P | b2, u7 | Dispatch once per pair from `bitonic_sort_schedule(N)`, rebinding stage_k and step_j |
| `vfx_build_indirect_draw` | One group | b0, b2, u0-2 | Write draw and dispatch arguments into their own buffers |

N and P denote item counts passed to the grid helper. The ordered compaction walk is serial. Particle evaluation, child initialization and sorting run across lanes. Children first advance on the next tick. Only age expiry triggers death rules. A kill on impact retains the hit event. Each child starts with just the alive flag. A draw indexes particles through the first live count of sorted entries, with lower slot indices first on equal depth. Transition arguments to indirect use and the particle and sort buffers to shader reads before drawing. The dispatch arguments cover the final live count, so they cannot replace the capacity grids above. Swap live input and output bindings for the next tick. Restore free stack and job bindings after their aliases. Never swap the free stack with the draw arguments.

### Check individual effects

[`EffectParticles`](effect_kernels/particles.blood) uses `ParticlePool.spawn_custom` and `step_dual_collision` with stable site indices. [`EffectLayers`](effect_kernels/layers.blood) builds and sorts indexed ribbons or projects a decal from the nearest depth sample. `EffectBatch` ([`recipe.blood`](effect_kernels/recipe.blood)) supplies immutable input and resident state to `floki_effect_step` ([`shader.blood`](effect_kernels/shader.blood)) with one grid of 64-thread groups per tick. Bind structured `uint` input at `t0` (Metal 3) and state at `u0` (Metal 6). Insert a barrier before copying or reusing state. [`EffectFrame.readback`](effect_kernels/readback.blood) compares each returned row with a CPU oracle after completion.

### Readback

After the producing barrier, copy into staging memory, wait for the submission fence and read only active ranges. Counters 0 through 9 are live, free, next PCG low and high, primary spawns, deaths including impact kills, child spawns, contacts, and child-start PCG low and high. Live plus free equals N. The start of the free stack through free minus one and the first live output indices partition the pool. Read draw fields in vertex count, instance count, start vertex, start instance order. Dispatch fields are X, Y, Z in groups.

Read exactly two events per simulated input lane, including new primaries. That lane count is final live plus deaths minus children. Event kinds are 0 empty, 1 expired, 2 brick, 3 analytic and 4 depth. The first record carries expiry or SDF and the second carries depth. Each includes the original slot, child trigger (0 none, 1 death, 2 collision), corrected position, normal, incoming normal speed, outgoing velocity and incoming minus outgoing velocity. Multiply that difference by particle mass to recover the target impulse. Associate events with the submitted tick, even if a child already reused the slot.

### Run a resident emitter

Use [`particle_input`](dispatch.blood) to pack a fresh pool with an explicit capacity, seed, tick count, step duration and vertex count. Supply one camera, depth image and collider atlas for the batch. The emitter clock advances before each spawn. Pass the result to [`solver_particles`](../gpu/solver/dispatch.blood) for the same shader target. Request `each_tick` when a comparison needs the intermediate slot lists and event records. Final-only readback omits those earlier frames.

The [hardware comparisons](../cli/particle_device_tests.blood) check saturation, retirement, child activation, slot reuse and sorted draw order against a scalar run. They include a separate analytic impact and reject changed shader input.

## Verification

Use the public emitter API to obtain a compute program. The [offline compiler tests](offline_tests.blood) build their own private probe to check shader compilation without a device.

Run the CPU suite from the workspace root.

```sh
blood pkg fetch
blood --frozen check
BLOOD_NO_VERDICT_CACHE=1 blood --frozen --read-only-store test --release --engine native pkg/vfx
```

For offline HLSL checks, pass the output of `vfx_hlsl_source()` to Windows SDK DXC with `-E` set to each entry above, `-T cs_6_0` and `-T cs_6_6` in separate runs, and `-O3 -WX`. Inspect the resource bindings and strides with `-Fc`. [The offline fixture](offline_tests.blood) emits a separate `vfx_probe_hlsl()` translation unit with loop unrolling hints for constant inputs. Compile it with `-E vfx_probe` and the same profiles and flags. Inspect its 81 constant stores and refresh the pinned source digest and numeric references together when the diagnostic changes. For Metal, use `-fno-fast-math -ffp-contract=off` or equivalent safe math settings with contraction disabled. Source generation and offline compilation do not establish device execution or backend parity. Compare discrete identities and counters exactly on readback. Compare continuous outputs with explicit tolerances for platform-dependent operations such as trigonometry, square roots and division. Do not apply a tolerance to contact, sort or emitter decisions.
