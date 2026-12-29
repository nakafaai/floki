# Floki cloth XPBD

`floki_cloth_xpbd` is the canonical, zero-duplication Pure Blood library package for deterministic graph-colored 0-ULP GPU compute cloth XPBD simulation across Direct3D 12 (SM 6.0 wave and SM 5.1 scalar fallback), Metal 3 (`simd_*` reductions), and CPU reference execution.

It declares zero host capabilities (`caps: []`), zero FFI imports, zero `std.Unsafe`, and zero internal Floki workspace dependencies beyond the pinned Blood `abi` package, so both `pkg/physics` and downstream repositories can import `pkg/cloth_xpbd` directly via a `.Git` dependency without duplicating shader sources, graph-coloring algorithms, or ABI records.

## Exports

- **ABI records and binary codecs (`abi.blood`, `vec3.blood`):** `@repr(C)` `ClothVec3` (12 bytes), `ClothXpbdJob` (128 bytes), `ClothXpbdVert` (32 bytes), `ClothXpbdFace` (16 bytes), `ClothXpbdLink` (24 bytes), `ClothXpbdRun` (32 bytes), `ClothXpbdPin` (16 bytes), and `ClothXpbdMeta` (32 bytes), deriving `Eq`, `abi.C`, `abi.Metal`, and `abi.Hlsl` (plus `Copy` on records up to 64 bytes), alongside `c_header()`, `hlsl_header()`, `metal_header()`, and bit-exact little-endian codecs.
- **Graph coloring and wind CSR (`color.blood`):** deterministic greedy edge coloring (`color_edges`), tiered reverse-priority constraint coloring (`color_cloth_constraints`: `Warp`/`Stitch` then `Bias` then `Bend`, reversed so stiff structural links finish last), strictly ascending vertex-to-face CSR wind gather (`build_vertex_faces`), and `precompute_inv_denom`.
- **Multi-cloth batching and TDR chunking (`batch.blood`):** `ClothXpbdBatch`, `ClothXpbdBatch.validate`, `ClothXpbdBatch.push_plan_job`, `plan_tdr_chunks` (`CLOTH_TDR_CHUNK_TICKS = 960`), and tight little-endian upload/readback packers.
- **Bit-exact CPU oracle and exact-orbit fast-forward (`cpu_oracle.blood`):** `compile_cloth_plan`, zero-allocation `ClothPlan.step_cpu`, packed batch oracle `simulate_batch_cpu`, bitwise hashing (`cloth_state_bits_hash`), and steady-state checkpoint orbit fast-forward (`detect_checkpoint_orbit`, `fast_forward_checkpoints`).
- **Canonical GPU shader sources (`shaders.blood`):** `CLOTH_BUFFERS_C_HEADER`, `CLOTH_BUFFERS_HLSL_HEADER`, `HLSL_CLOTH_XPBD_SRC` (entry `floki_cloth_xpbd_step`, supporting `-D FLOKI_CLOTH_WAVE_OPS=1` on `cs_6_0` and scalar fallback on `cs_5_1`/`cs_6_0`, 0-ULP IEEE-754 `sqrt`/`div`, <= 32 KiB groupshared SRAM link cache), and `MSL_CLOTH_XPBD_SRC` (standalone Metal 3 compute translation unit).

## Offline verification

Run the CPU suite without a GPU or host capabilities:

```sh
blood --frozen test pkg/cloth_xpbd
```
