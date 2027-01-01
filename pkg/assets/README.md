# Floki assets

`floki_assets` is the canonical 100% Pure Blood Layer 3 tiny-footprint asset pipeline package (`caps: []`, zero host I/O, zero FFI, zero `std.Unsafe`). It provides quantized meshlet clustering and bit-packed geometry compression, KTX2 supercompressed texture parsing/writing with GPU transcode descriptors, and kilobyte-scale procedural SDF/PBR architectural synthesis packed directly into `.fpak` bundles.

## Exports

- **Quantized meshlet builder and bit-packed codec (`meshlet.blood`):**
  - `@repr(C)` 32-byte `MeshletHeader` deriving `Copy`, `Eq`, `abi.C`, `abi.Hlsl`, and `abi.Metal`, alongside `meshlet_c_header()`, `meshlet_hlsl_header()`, `meshlet_metal_header()`, and little-endian byte codecs.
  - `build_meshlets` partitions arbitrary indexed triangle meshes into spatially coherent clusters of `<= 256` vertices and `<= 256` triangles with `u8` local micro-indices and double-precision-fitted `4x i8` backface normal cones (`pack_cone_i8x4`, `unpack_cone_i8x4`, `MeshletHeader.is_backface_culled`) measuring angular spread against the unpacked quantized axis with zero false backface culls.
  - `encode_meshlet_mesh` and `decode_meshlet_mesh` (`.fmesh` v2 with full-frame BLAKE3 header+payload integrity, cumulative stream budgets, canonical arithmetic termination, checked canonical varints, and bounded `i64` coordinate predictors) combine Rossignac Spiral CLERS Edgebreaker topology coding, parallelogram vertex prediction, automatic 3-mode crease-aware octahedral normal prediction, per-axis quantization step selection, and hybrid per-stream entropy coding (Deflate-9, context-adaptive 32-bit binary arithmetic coding, Zstd, or Raw). Decoders refit both bounding spheres and backface cones directly from final decoded quantized vertex positions, achieving `< 5.0` bits/vertex on regular grid and procedural architectural room meshes and `> 16x` exact compression on curved spheres with bit-for-bit lossless local micro-indices.
- **KTX2 supercompressed texture ABI (`ktx2.blood`):**
  - Spec-compliant 12-byte KTX2 identifier, 80-byte header, ordered disjoint section layout (header, level index, Khronos basic DFD v1.3 with sRGB linear alpha qualifier, KVD, 8-byte-aligned SGD, and smallest-to-largest mip levels aligned by `lcm(texel_block_bytes, 4)` for raw data and `1` for supercompressed data), and exact-size Zstd/Zlib mip-level codecs (`encode_ktx2`, `parse_ktx2`, `parse_ktx2_with_limit`, `Ktx2File.decode_level`, `Ktx2File.compressed_level_payload`) supporting caller Zlib budgets above 64 MiB via `std.compress.deflate.inflate_into_exact`.
  - Strict Basis Universal `ETC1S`/BasisLZ DFD (`bytes_plane[0] == 8`) and section 4.1 SGD (`encode_ktx2_basislz_sgd`) validation, returning `Error.Unsupported` when CPU Basis transcode is requested via `decode_level`.
  - Cross-API Vulkan, DXGI, and Metal (`ASTC_6x6` = `190`/`208`) native VRAM targets (`select_gpu_target`, checked 64-bit `compute_vram_footprint`, `Ktx2File.vram_footprint_u64`, `compute_vram_savings_ratio` proving `>= 75%` VRAM reduction vs RGBA8) and 48-byte `GpuTextureDescriptor` C11/HLSL/Metal ABI headers (`ktx2_c_header`, `ktx2_hlsl_header`, `ktx2_metal_header`). BC3 (`VK_FORMAT_BC3_*`, `DXGI_FORMAT_BC3_*`, `MTLPixelFormatBC3_RGBA*`) is supported alongside BC7 and BC5.
- **Deterministic CPU block compression (`bc.blood`):**
  - `encode_bc7_rgba8` emits valid BC7 mode 6 blocks with RGBA 7.7.7.7.1 endpoints and 4-bit indices; `encode_bc5_rgba8` emits two independent BC4 UNORM channels; `encode_bc3_rgba8` emits DXT5 interpolated alpha plus RGB565 color.
  - `decode_bc7_rgba8`, `decode_bc5_rgba8`, and `decode_bc3_rgba8` are pure integer reference decoders used to prove block layout and bounded reconstruction error in tests. No host capabilities, GPU calls, or shader sources are involved.
- **Procedural SDF, PBR, and architectural synthesis (`pcg.blood`):**
  - Acyclic `SdfOp` (`Box`, `Sphere`, `Cylinder`, `Capsule`, `Union`, `Subtract`, `SmoothUnion`, exact shifted-lattice `Repeat`, `Transform`) with bounded `O(unique (node, coord))` memoized evaluation (`eval_sdf`, `eval_sdf_counted`), analytical `compute_sdf_bounds`, and Manifold Dual Surface Nets mesh baking (`bake_sdf_mesh`, `bake_sdf_mesh_with_mode` with `SdfBakeMode.Closed` / `SdfBakeMode.Clipped`, Asymptotic Decider face disambiguation, and scale-relative degeneracy checks).
  - Acyclic `PbrOp` (`WoodPlank`, `PlasterWall`, `TileGrid`, `RustMetal`, `WornFabric`, `NoiseOverlay`, `Blend`) with `O(nodes)` iterative DAG evaluation (`eval_pbr`, `eval_pbr_counted`) baking deterministic albedo, ORM, and tangent-space normal maps (`bake_pbr_texture`, `encode_pbr_to_ktx2`).
  - `RoomRecipe` (thick interior and exterior walls with exact physical jamb/sill/lintel door and window cutouts and reveals, doorway-clipped baseboards on all 4 walls, floor, ceiling, materials, and auto-bounded SDF props) with strict finite and wire-limit validation, `< 2 KB` canonical binary serialization (`encode_room_recipe`, `decode_room_recipe`), `horror_bedroom_corridor_recipe`, `bake_room_to_meshlets`, and end-to-end `.fpak` bundle packing (`pack_room_recipe_to_fpak`).

## Offline verification

Run the CPU suite without a GPU or host capabilities:

```sh
blood --frozen test pkg/assets
```
