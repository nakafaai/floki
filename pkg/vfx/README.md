# GPU compute particles, curl turbulence, ribbons, beams, and projected decals

`floki_vfx` is a Pure Blood particle simulation and effects geometry library deriving shared C11, HLSL, and Metal 3 layouts directly from `@repr(C)` records.

- **Capabilities (`package.blood`):** `caps: []`. Declares no native symbols or callbacks; the `floki_gpu` dependency carries `allow_ffi: true` for GPU dispatch plans.
- **Dependencies:** [`floki_pass`](../pass/README.md), `abi` (`.Blood`), `floki_core`, `floki_math`, `floki_sim_core`, `floki_graph`, `floki_gpu (allow_ffi: true)`.

## Module map

| Area | Modules | Purpose |
| --- | --- | --- |
| Particles and emitter | [`particles/records.blood`](particles/records.blood), [`particles/emitter.blood`](particles/emitter.blood), [`particles/pool.blood`](particles/pool.blood), [`particles/step.blood`](particles/step.blood), [`particles/step_vector.blood`](particles/step_vector.blood), [`particles/step_curl.blood`](particles/step_curl.blood), [`particles/upload.blood`](particles/upload.blood) | `@repr(C)` ABI records, `EmitterConfig`, deterministic PCG32 `ParticlePool` + BLAKE3 digests, `vfx_upload` / `EmissionSchedule` |
| Collision and sorting | [`particles/atlas.blood`](particles/atlas.blood), [`particles/depth_buffer.blood`](particles/depth_buffer.blood), [`particles/depth.blood`](particles/depth.blood), [`particles/curl_sort.blood`](particles/curl_sort.blood) | Sparse 8x8x8 `VfxBrickSdfAtlas`, `ReversedZDepthBuffer` collision, C2 3D curl noise, bitonic depth sort |
| Ribbons, beams, decals | [`ribbons_decals.blood`](ribbons_decals.blood) | `build_ribbon_mesh`, `build_beam_mesh`, depth-projected `DecalPool` with `floki_graph.CellCoord` indexing |
| Shaders and dispatch | [`vfx_shaders.blood`](vfx_shaders.blood), [`shaders/spawn.blood`](shaders/spawn.blood), [`shaders/forces.blood`](shaders/forces.blood), [`shaders/collision.blood`](shaders/collision.blood), [`shaders/sort.blood`](shaders/sort.blood), [`shaders/sim.blood`](shaders/sim.blood), [`dispatch.blood`](dispatch.blood) | `vfx_hlsl_source()` / `vfx_metal_source()`, ABI headers, `particle_input` pack for [`../gpu/solver/dispatch.blood`](../gpu/solver/dispatch.blood) |
| Effect kernels | [`effect_kernels/particles.blood`](effect_kernels/particles.blood), [`effect_kernels/layers.blood`](effect_kernels/layers.blood), [`effect_kernels/recipe.blood`](effect_kernels/recipe.blood), [`effect_kernels/shader.blood`](effect_kernels/shader.blood), [`effect_kernels/readback.blood`](effect_kernels/readback.blood) | `EffectParticles`, `EffectLayers`, `EffectBatch`, `floki_effect_step`, CPU-oracle `EffectFrame.readback` |

## Emitter stack, collision, curl noise, and trails

- **Modular emitters:** Continuous rate + bursts, point/sphere/cone/box/area-weighted triangle spawn shapes, `OnDeath`/`OnCollision` sub-emitters, gravity, linear/quadratic drag, attractors, vortices, curl turbulence, over-life size/opacity/color curves, `FlipbookSpec`, and spinning mesh particles. Binary32 rounding mirrors GPU uploads (using [`../core/binary_le.blood`](../core/binary_le.blood)); pools hash via `ParticlePool.blake3_hex`.
- **Brick SDF and Reversed-Z collision:** `VfxBrickSdfAtlas` uses `floki_sim_core.SolverBudget`-bounded 8x8x8 bricks plus analytic plane/sphere/box/capsule colliders and optional `CouplingLedger` recording (`step_with_coupling`; band must exceed particle radius; tangency emits no event). `ReversedZDepthBuffer` projects with infinite Reversed-Z, tests `[depth_rev_z - thickness, depth_rev_z]`, and reconstructs neighbor tangents (screen-space only; cannot certify continuous sweeps; host queries and decals stay `f64`).
- **Curl noise and bitonic sort ([`particles/curl_sort.blood`](particles/curl_sort.blood)):** Multi-octave C2 quintic vector potential (`|div(curl(psi))| < 1e-6`, halting at first zero-amplitude f32 octave; keep transformed coords in signed 32-bit lattice). `bitonic_sort_schedule` sorts back-to-front by clip W with deterministic slot tie-breaking, `0xffffffff` sentinel padding, and NaN/Inf rejection.
- **Ribbons, beams, decals ([`ribbons_decals.blood`](ribbons_decals.blood)):** Cumulative arc-length UV trails with clamped/split miters; curl-jittered beams; `DecalPool` projecting into `[-0.5, 0.5]^3` with angle fade, hole reuse before FIFO eviction, permanent nonpositive lifetimes, and pre-mutation expiry rejection.

## GPU compute pipeline and readback

Use capacity `1 <= N <= 2^30` and `P = next_power_of_two(N)`. Build uploads with `vfx_upload`, step `EmissionSchedule.frame` once/tick, pack depth with `VfxCameraUniforms.from_matrices`, seed counters via `vfx_initial_counters(N, seed)` (free stack `[N-1, ..., 0]`, `GpuParticle.dead()`), and size 64-lane 2D grids via `vfx_dispatch_args_for_count`. Exact HLSL (`b0..2`, `t0..2`, `u0..7`) and Metal (`0..13`) layouts live in [`particles/upload.blood`](particles/upload.blood) and [`vfx_shaders.blood`](vfx_shaders.blood).

Insert a storage barrier between every stage and between every bitonic sort pass:

| Entry point | Grid | Role |
| --- | --- | --- |
| `vfx_emit_particles` | `N` | Spawn `min(requested, free)` primaries via deterministic free stack and PCG skip-ahead |
| `vfx_simulate_particles` | `N` | Advance primaries; write up to two `VfxEvent`s/lane (expiry/SDF, then depth) |
| `vfx_compact_particles` | 1 group | Serial walk recycling dead slots, compacting survivors, reserving child jobs, committing counters |
| `vfx_emit_children` | `N` | Spawn accepted children in event/rule/child order (first simulated next tick) |
| `vfx_prepare_sort` | `P` | Write clip W and slot for live particles, `0xffffffff` sentinel for padding |
| `vfx_bitonic_sort_step` | `P` | Dispatch once per `(stage_k, step_j)` pair from `bitonic_sort_schedule(N)` |
| `vfx_build_indirect_draw` | 1 group | Emit `VfxIndirectDrawArgs` and `IndirectDispatchArgs` (never alias free stack with draw args) |

Swap live in/out bindings each tick and restore aliased free-stack/job slots. On readback after fence completion, check `live + free == N`, read `2 * (final_live + deaths - children)` events (`0` empty, `1` expired, `2` brick, `3` analytic, `4` depth), and multiply `v_in - v_out` by mass for impulses. Resident dispatch uses [`particle_input`](dispatch.blood) -> [`../gpu/solver/dispatch.blood`](../gpu/solver/dispatch.blood) (device checks in [`../cli/particle_device_tests.blood`](../cli/particle_device_tests.blood)); standalone effects use `EffectBatch` -> `floki_effect_step` (`t0`/M3, `u0`/M6).

## Verification

```sh
blood pkg fetch
blood --frozen check
BLOOD_NO_VERDICT_CACHE=1 blood --frozen --read-only-store test --release --engine native pkg/vfx
```

For offline compiler checks, compile `vfx_hlsl_source()` entries with DXC (`-T cs_6_0` and `-T cs_6_6`, `-O3 -WX`; [`offline_tests.blood`](offline_tests.blood) also pins `vfx_probe_hlsl()`), and Metal with `-fno-fast-math -ffp-contract=off`. Compare discrete counters/identities exactly on readback and apply zero tolerance to contact, sort, or emitter decisions.
