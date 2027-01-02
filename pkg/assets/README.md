# Floki assets

`floki_assets` is the canonical 100% Pure Blood Layer 3 tiny-footprint asset pipeline package (`caps: []`, zero host I/O, zero FFI, zero `std.Unsafe`). It provides quantized meshlet clustering and bit-packed geometry compression, KTX2 supercompressed texture parsing/writing with GPU transcode descriptors, and kilobyte-scale procedural SDF/PBR architectural synthesis packed directly into `.fpak` bundles.

## Exports

- **Quantized meshlet builder and bit-packed codec ([`meshlet/`](meshlet/)):**
  - Split across [`header.blood`](meshlet/header.blood), [`bounds.blood`](meshlet/bounds.blood), [`cluster.blood`](meshlet/cluster.blood), [`quantize.blood`](meshlet/quantize.blood), [`entropy.blood`](meshlet/entropy.blood), [`encode.blood`](meshlet/encode.blood), [`decode.blood`](meshlet/decode.blood), and [`attributes.blood`](meshlet/attributes.blood) with colocated [`codec_tests.blood`](meshlet/codec_tests.blood) and [`attributes_tests.blood`](meshlet/attributes_tests.blood).
  - `@repr(C)` 32-byte `MeshletHeader` deriving `Copy`, `Eq`, `abi.C`, `abi.Hlsl`, and `abi.Metal`, alongside `meshlet_c_header()`, `meshlet_hlsl_header()`, `meshlet_metal_header()`, and little-endian byte codecs backed directly by `floki_core` (`push_f32_le`, `read_f32_le`, shared across `meshlet/` and `pcg/wire.blood`).
  - `build_meshlets` partitions arbitrary indexed triangle meshes into spatially coherent clusters of `<= 256` vertices and `<= 256` triangles with `u8` local micro-indices and double-precision-fitted `4x i8` backface normal cones (`pack_cone_i8x4`, `unpack_cone_i8x4`, `MeshletHeader.is_backface_culled`) measuring angular spread against the unpacked quantized axis with zero false backface culls.
  - `encode_meshlet_mesh` and `decode_meshlet_mesh` implement the single canonical `.fmesh` format (`FMESH_VERSION = 3`, 88-byte header with `feature_flags` bitmask `FMESH_FLAG_UV0` / `FMESH_FLAG_TANGENTS` / `FMESH_FLAG_SKINNING`, full-frame BLAKE3 header+payload integrity, cumulative stream budgets, canonical arithmetic termination, checked canonical varints, and bounded `i64` coordinate predictors). Plain geometry meshes set `feature_flags = 0` with zero extra attribute bytes; when present, optional attributes pack 16-bit AABB-quantized UV0, 15-bit normal-relative tangent azimuth + handedness sign via `pack_tangent_angle_u16`/`unpack_tangent_angle_u16`, and lossless 4-bone `[u16; 4]`/`[u8; 4]` skinning with weight-sum validation. `RawMesh` and `MeshletMesh` expose default-empty `uvs`, `tangents`, `joints`, and `weights` fields, and `compute_mikkt_tangents` builds Gram-Schmidt orthonormal MikkTSpace tangents with handedness `w` in `{-1.0, +1.0}`. Geometry coding combines Rossignac Spiral CLERS Edgebreaker topology coding, parallelogram vertex prediction, automatic 3-mode crease-aware octahedral normal prediction, per-axis quantization step selection, and hybrid per-stream entropy coding (Deflate-9, context-adaptive 32-bit binary arithmetic coding, Zstd, or Raw). Decoders refit both bounding spheres and backface cones directly from final decoded quantized vertex positions, achieving `< 5.0` bits/vertex on regular grid and procedural architectural room meshes and `> 16x` exact compression on curved spheres with bit-for-bit lossless local micro-indices.
- **KTX2 supercompressed texture ABI ([`ktx2/`](ktx2/)):**
  - Split across [`formats.blood`](ktx2/formats.blood), [`target.blood`](ktx2/target.blood), [`descriptor.blood`](ktx2/descriptor.blood), [`encode.blood`](ktx2/encode.blood), and [`decode.blood`](ktx2/decode.blood) with colocated [`codec_tests.blood`](ktx2/codec_tests.blood).
  - Spec-compliant 12-byte KTX2 identifier, 80-byte header, ordered disjoint section layout (header, level index, Khronos basic DFD v1.3 with sRGB linear alpha qualifier, KVD, 8-byte-aligned SGD, and smallest-to-largest mip levels aligned by `lcm(texel_block_bytes, 4)` for raw data and `1` for supercompressed data), and exact-size Zstd/Zlib mip-level codecs (`encode_ktx2`, `parse_ktx2`, `parse_ktx2_with_limit`, `Ktx2File.decode_level`, `Ktx2File.compressed_level_payload`) supporting caller Zlib budgets above 64 MiB via `std.compress.deflate.inflate_into_exact`.
  - Strict Basis Universal `ETC1S`/BasisLZ DFD (`bytes_plane[0] == 8`) and section 4.1 SGD (`encode_ktx2_basislz_sgd`) validation, returning `Error.Unsupported` when CPU Basis transcode is requested via `decode_level`.
  - Cross-API Vulkan, DXGI, and Metal (`ASTC_6x6` = `190`/`208`) native VRAM targets (`select_gpu_target`, checked 64-bit `compute_vram_footprint`, `Ktx2File.vram_footprint_u64`, `compute_vram_savings_ratio` proving `>= 75%` VRAM reduction vs RGBA8) and 48-byte `GpuTextureDescriptor` C11/HLSL/Metal ABI headers (`ktx2_c_header`, `ktx2_hlsl_header`, `ktx2_metal_header`). BC3 (`VK_FORMAT_BC3_*`, `DXGI_FORMAT_BC3_*`, `MTLPixelFormatBC3_RGBA*`) is supported alongside BC7 and BC5.
- **Deterministic CPU block compression (`bc.blood`):**
  - `encode_bc7_rgba8` emits valid BC7 mode 6 blocks with RGBA 7.7.7.7.1 endpoints and 4-bit indices; `encode_bc5_rgba8` emits two independent BC4 UNORM channels; `encode_bc3_rgba8` emits DXT5 interpolated alpha plus RGB565 color.
  - `decode_bc7_rgba8`, `decode_bc5_rgba8`, and `decode_bc3_rgba8` are pure integer reference decoders used to prove block layout and bounded reconstruction error in tests. No host capabilities, GPU calls, or shader sources are involved.
- **Procedural SDF, PBR, and architectural synthesis ([`pcg/`](pcg/)):**
  - Split across [`sdf.blood`](pcg/sdf.blood), [`surface_nets.blood`](pcg/surface_nets.blood), [`pbr.blood`](pcg/pbr.blood), [`recipe.blood`](pcg/recipe.blood), [`wire.blood`](pcg/wire.blood), and [`room_baker.blood`](pcg/room_baker.blood) with colocated [`room_tests.blood`](pcg/room_tests.blood).
  - Acyclic `SdfOp` (`Box`, `Sphere`, `Cylinder`, `Capsule`, `Union`, `Subtract`, `SmoothUnion`, exact shifted-lattice `Repeat`, `Transform`) with bounded `O(unique (node, coord))` memoized evaluation (`eval_sdf`, `eval_sdf_counted`), analytical `compute_sdf_bounds`, and Manifold Dual Surface Nets mesh baking (`bake_sdf_mesh`, `bake_sdf_mesh_with_mode` with `SdfBakeMode.Closed` / `SdfBakeMode.Clipped`, Asymptotic Decider face disambiguation, and scale-relative degeneracy checks).
  - Acyclic `PbrOp` (`WoodPlank`, `PlasterWall`, `TileGrid`, `RustMetal`, `WornFabric`, `NoiseOverlay`, `Blend`) with `O(nodes)` iterative DAG evaluation (`eval_pbr`, `eval_pbr_counted`) baking deterministic albedo, ORM, and tangent-space normal maps (`bake_pbr_texture`, `encode_pbr_to_ktx2`).
  - `RoomRecipe` (thick interior and exterior walls with exact physical jamb/sill/lintel door and window cutouts and reveals, doorway-clipped baseboards on all 4 walls, floor, ceiling, materials, and auto-bounded SDF props) with strict finite and wire-limit validation, `< 2 KB` canonical binary serialization (`encode_room_recipe`, `decode_room_recipe`), `horror_bedroom_corridor_recipe`, `bake_room_to_meshlets`, and end-to-end `.fpak` bundle packing (`pack_room_recipe_to_fpak`).

## Procedural surface detail

The [detail operators](detail/) run offline. They use the mesh's coordinate units for distances and radians for angles. Supply finite, consistently wound triangles with shared indices along joined edges. Geometric face normals come from winding. Generated meshes can go straight to `build_meshlets`.

### Hard edges

Call [`micro_bevel`](detail/micro_bevel.blood) with a `RawMesh` and `MicroBevel { radius: 0.05, crease_angle_rad: 1.0, segments: 3 }`. One segment gives a chamfer. Additional segments follow a [rolling-ball fillet](https://www.sciencedirect.com/science/article/pii/0010448589900468). The radius measures the circular cross-section. The tangent rail sits `radius * tan(dihedral / 2)` from the original edge. Coplanar diagonals share vertices, open boundaries stay open, and an isolated ridge tapers at its endpoints.

Keep the radius below the local feature size. The operator rejects disconnected vertex fans and collapsed or inverted triangles. It does not resolve intersections between distant parts of a mesh. For dense geometry, [`rounded_edge_normal`](detail/rounded_normal.blood) blends two unit normals by distance to their shared edge. `rounded_edge_shader()` emits the same function in the common float3 syntax of HLSL, Slang and MSL. Import the `metal` namespace in the Metal caller.

### Recessed panels

Pass [`panel_seams`](detail/panel_seams.blood) an ordered loop of `PanelPoint` values, a `PanelSeam` and a `SilhouetteProfile`. Wind the loop counterclockwise from the front and omit the repeated endpoint. Use a simple planar or gently curved loop whose inset and back can be triangulated from their vertex averages. Local normals define the recess direction. The result includes a closed back and a visibility factor per vertex. A floor with `panel_gap_darkening = 0.75` retains 25% ambient light.

Measure `inset` to the outer lip. Leave room for both chamfers within `seam_width` and keep `seam_depth` below the panel thickness. The profile samples periodic waves and fastener domes at the supplied perimeter vertices. Provide enough samples across each dome and wave to resolve its silhouette. Use `SilhouetteProfile {}` for a clean edge.

### Grounded clutter

[`clutter_scatter`](detail/clutter_scatter.blood) accepts a surface, ordered `ClutterClass` requests, axis-aligned `ClutterObstacle` boxes and `ScatterOptions`. Request large props first. Each returned transform gives an embedded position, surface normal, yaw around that normal, source triangle, class index and spherical footprint radius. Positive embed depth moves the anchor into the surface.

The sampler draws seeds from the area distribution of slope-eligible triangles, then walks [Bridson annulus candidates](https://www.cs.ubc.ca/~rbridson/docs/bridson-siggraph07-poissondisk.pdf) across adjacent triangles. The 3D grid checks anchor separation against the larger of `minimum_distance` and the sum of both footprint radii. Boundary, slope and bend barriers need `edge_clearance` plus the footprint radius. Set `allow_overhang` to omit the radius from that margin. Exhausting the attempt budget can return fewer placements.

Grid work scales linearly with placement count for fixed radius ratios, attempt limits and local tessellation. Seed lookup uses binary search. Obstacle tests scan the supplied boxes. Run the [native fixture](detail/clutter_scatter_tests.blood) with `blood --frozen test pkg/assets/detail --engine native --show-output` to print the development build's scatter time in nanoseconds. The timed section includes surface and grid construction and excludes fixture generation, replay and exhaustive pair verification. These are CPU measurements. Shader compilation and device shading require separate validation.

## Offline verification

Run the CPU suite without a GPU or host capabilities:

```sh
blood --frozen test pkg/assets
```
