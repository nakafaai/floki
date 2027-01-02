# Floki simulation core

`floki_sim_core` is the canonical 100% Pure Blood library package for Floki's 240 Hz coupled multi-physics simulation bus. It declares zero host capabilities (`caps: []`), zero FFI imports, and zero `std.Unsafe`, depending only on the pinned Blood `abi` package, `floki_core`, and `floki_math`.

## Exports

- **Cross-backend GPU ABI (`abi.blood`):** `@repr(C) @derive(Copy, Eq, abi.C, abi.Metal, abi.Hlsl)` records with exact 4-byte scalar layouts and little-endian codecs delegated to `floki_core` (`binary_le.blood`): `SimTickHeader` (48 B), `SolverBudget` (32 B), `CouplingImpulse` (64 B), `Aabb3` (32 B), `BroadphasePair` (16 B), `BarrierParams` (32 B), and `BarrierSample` (32 B), alongside `c_header()`, `hlsl_header()`, and `metal_header()`.
- **IPC contact barrier and landing brake (`barrier.blood`):** deterministic C2-continuous logarithmic barrier `b(u) = -(u - 1)^2 * ln(u)` with exact first and second derivatives (`eval_unit_barrier`, `eval_barrier`), analytical energy-integrable contact landing brake (`eval_landing_brake`), GPU-matching `eval_barrier_sample`, and explicit rejection of penetrated (`d <= 0`) or invalid states.
- **Deterministic Swept-CCD broadphase (`broadphase.blood`):** exact linear-trajectory swept bounding boxes (`expand_swept_aabbs`), hybrid spatial-hash + X-axis Sort-and-Sweep solver (`broadphase_spatial_hash`, `broadphase_swept_ccd`), pure Sort-and-Sweep (`broadphase_sort_and_sweep`), and O(N^2) oracle (`broadphase_brute_force`) producing insertion-order-independent canonically sorted `BroadphasePair` lists under `SolverBudget`.
- **Two-way multi-physics coupling ledger (`coupling.blood`):** `PhysicsChannel` (`Rigid`, `Cloth`, `SoftBody`, `Hair`, `Fluid`, `Pyro`, `Terrain`), symmetric `CouplingLedger.record_exchange`, strict Newton's 3rd Law `verify_conservation`, per-channel momentum aggregation (`channel_transfers`), and canonically sorted 48 kHz Foley onset event emission (`audio_onset_events`).
- **Pure Blood GPU kernel exports (`shaders.blood`):** standalone C11 header (`SIM_CORE_C_HEADER`), HLSL ABI header (`HLSL_SIM_CORE_ABI_HEADER`), Direct3D 12 `cs_5_1`/`cs_6_0` compute kernels (`HLSL_BROADPHASE_EXPAND_SRC`, `HLSL_BARRIER_EVAL_SRC`), and Metal 3 compute translation unit (`MSL_SIM_CORE_SRC`).

## Sweep a contact candidate

For one 240 Hz tick, give [`pack_sweep`](swept/features.blood) a sequence of `SweepFeature` records in ascending ID order. A feature has one point, two edge endpoints or three triangle vertices. Each `SweepVertex` stores its start and full-tick displacement in metres. The 80-byte little-endian record holds the ID, channel mask and vertex count followed by three six-float slots. Unused slots are zero. Components must be finite and at most 4,096 m in magnitude.

[`lbvh_source`](swept/broadphase.blood) emits a stackless broadphase for existing swept `Aabb3` records. The device reduces scene bounds, sorts 63-bit Morton keys with the stable ID as a tie breaker, builds and refits a radix tree and walks skip links. Each unordered overlap produces one `BroadphasePair` in ascending ID order. A second merge sort orders the list. An exhausted pair budget invalidates the search.

[`swept_source`](swept/advance.blood) adds prediction, conservative advancement and unit barrier evaluation. Pass `false` for HLSL or `true` for Metal. Prediction encloses both endpoints of every vertex and pads each side by half the 10 mm barrier width plus an allowance for coordinate rounding. Point against triangle and edge against edge are the participating feature pairs. Other combinations have status `SWEEP_EXCLUDED` and supply no separation evidence.

The device bounds separation by projection and limits the step by the fastest relative vertex motion. A 0.1 mm clearance, a 0.9 safety factor and a progress floor keep the reported fraction conservative. The floor stops advancement at the last accepted fraction. Initial contact without a positive safe step, nonfinite results and exhaustion of 200 rounds reject the tick. Each [48-byte observation](swept/features.blood) records the pair's local fraction, lower gap bound and unit barrier derivatives at that bound.

The device reduces the fractions and advances every vertex by the batch minimum. A candidate with a later local contact therefore stops early. Each position record holds the ID, channel and arity, tick and three xyz triples in metres. This single-tick query does not resolve an intersection or apply a response impulse.

The radix construction follows [Karras (2012)](https://research.nvidia.com/publication/2012-06_maximizing-parallelism-construction-bvhs-octrees-and-k-d-trees). The contact search uses the conservative advancement principle from [Codimensional Incremental Potential Contact](https://arxiv.org/abs/2012.04457). Here each projection is a lower bound on distance between the moving features. Subtracting the clearance and dividing by a bound on relative speed gives a safe time increment in exact arithmetic. The binary32 implementation subtracts an additional four millionths of the local coordinate scale, with a 1 m minimum scale, and inflates the speed by four parts per million. These allowances can stop a motion early, particularly far from the origin.

The [double-precision distance reference](swept/reference.blood) and [exhaustive pair checks](swept/hierarchy_tests.blood) run offline. Source generation and reference tests alone establish no device result. See the [residency contract](../../docs/adr/0004-gpu-unified-physics.md).

## Offline verification

Run the CPU suite without a GPU or host capabilities:

```sh
blood --frozen test pkg/sim_core
```
