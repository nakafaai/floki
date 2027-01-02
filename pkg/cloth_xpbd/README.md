# Floki cloth XPBD

`floki_cloth_xpbd` is the canonical, zero-duplication Pure Blood library package for deterministic graph-colored 0-ULP GPU compute cloth XPBD simulation across Direct3D 12 (SM 6.0 wave and SM 5.1 scalar fallback), Metal 3 (`simd_*` reductions), and CPU reference execution.

It declares zero host capabilities (`caps: []`), zero FFI imports, zero `std.Unsafe`, and zero internal Floki workspace dependencies beyond the pinned Blood `abi` package, so both `pkg/physics` and downstream repositories can import `pkg/cloth_xpbd` directly via a `.Git` dependency without duplicating shader sources, graph-coloring algorithms, or ABI records.

## Exports

- **ABI records and binary codecs (`abi.blood`, `vec3.blood`):** `@repr(C)` `ClothVec3` (12 bytes), `ClothXpbdJob` (128 bytes), `ClothXpbdVert` (32 bytes), `ClothXpbdFace` (16 bytes), `ClothXpbdLink` (24 bytes), `ClothXpbdRun` (32 bytes), `ClothXpbdPin` (16 bytes), and `ClothXpbdMeta` (32 bytes), deriving `Eq`, `abi.C`, `abi.Metal`, and `abi.Hlsl` (plus `Copy` on records up to 64 bytes), alongside `c_header()`, `hlsl_header()`, `metal_header()`, and bit-exact little-endian codecs.
- **Graph coloring and wind CSR (`color.blood`):** deterministic greedy edge coloring (`color_edges`), tiered reverse-priority constraint coloring (`color_cloth_constraints`: `Warp`/`Stitch` then `Bias` then `Bend`, reversed so stiff structural links finish last), strictly ascending vertex-to-face CSR wind gather (`build_vertex_faces`), and `precompute_inv_denom`.
- **Multi-cloth batching and TDR chunking (`batch.blood`):** `ClothXpbdBatch`, `ClothXpbdBatch.validate`, `ClothXpbdBatch.push_plan_job`, `plan_tdr_chunks` (`CLOTH_TDR_CHUNK_TICKS = 960`), and tight little-endian upload/readback packers.
- **Bit-exact CPU oracle and exact-orbit fast-forward (`cpu_oracle.blood`):** `compile_cloth_plan`, zero-allocation `ClothPlan.step_cpu`, packed batch oracle `simulate_batch_cpu`, bitwise hashing (`cloth_state_bits_hash`), and steady-state checkpoint orbit fast-forward (`detect_checkpoint_orbit`, `fast_forward_checkpoints`).
- **Canonical GPU shader sources (`shaders.blood`, `metal.blood`, `kernel_inputs.blood`):** `CLOTH_BUFFERS_C_HEADER`, `CLOTH_BUFFERS_HLSL_HEADER`, `HLSL_CLOTH_XPBD_SRC` (entry `floki_cloth_xpbd_step`, supporting `-D FLOKI_CLOTH_WAVE_OPS=1` on `cs_6_0` and scalar fallback on `cs_5_1`/`cs_6_0`, 0-ULP IEEE-754 `sqrt`/`div`, <= 32 KiB groupshared SRAM link cache), and `MSL_CLOTH_XPBD_SRC` (standalone Metal 3 compute translation unit with `#pragma METAL fp contract(off)` directly in its preamble).

## Plan changes and checkpoints

A scratch buffer can serve another plan with the same vertex and constraint counts. Each tick rebuilds weights, active links, color boundaries and pin state from the current plan. A snag selects a pinned vertex by node number, independent of pin order. A detached fault reports the node, onset tick and gap in metres. Only on that fault, the 32-byte metadata record stores the node in the `floor_contacts` word. Use `fault()` to decode it.

A checkpoint belongs to a job when its tick lies in `(start_tick, end_tick]` and its offset from `first_tick` is divisible by `stride`. Set `emit_final` to include an off-stride end tick once. A window before the next checkpoint can have zero outputs. Use a final checkpoint when carrying state to another dispatch. Only equally spaced, stride-aligned samples can seed an orbit.

The [packed CPU oracle](packed.blood), [Direct3D](direct3d.blood) and [Metal](metal.blood) use the same checkpoint and snag rules. Both kernels include the [shared snag check](kernel_inputs.blood).

## Resident sphere contact

[The sphere builders](sphere.blood) enable contact in the [canonical kernels](shaders.blood). Use `sphere_hlsl_source()` with strict arithmetic and wave operations or `sphere_metal_source()` with safe math and precise functions. Both use the entry `floki_cloth_xpbd_step`. Dispatch one group of 128 threads for each tick, then order storage writes before the next dispatch.

Bind the nine stock input buffers at t0 through t8 or Metal indices 0 through 8. Add a 32-byte sphere per tick at t9 or index 9. Each little-endian record holds seven binary32 values (centre XYZ, radius and displacement XYZ per substep) followed by a uint32 enable flag. Bind the full vertex, metadata and uint32 contact outputs at u0 through u2 or indices 10 through 12.

Each dispatch sees one 128-byte job. For zero-based row `i` and vertex count `n`, use `ckpt_base = i * n`, `ckpt_meta_base = i` and one checkpoint. Row zero reads the initial state. Later rows read the previous checkpoint. All rows retain the original inverse masses, including at the pins.

After four substeps the solver records the pre-contact extension and residual. For an enabled sphere, each unpinned vertex strictly inside is projected onto the surface. The response removes inward motion relative to the moving surface and preserves tangential motion. A contact flag of one marks projection. Zero means no projection. Reject a faulted batch before consuming any state. A vertex at the exact centre has no defined normal and raises an invalid-state fault.

The stock exports leave sphere contact disabled and retain their original bindings and zero inverse mass in checkpoints. Conditional sections change their source digests. Keep published pins paired with their original revision. Rebuild and review both translation units before updating any source pins.

## Tiled drapes

[The drape solver](drape.blood) advances a rectangular, perimeter-clamped
sheet at 240 Hz. It retains full XYZ positions and Verlet history. The
clock, uniform nodal mass, reference lengths, compliance, drag and effective
weight belong to the fabric. The C02 through C12 fixtures load the warp
and both bias directions in tension. A carrier air load reduces the net
downward acceleration to 0.7 m/s². Positions are relative to the frame.

Each prediction is followed by three Jacobi iterations on the eight
immediate neighbours. For a constraint of length `l` and rest length `r`,
the multiplier increment is `0.25 * (r - l - alpha * lambda) / (w + alpha)`.
Here `w` is the number of free endpoints and `alpha` is compliance times
particle mass divided by the squared time step. Both endpoints gather the
same increment along opposite unit directions. Multipliers start at zero
each tick. Positions and velocities persist across ticks.

[Contact](drape_contact.blood) uses the upper intersection of a vertical
ray with each solid, with a skin of 14% of the grid spacing. The staircase and
peaks use 22% to cover a riser and the distance from a cell centre to a
conical support between samples. These are
top-loading tests. The projection acts along the loading axis and the
friction limit is 0.22 times the correction. The roller crown, yawing
ellipsoid and separating peaks have distinct local surface velocities.
This model requires approach from above. It cannot resolve a sheet
threaded through a solid or a lateral collision with an overhang.

| Form | Tool and drive |
| --- | --- |
| 2 | Rounded box with two slopes for a corner-first drop |
| 3 | Tapered mast underneath a lowering frame |
| 4 | Tilted cylinder rolling uphill |
| 5 | Crossed capsule rails withdrawing along the diagonal |
| 6 | Saddle with a stretching perimeter across the valley |
| 7 | Triaxial ellipsoid yawing under the clamp |
| 8 | Five stair treads with vertical risers and a rounded leading nose |
| 9 | Conical peaks moving apart |
| 10 | Torus with an open centre for gravity sag |
| 11 | Circular arch with a bevelled keystone sweeping under the cloth |
| 12 | Vault with five ribs alternating in height |

### Device contract

[The two source builders](drape_shaders.blood) emit the entire solver.
Use `drape_hlsl_source()` with strict arithmetic or `drape_metal_source()`
with safe math. Dispatch `floki_drape_step` once per tick with 64 threads
along X and a grid of `ceil(columns / 8)` by `ceil(rows / 8)` by 1 groups.
Each tile starts with a three-cell halo. Three synchronized gathers
contract the valid region from 14 by 14 to 8 by 8. Only the interior is
written. No workgroup reads another workgroup's in-flight results.

| D3D12 | Metal | Buffer |
| --- | --- | --- |
| t0 | 3 | One 128-byte job at byte offset `128 * row` |
| t1 | 4 | Initial feedback, 32 bytes per vertex |
| u0 | 6 | All chunk results, 32 bytes per vertex per tick |

A job starts with six little-endian uint32 values for absolute tick,
zero-based chunk row, form, columns, rows and contact enablement. The next
19 binary32 values are pitch, mass in kg, axial and bias rest lengths,
axial and shear alpha, velocity retention, gravitational displacement,
skin, tool centre XYZ, yaw cosine and sine, support spacing or rib offset,
surface displacement XZ, angular increment and frame stretch. Seven
reserved uint32 words are zero.

A feedback row contains position XYZ, absolute uint32 tick, previous XYZ
and a uint32 contact flag. Coordinates are little-endian binary32 metres.
The initial tick is zero. Initialize history to 0xff and issue a storage
barrier between successive ticks. After at most 64 ticks carry the last
complete row into the next chunk. Reject any missing tick, non-finite
coordinate or flag outside 0 and 1. Source identity and offline compilation
are separate from device execution and numerical parity.

## Offline verification

Run the CPU suite without a GPU or host capabilities:

```sh
blood --frozen test pkg/cloth_xpbd
```
