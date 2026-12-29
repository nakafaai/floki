# Floki assets

`floki_assets` is the canonical 100% Pure Blood Layer 3 tiny-footprint asset pipeline package (`caps: []`, zero host I/O, zero FFI, zero `std.Unsafe`). It provides quantized meshlet clustering and bit-packed geometry compression, KTX2 supercompressed texture parsing/writing with GPU transcode descriptors, and kilobyte-scale procedural SDF/PBR architectural synthesis packed directly into `.fpak` bundles.

## Exports

- **Quantized meshlet builder and bit-packed codec (`meshlet.blood`):**
  - `@repr(C)` 32-byte `MeshletHeader` deriving `Copy`, `Eq`, `abi.C`, `abi.Hlsl`, and `abi.Metal`, alongside `meshlet_c_header()`, `meshlet_hlsl_header()`, `meshlet_metal_header()`, and little-endian byte codecs.
  - `build_meshlets` partitions arbitrary indexed triangle meshes into spatially coherent clusters of `<= 256` vertices and `<= 256` triangles with `u8` local micro-indices and packed `4x i8` backface normal cones (`pack_cone_i8x4`, `unpack_cone_i8x4`, `MeshletHeader.is_backface_culled`) with zero false backface culls.
  - `encode_meshlet_mesh` and `decode_meshlet_mesh` combine Rossignac Spiral CLERS Edgebreaker topology coding, parallelogram vertex prediction, automatic 3-mode crease-aware octahedral normal prediction, per-axis quantization step selection, and hybrid per-stream entropy coding (Deflate-9, context-adaptive 32-bit binary arithmetic coding, Zstd, or Raw), achieving `< 5.0` bits/vertex on regular grid and procedural architectural room meshes (and `> 16x` compression vs uncompressed on coarse curved spheres) with bit-for-bit lossless local micro-indices and bounded quantization error.
- **KTX2 supercompressed texture ABI (`ktx2.blood`):**
  - Spec-compliant 12-byte KTX2 identifier, 80-byte header, level index, Khronos basic Data Format Descriptor (DFD v1.3), Key/Value Data (KVD), Supercompression Global Data (SGD), and Zstd/Zlib mip-level codec (`encode_ktx2`, `parse_ktx2`, `Ktx2File.decode_level`).
  - Basis Universal `ETC1S` and `UASTC` descriptors mapped to GPU-native `BC7`, `BC5`, `ASTC_4x4`, and `ASTC_6x6` VRAM targets (`select_gpu_target`, `compute_vram_footprint`, `compute_vram_savings_ratio` proving `>= 75%` VRAM reduction vs RGBA8) and 48-byte `GpuTextureDescriptor` C11/HLSL/Metal ABI headers (`ktx2_c_header`, `ktx2_hlsl_header`, `ktx2_metal_header`).
- **Procedural SDF, PBR, and architectural synthesis (`pcg.blood`):**
  - Acyclic `SdfOp` (`Box`, `Sphere`, `Cylinder`, `Capsule`, `Union`, `Subtract`, `SmoothUnion`, `Repeat`, `Transform`) with deterministic Surface Nets mesh baking (`bake_sdf_mesh`).
  - Acyclic `PbrOp` (`WoodPlank`, `PlasterWall`, `TileGrid`, `RustMetal`, `WornFabric`, `NoiseOverlay`, `Blend`) baking deterministic albedo, ORM, and tangent-space normal maps (`bake_pbr_texture`, `encode_pbr_to_ktx2`).
  - `RoomRecipe` (walls, door and window cutouts, floor, ceiling, trim, materials, and SDF props) with `< 2 KB` canonical binary serialization (`encode_room_recipe`, `decode_room_recipe`), `horror_bedroom_corridor_recipe`, `bake_room_to_meshlets`, and end-to-end `.fpak` bundle packing (`pack_room_recipe_to_fpak`).

## Offline verification

Run the CPU suite without a GPU or host capabilities:

```sh
blood --frozen test pkg/assets
```
