# Offline interchange

The codecs in `floki_interop` work on byte slices and append complete files to a caller-owned `std.bytes.Bytes`. They require no filesystem, network or graphics capability. A failed encode leaves the destination unchanged. Use a fresh destination for each standalone file.

| Task | Entry point | Result |
| --- | --- | --- |
| Read an embedded glTF asset | `GlbCodec.decode_report` | `GlbProjection` with an editable document and reported changes |
| Export Floki room geometry | `GlbCodec.project` | One scene per set, plus explicit losses |
| Write or pose a glTF asset | `GlbCodec.encode`, `GlbDocument.pose` | GLB 2.0 bytes or per-node world matrices and skin palettes |
| Read or write an ABI 1 text layer after OpenUSD serialization | `StageCodec.decode`, `StageCodec.encode` | `StageDocument` with the original manifest and optional stage clock |
| Read or write a scalar OpenVDB archive | `VdbCodec.decode`, `VdbCodec.encode` | `VolumeArchive` or a seekable format 225 file |
| Publish named fields with a relative USD reference | `VdbCodec.encode_stage` | `VolumeFiles` containing both the USDA and the VDB bytes |
| [Migrate a file or stage package](asset-migration.md) | `migrate_asset`, `migrate_stage` | Reopened bytes, content digests, losses, resolved dependencies and an optional GLB position cache |

## GLB 2.0

Coordinates are right-handed, Y-up and in metres. A node has either a static affine matrix or local translation, XYZW rotation and scale. The wire matrix is column-major. Floki stores its rows and multiplies column vectors. Local transforms apply scale, rotation, then translation. Parent multiplication retains any resulting world-space shear. A static local matrix with shear is refused.

```blood
let codec = floki_interop.GlbCodec {}
let imported = codec.decode_report(bytes)?
imported.require_clean()?
let pose = imported.document.pose(.Some(0), 0.5)?
let positions = pose.positions(imported.document, mesh_node, 0)?
codec.encode(imported.document, mut out)?
```

This example assumes animation zero and a mesh node with primitive zero. Pass `.None` to sample bind pose. Sample times are seconds. Outside the track, the nearest endpoint holds. STEP changes at the key. LINEAR uses the short quaternion arc. CUBICSPLINE stores incoming and outgoing derivatives per second, scales them by the key interval and normalizes evaluated rotations. A vanishing cubic rotation is invalid. Skinning applies the joint world matrix times the inverse bind matrix once. The result is already in world space.

The document preserves scenes and roots, hierarchy, shared mesh references, perspective cameras, labels, asset copyright, indexed and non-indexed triangle lists, one UV set, normals, tangent handedness, vertex color, four joint influences, skins and TRS animation. The reader accepts interleaved views, implicit zero data and sorted sparse overrides. It checks declared min/max after replacement. It validates ranges, strides, alignment, padding, finite values, parent uniqueness, cycles including disconnected ones, joint ancestry, scene membership, weights and key times.

Materials support OPAQUE, MASK with cutoff, BLEND, double-sided rendering, metallic-roughness factors, emissive factors and five texture slots. These are base color, metallic-roughness, normal with scale, occlusion with strength and emissive. Textures use embedded non-interlaced RGBA8 PNGs, validated by the existing PNG codec. The original image bytes and sampler parameters survive. No color-space conversion or baking is implied.

### Loss policy

- `decode_report` reports ignored unknown chunks, changed generator or minimum-version metadata, sparse materialization, normalized integer conversion and interleaving changes. `decode` returns the document directly when these packaging changes are acceptable.
- `require_clean` refuses the first recorded loss. Inspect `losses` for the whole list. This gate covers the reported changes. JSON formatting, omitted defaults, sampler sharing within animations, index width, binary layout and byte identity are outside the contract. Vertex, animation and inverse-bind values are packed as binary32. Bounds are recomputed after conversion.
- `project(world)` builds Floki room slabs and oriented box proxies, reuses geometry by material name, and records the opening camera and actor placements per shot. It reports omitted procedural data, surface appearance, semantic prop kinds, decals, lights, timing, actor meshes, poses, simulation and sound. It always has losses. Export its document only after accepting those losses. A general imported mesh or skeleton has no corresponding ABI 1 room object.
- The closed JSON profile rejects unknown fields, extras, extensions, external buffers or URIs, JPEG, additional UV or influence sets, unsupported primitive modes, morph targets, orthographic cameras, matrix animation and unsupported accessor types. Unused views, accessors or animation samplers are rejected to prevent silent deletion. Unsupported material or attribute fields are diagnosed at their source path.

The limits are 8 MiB of JSON, 128 MiB of BIN, 65,536 entries per main table, 16,777,216 accessor components including repeated uses, 64 MiB of embedded PNG data and 16,777,216 aggregate image pixels.

## USDA text layers

`StageCodec` keeps every shot's ordered physics declarations, including zero-strength entries and the full 64-bit seed. It checks finite directions and finite, nonnegative strengths. The [room solver](../pkg/physics/README.md) still owns target binding and preflight. Use the stage to retain those declarations when exporting a GLB proxy. The projection lists each affected shot under its `.physics` path.

`StageCodec` accepts a single `#usda 1.0` Floki ABI 1 layer with `World` as default prim, metres and Y-up. It allows OpenUSD property ordering, single and double quotes, comments, boolean 0/1, CRLF and the numeric spelling of the camera matrices produced by OpenUSD. It checks the float lens against the exact double focal length in millimetres. It delegates the reconstructed layer to the ABI reader to validate indexed prim paths, geometry, generated details, transform order, cameras, actor channels and the manifest. A local prop transform edit does not replace unrelated prims.

`StageClock` optionally preserves a positive equal pair of frame and time-code rates and a paired start/end range. Shot intervals remain integer nanoseconds. Native UsdLux intensity and sphere radius are binary32. When needed, the stage writer includes `floki:exactIntensity` and `floki:exactRadius` double attributes. They must agree with the corresponding native floats after rounding. Remove or update those companion attributes when editing the light. The original `UsdaCodec` remains the ordered ABI path without the optional clock or companion attributes.

The profile requires indexed prim order, one statement per line, canonical nested ABI JSON strings and the existing unit-cube topology. It refuses unknown properties, duplicate opinions, unsupported string escapes, different units or axes, layer composition, references, payloads, variants, arbitrary token lists, time samples and USDC. It does not evaluate a composed stage. Re-encoding regenerates the ABI layer, so comments, source quoting, property ordering and whitespace are lost. Precision lost by an earlier tool before the exact attributes were written cannot be recovered. Input is bounded to 16 MiB, 262,144 statements and 1 MiB per line.

## OpenVDB

`VolumeGrid` represents a named `Tree_float_5_4_3` grid. Coordinates are signed 32-bit voxel centres. `VolumeTransform.world` converts them to metres using a positive axis-aligned voxel size and a translation. The grid retains its class, float background and the active flag independently of sample value. An inactive negative level-set interior differs from an inactive exterior. Fog grids have no signed-distance convention. Constant cells cover aligned cubes of side 8, 128 or 4096. `grid.index()` rejects overlaps and exposes `active_voxels` and `sample(coord)` without expanding constant tiles.

```blood
let codec = floki_interop.VdbCodec {}
let grid = floki_interop.VolumeGrid.from_sdf("surface", shape, transform, clip)?
let archive = floki_interop.VolumeArchive { grids: [grid] }
let pair = codec.encode_stage(archive, "fields.vdb")?
```

Write `pair.vdb` at the relative name supplied to the codec and `pair.usda` beside it. The standalone UsdVol layer binds each uniquely named grid as an OpenVDBAsset with its class and float type. It authors no second scale. It requires identifier-safe names and a relative slash-separated path with no traversal. Resolving and publishing that pair within the project root belongs to the caller. This separate volume layer is outside the ABI scene reader.

`VolumeGrid.from_sdf` samples the existing sphere, axis-aligned box and capsule distance functions. The inclusive clip is at most 1024 samples per axis. The positive half-width is measured in voxels. Outside the clip the result is background. Distances inside the open band are active. Interior samples at or beyond the negative limit retain the negative background. Bounds on whole subtrees skip empty space and allow constant interior tiles. A 1024-cubed window does not guarantee that a dense field fits the budgets.

The writer emits a seekable format 225 archive using active-value masks, little-endian float data, separate topology and leaf buffers, and a deterministic file identifier. The reader handles uncompressed values, active-value masks, zlib, and Blosc 1 verbatim or byte-shuffled LZ4 float blocks. It checks descriptor offsets, repeated leaf masks, tree structure, compressed lengths and stored voxel counts. File and grid string, boolean, int32, int64, float, double, vec3i, vec3s and vec3d metadata are typed. A velocity scale can be retained as metadata. Vector-valued velocity grids are unsupported.

The tested OpenVDB 13.0 Python binding terminated during `readAll` with file-level `vec3s`. The same file with `vec3d` at that key opened successfully. File-level `vec3s` is therefore read-only in this profile. Choose `Vec3d` explicitly when exporting that property. Grid-level `vec3s` survived native grid read and re-export. That check used the grid API and did not verify Python dictionary conversion for the grid.

Grid order follows file descriptors. Spatial records are sorted on output. Redundant inactive background entries, compression choices, generated file statistics, delayed-load indexes, file UUIDs and the topology of equivalent empty space are not preserved. Other file versions, instances, duplicate names, non-float or half storage, unsupported metadata, rotations, shear, negative scales, nonuniform level-set scales and unsupported compression are refused. Fog and unknown scalar grids may have nonuniform scale. The limits are 128 MiB per archive, 256 grids, 2,097,152 explicit cells, 33,554,432 visited tree slots, 1,024 user properties per metadata map and 1 MiB per metadata value.

## Integration and verification

Select these APIs explicitly. The scene dispatcher accepts the ordered ABI layer, while GLB has its own document type and OpenVDB has its own archive type. Inspect projection losses before publishing an asset that requires fidelity to the source.

From the workspace root, run these CPU examples with Blood 0.0.30 after fetching the locked packages.

```sh
blood --frozen test pkg/interop/glb/interchange_tests.blood pkg/interop/glb/world_tests.blood
blood --frozen test pkg/interop/stage/codec_tests.blood pkg/interop/stage/volume_tests.blood
blood --frozen test pkg/interop/volume/archive_tests.blood pkg/interop/volume/sdf_tests.blood
```

The tests use the calibration studio, hand-authored binary controls and analytic distance checks. Reference values come from earlier Windows checks of representative assets with Khronos glTF Validator 2.0.0-dev.3.10, Three.js 0.187.0, OpenUSD 26.03 and OpenVDB 13.0. No renderer or GPU is required.

- The [glTF 2.0 specification](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html) defines GLB chunks, accessor encoding, skinning, materials and animation.
- [OpenUSD transform operations](https://openusd.org/release/api/class_usd_geom_xformable.html) and [OpenVDBAsset](https://openusd.org/release/user_guides/schemas/usdVol/OpenVDBAsset.html) define the native stage representation.
- The [OpenVDB 13 archive implementation](https://github.com/AcademySoftwareFoundation/openvdb/blob/v13.0.0/openvdb/openvdb/io/Archive.cc), [value compression](https://github.com/AcademySoftwareFoundation/openvdb/blob/v13.0.0/openvdb/openvdb/io/Compression.h) and [Blosc chunk format](https://github.com/Blosc/c-blosc/blob/main/README_CHUNK_FORMAT.rst) describe the binary layout.
