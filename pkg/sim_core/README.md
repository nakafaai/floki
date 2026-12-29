# Floki simulation core

`floki_sim_core` is the canonical 100% Pure Blood library package for Floki's 240 Hz coupled multi-physics simulation bus. It declares zero host capabilities (`caps: []`), zero FFI imports, and zero `std.Unsafe`, depending only on the pinned Blood `abi` package, `floki_core`, and `floki_math`.

## Exports

- **Cross-backend GPU ABI (`abi.blood`):** `@repr(C) @derive(Copy, Eq, abi.C, abi.Metal, abi.Hlsl)` records with exact 4-byte scalar layouts and little-endian codecs: `SimTickHeader` (48 B), `SolverBudget` (32 B), `CouplingImpulse` (64 B), `Aabb3` (32 B), `BroadphasePair` (16 B), `BarrierParams` (32 B), and `BarrierSample` (32 B), alongside `c_header()`, `hlsl_header()`, and `metal_header()`.
- **IPC contact barrier and landing brake (`barrier.blood`):** deterministic C2-continuous logarithmic barrier `b(u) = -(u - 1)^2 * ln(u)` with exact first and second derivatives (`eval_unit_barrier`, `eval_barrier`), analytical energy-integrable contact landing brake (`eval_landing_brake`), GPU-matching `eval_barrier_sample`, and explicit rejection of penetrated (`d <= 0`) or invalid states.
- **Deterministic Swept-CCD broadphase (`broadphase.blood`):** exact linear-trajectory swept bounding boxes (`expand_swept_aabbs`), hybrid spatial-hash + X-axis Sort-and-Sweep solver (`broadphase_spatial_hash`, `broadphase_swept_ccd`), pure Sort-and-Sweep (`broadphase_sort_and_sweep`), and O(N^2) oracle (`broadphase_brute_force`) producing insertion-order-independent canonically sorted `BroadphasePair` lists under `SolverBudget`.
- **Two-way multi-physics coupling ledger (`coupling.blood`):** `PhysicsChannel` (`Rigid`, `Cloth`, `SoftBody`, `Hair`, `Fluid`, `Pyro`, `Terrain`), symmetric `CouplingLedger.record_exchange`, strict Newton's 3rd Law `verify_conservation`, per-channel momentum aggregation (`channel_transfers`), and canonically sorted 48 kHz Foley onset event emission (`audio_onset_events`).
- **Pure Blood GPU kernel exports (`shaders.blood`):** standalone C11 header (`SIM_CORE_C_HEADER`), HLSL ABI header (`HLSL_SIM_CORE_ABI_HEADER`), Direct3D 12 `cs_5_1`/`cs_6_0` compute kernels (`HLSL_BROADPHASE_EXPAND_SRC`, `HLSL_BARRIER_EVAL_SRC`), and Metal 3 compute translation unit (`MSL_SIM_CORE_SRC`).

## Offline verification

Run the CPU suite without a GPU or host capabilities:

```sh
blood --frozen test pkg/sim_core
```
