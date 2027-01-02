# Floki assets

`floki_assets` is Floki's Layer 3 Pure Blood asset pipeline package (`caps: []`, zero host I/O, zero FFI, zero `std.Unsafe`). Its [package manifest](package.blood) depends on `abi` (`.Blood`, `caps: []`), `floki_core`, `floki_math`, and `floki_cache` ([source-boundary.md](../../docs/source-boundary.md)). It provides `.fmesh` meshlets, KTX2 textures, CPU block codecs, procedural SDF/PBR synthesis, surface detail, and a Pure Blood MSDF/MTSDF `.ffont` cooker.

## Folder and module map

| Area | Key modules | Responsibility |
| --- | --- | --- |
| [`meshlet/`](meshlet/) | [`header.blood`](meshlet/header.blood), [`cluster.blood`](meshlet/cluster.blood), [`encode.blood`](meshlet/encode.blood), [`decode.blood`](meshlet/decode.blood), [`attributes.blood`](meshlet/attributes.blood) | Quantized meshlets, MikkTSpace tangents, canonical `.fmesh` v3 codec (`bounds`, `quantize`, `entropy`) |
| [`ktx2/`](ktx2/) | [`formats.blood`](ktx2/formats.blood), [`target.blood`](ktx2/target.blood), [`descriptor.blood`](ktx2/descriptor.blood), [`encode.blood`](ktx2/encode.blood), [`decode.blood`](ktx2/decode.blood) | KTX2 container, DFD v1.3, BasisLZ SGD validation, Zstd/Zlib mips, GPU VRAM targets and descriptors |
| [`bc.blood`](bc.blood) | [`bc.blood`](bc.blood) | Pure CPU BC7 (mode 6), BC5, and BC3 encoders and integer reference decoders |
| [`pcg/`](pcg/) | [`sdf.blood`](pcg/sdf.blood), [`surface_nets.blood`](pcg/surface_nets.blood), [`pbr.blood`](pcg/pbr.blood), [`recipe.blood`](pcg/recipe.blood), [`room_baker.blood`](pcg/room_baker.blood) | Acyclic SDF/PBR DAGs, Surface Nets, `< 2 KB` `.fpcg` `RoomRecipe` (`wire.blood`), `.fpak` packing |
| [`detail/`](detail/) | [`micro_bevel.blood`](detail/micro_bevel.blood), [`rounded_normal.blood`](detail/rounded_normal.blood), [`panel_seams.blood`](detail/panel_seams.blood), [`clutter_scatter.blood`](detail/clutter_scatter.blood) | Offline fillets, HLSL/Slang/MSL edge-normal blend, recessed panels, Bridson clutter scatter |
| [`font/`](font/) | [`truetype.blood`](font/truetype.blood), [`cff.blood`](font/cff.blood), [`msdf.blood`](font/msdf.blood), [`packer.blood`](font/packer.blood), [`codec.blood`](font/codec.blood) | `.ttf`/`.otf` SFNT parser (`outline`), Chlumsky MSDF/MTSDF (`edge_distance`), Skyline packer, `.ffont` codec |

## Canonical `.fmesh` meshlets and attributes

- **Clustering and ABI:** `build_meshlets` clusters indexed meshes (`<= 256` vertices, `<= 256` triangles) with `u8` micro-indices and double-precision-fitted `4x i8` backface cones (`is_backface_culled`, zero false culls). `MeshletHeader` is a 32 B `@repr(C)` struct (`Copy`, `Eq`, `abi.C`/`Hlsl`/`Metal`) with `meshlet_{c,hlsl,metal}_header()`.
- **`.fmesh` v3 (`encode_meshlet_mesh`, `decode_meshlet_mesh`):** 88 B header (`FMESH_VERSION = 3`), BLAKE3 integrity, stream budgets, checked varints, and `feature_flags` (`FMESH_FLAG_UV0`, `FMESH_FLAG_TANGENTS`, `FMESH_FLAG_SKINNING`). Plain meshes set `feature_flags = 0` (zero extra bytes). Optional attributes pack 16-bit AABB UV0, 15-bit tangent azimuth + sign (`compute_mikkt_tangents`, `pack_tangent_angle_u16`/`unpack_tangent_angle_u16`), and lossless 4-bone `[u16; 4]`/`[u8; 4]` skinning.
- **Coding:** Spiral CLERS Edgebreaker topology, parallelogram vertex + 3-mode octahedral normal prediction, per-axis quantization, and hybrid entropy coding (Deflate-9, CABAC, Zstd, Raw). Decoders refit spheres and cones from quantized positions (`< 5.0` b/v on grids/rooms, `> 16x` on curved spheres, lossless micro-indices). See [game packaging cookers](../cli/README.md#plan-run-replay-and-package-a-game-scaffold).

## KTX2 textures and CPU block codecs

- **KTX2 (`ktx2/`):** 12 B identifier, 80 B header, disjoint sections (level index, basic DFD v1.3 with sRGB linear alpha, KVD, 8 B-aligned SGD, smallest-to-largest mips), and exact-size Zstd/Zlib mip codecs (`encode_ktx2`, `parse_ktx2`, `parse_ktx2_with_limit`, `decode_level`, `compressed_level_payload`, Zlib > 64 MiB). BasisLZ/ETC1S DFD (`bytes_plane[0] == 8`) and SGD (`encode_ktx2_basislz_sgd`) validate strictly; `decode_level` returns `Error.Unsupported` for CPU Basis transcode.
- **Targets and codecs:** `select_gpu_target`, `compute_vram_footprint`, and `compute_vram_savings_ratio` (`>= 75%` vs RGBA8) cover Vulkan, DXGI, and Metal (`ASTC_6x6` = `190`/`208`) across BC3/BC5/BC7 with 48 B `GpuTextureDescriptor` (`ktx2_{c,hlsl,metal}_header`). [`bc.blood`](bc.blood) provides CPU `encode_bc7_rgba8` (mode 6), `encode_bc5_rgba8`, and `encode_bc3_rgba8` plus integer reference decoders.

## Procedural synthesis and offline surface detail

- **PCG (`pcg/`):** Acyclic `SdfOp` (`SDF_MAX_EVAL_STEPS = 16384`) bakes via Manifold Dual Surface Nets (`bake_sdf_mesh_with_mode`, `.Closed`/`.Clipped`); acyclic `PbrOp` bakes albedo, ORM, and normals (`bake_pbr_texture`, `encode_pbr_to_ktx2`). `RoomRecipe` packs walls, cutouts, baseboards, materials, and SDF props into `< 2 KB` `.fpcg` (`encode_room_recipe`, `decode_room_recipe`, `horror_bedroom_corridor_recipe`, `bake_room_to_meshlets`, `pack_room_recipe_to_fpak`).
- **Detail (`detail/`):** Runs in mesh units/radians on wound finite triangles and feeds `build_meshlets`: `micro_bevel` (chamfers/rolling-ball fillets, `radius * tan(dihedral / 2)`), `rounded_edge_normal` / `rounded_edge_shader()` (HLSL/Slang/MSL), `panel_seams` (CCW loop, closed back, `panel_gap_darkening`, `SilhouetteProfile`), and `clutter_scatter` (slope-weighted seeds, Bridson annulus walk, 3D obstacle/footprint grid, `edge_clearance`, `allow_overhang`, `embed_depth`).

## MSDF and MTSDF font cooker

[`font/`](font/) cooks TrueType (`.ttf`) and OpenType CFF (`.otf`) outlines into packed `MsdfRgb8` or `MtsdfRgba8` atlases in canonical `.ffont` (`FFNT`) binary with `caps: []`:

- **SFNT and rasterizer:** Parses `head`, `hhea`, `maxp`, `cmap` 4/12, `hmtx`, `kern` 0, `loca`/`glyf` simple + affine compound glyphs, and `CFF ` Type 2 charstrings (cubic-to-quadratic decomposition; rejects `CFF2` with `Error.Unsupported`). Runs Chlumsky edge coloring (`color_glyph_edges`), hoisted AABB pruning, exact linear/quadratic Bezier signed/pseudo-distance, nonzero-winding combination, true SDF alpha (`MtsdfRgba8`), and corner-preserving error correction.
- **Packer and `.ffont` codec:** Jylanki Skyline packer (`SkylinePacker`, `pack_glyph_rects`), `cook_font_atlas` (`ascii_codepoints`, `latin1_codepoints`, `FontCookConfig`), and little-endian `FFNT` codec (48 B header, 40 B glyph, 12 B kern; `encode_ffont`, `decode_ffont`, `ffont_blake3`) matching [`floki_hud`](../hud/README.md#pixel-backed-msdf-and-mtsdf-runtime-font-atlas). [`codec_tests.blood`](font/codec_tests.blood) pins the 116 B BLAKE3 vector shared with `floki_hud`; [`msdf_tests.blood`](font/msdf_tests.blood) benchmarks 95 ASCII glyphs at `em_size_px = 32.0` (`~9.05 ms` / `~0.095 ms/glyph` MTSDF RGBA8, `-O3` native on Apple M3 Pro).

## Verification

```sh
blood --frozen test pkg/assets
blood --frozen test pkg/assets/detail --engine native --show-output
blood --frozen test pkg/assets/font --engine native --release
```

## Mipmap chain, multi-mode BC7/BC5, and ASTC 4x4/6x6 texture cooker

The [texture pipeline](texture/) (`caps: []`) cooks RGBA8 textures into full-chain mipmapped, Zstd-supercompressed `.ktx2` files:

- **sRGB-correct Kaiser and Lanczos3 mipmap generator ([`mipmap.blood`](texture/mipmap.blood)):** generates full mip chains down to `1x1` with separable `Kaiser` (default `alpha = 4.0`) or `Lanczos3` kernels, converting sRGB albedo/emissive to linear `f32` before filtering and back to sRGB afterward while keeping linear maps (ORM, roughness, metallic, normal) linear. Renormalizes tangent-space normal vectors at every mip level and supports Toksvig (2005) normal-variance baking into a companion roughness channel (`generate_mipmaps_with_toksvig`, `cook_normal_roughness_pair_to_ktx2`).
- **Multi-mode BC7, endpoint-refined BC5, and Khronos ASTC 4x4/6x6 LDR encoders ([`bc7_tables.blood`](texture/bc7_tables.blood), [`bc7_encode.blood`](texture/bc7_encode.blood), [`astc_bise.blood`](texture/astc_bise.blood), [`astc.blood`](texture/astc.blood), [`compress.blood`](texture/compress.blood)):** evaluates BC7 Modes 0 through 7 (2-subset and 3-subset partition tables, channel rotation and index-selection alpha modes, and 4-channel Modes 6/7) choosing the lowest perceptual RGB/RGBA error per 4x4 block; refines BC5U endpoints across both 8-level and 6-level+extremes modes (`encode_bc5_refined_rgba8`); and encodes Khronos ASTC 4x4 and 6x6 LDR blocks (void-extent fast path, 1-partition and 2-partition CEM 8/12 endpoints, BISE trits/quints packing, bilinear weight infill, and valid KTX2 DFD v1.3 metadata).
- **Verification ([`compress_tests.blood`](texture/compress_tests.blood)):** tests sRGB energy preservation, normal renormalization and Toksvig roughness increase across mip levels, BC7 partition/rotation mode selection and PSNR gains over Mode-6-only, refined BC5 error reduction, exhaustive BISE trit/quint round-trips, and ASTC 4x4/6x6 KTX2 DFD encoding.

## Mesh conditioning, MikkTSpace tangents, and QEM LOD simplification

The [meshlet module](meshlet/) includes offline mesh conditioning and progressive LOD generation (`caps: []`):

- **MikkTSpace tangent generator ([`mikktspace.blood`](meshlet/mikktspace.blood)):** implements Morten Mikkelsen's (2008) corner-group tangent-space basis (`compute_mikktspace_corners`, `generate_mikktspace_mesh`), emitting unit orthonormal `tangent.xyz` with exact handedness sign `{-1.0, +1.0}` and splitting vertices cleanly across mirrored UV seams.
- **Vertex welding, Tom Forsyth cache, overdraw, fetch, and tight meshlets ([`optimize.blood`](meshlet/optimize.blood)):** welds duplicate vertices (`weld_mesh_vertices`), optimizes post-transform vertex cache locality via Tom Forsyth's linear-speed algorithm (`optimize_vertex_cache_forsyth`, measured via `measure_vertex_cache`), orders cache clusters front-to-back within an ACMR budget (`optimize_overdraw`), compacts vertices in first-use fetch order (`optimize_vertex_fetch`), and partitions into tight `<= 64`-vertex / `<= 124`-triangle GPU meshlets (`build_tight_meshlets`, `condition_mesh`).
- **Garland-Heckbert QEM simplifier ([`simplify.blood`](meshlet/simplify.blood)):** performs quadric error metric edge collapses (`simplify_mesh_qem`, `build_lod_chain`) with open-border and UV-seam preservation penalty planes and triangle normal-flip rejection.
- **Verification ([`optimize_tests.blood`](meshlet/optimize_tests.blood)):** verifies mirrored UV seam splitting, Forsyth ACMR improvement (`3.000 -> 0.750` on a scrambled 10,082-triangle surface), sequential vertex fetch ordering, tight `64/124` `.fmesh` round-trip, and border-preserving 10k-to-2.5k QEM simplification (`10.29 ms` total conditioning + QEM in `-O3` native on Apple M3 Pro).
