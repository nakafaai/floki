# Interchange

`floki_interop` is the Pure Blood media container, live viewport framing, image, skeleton and offline 3D asset interchange library. Detailed workflows live in the linked guides; this README indexes the package modules and core API invariants.

- **Capabilities ([`package.blood`](package.blood)):** `caps: []` (`test_caps: [.Fs]`); zero FFI, zero `std.Unsafe`.
- **Dependencies:** `audio` (`.Blood`), `floki_core`, `floki_math`, `floki_graph`.
- **Guides:** [MOV and MP4 muxing](../../docs/mux.md), [Companion viewport ADR](../../docs/adr/0003-live-companion-viewport.md), [compositing plates](../../docs/compositing.md#connect-a-plate), [interchange profiles](../../docs/interop.md), [asset migration](../../docs/asset-migration.md), [Roblox calibration](../../docs/roblox-bridge.md#produce-a-calibration-bundle).

## Module map

| Area | Key modules | Purpose |
| --- | --- | --- |
| MOV/MP4 containers | [`container/mux/mov/movie.blood`](container/mux/mov/movie.blood), [`write.blood`](container/mux/mov/write.blood), [`verify.blood`](container/mux/mov/verify.blood), [`container/delivery.blood`](container/delivery.blood), [`remux_mp4.blood`](container/remux_mp4.blood), [`remux_annex.blood`](container/remux_annex.blood), [`container/verify.blood`](container/verify.blood), [`container/codec/access_unit.blood`](container/codec/access_unit.blood), [`hevc.blood`](container/codec/hevc.blood) | `MuxMovie`, `MovieMix`, `MuxWriter`, `verify_mov`/`verify_mov_source`, fast-start MP4 remux (`remux_mov_source`, `remux_source`), `verify_delivery_mp4_rational`, AVC/HEVC validation |
| Live viewport | [`viewport/contract.blood`](viewport/contract.blood), [`wire.blood`](viewport/wire.blood), [`delta.blood`](viewport/delta.blood) | `FrameReceiptRef`, `FLVP` binary framing (`ViewportDecoder`), paged JSON-RPC/MCP delta contracts |
| Images and motion | [`png.blood`](png.blood), [`exr/codec.blood`](exr/codec.blood), [`reader.blood`](exr/reader.blood), [`writer.blood`](exr/writer.blood), [`profile.blood`](exr/profile.blood), [`bvh.blood`](bvh.blood), [`gltf_bvh.blood`](gltf_bvh.blood) | `PngCodec`, `ExrCodec` (canonical ACEScg HALF + generic scanline), BVH/Euler adapters |
| 3D offline exchange | [`glb/reader.blood`](glb/reader.blood), [`sop.blood`](glb/sop.blood), [`world.blood`](glb/world.blood), [`stage/codec.blood`](stage/codec.blood), [`usda.blood`](usda.blood), [`volume/reader.blood`](volume/reader.blood), [`migration/repack.blood`](migration/repack.blood), [`forge/glb.blood`](forge/glb.blood) | GLB 2.0, `GlbCodec.project_sop`, USDA/`StageCodec`, OpenVDB sparse grids, repacking, Roblox Forge |

## Containers and fast-start delivery

See [docs/mux.md](../../docs/mux.md) for the replay protocol, staging rules and limits.

- **MOV authoring and verification:** [`mux_movie(stream, mix)`](container/mux/mov/movie.blood) builds an owned MOV (<= 1 GiB) from a `MuxStream` and 48 kHz stereo float32 `MovieMix`; [`MuxWriter`](container/mux/mov/write.blood) streams up to 64 GiB with extended `mdat` and `stco`/`co64`. [`MuxMovie.into_pcm`](../../docs/mux.md#prepare-a-camera) transfers PCM without reallocation. [`verify_mov`](container/mux/mov/verify.blood) and 64 KiB windowed [`verify_mov_source`](container/isobmff/window.blood) validate `avc1`/`hvc1`, `lpcm` v2, sample tables, NAL framing, H.264 CABAC terminal `00 00 03` escapes ([`access_unit.blood`](container/codec/access_unit.blood)) and exact `mdat` coverage.
- **Fast-start MP4 remux:** [`remux_mov_source`](container/delivery.blood) / `remux_mov_bytes` and auto-detecting [`remux_source`](container/remux_mp4.blood) (MOV, MP4, raw AVC/HEVC Annex B) emit `moov < mdat` MP4s with exact 64-bit rational timing (`24000/1001`, `30000/1001`, integer rates), `co64` > 4 GiB, ISO/IEC 14496-15 [`hvcC`](container/codec/hevc.blood), passthrough AAC `stts`/edit lists and two-pass streaming 48 kHz stereo AAC-LC. Validate offline via [`verify_delivery_mp4_rational`](container/verify.blood).

## Live viewport contracts

[ADR 0003](../../docs/adr/0003-live-companion-viewport.md) defines the boundaries consumed by [Companion](../companion/README.md) and bound to MCP in [`../cli/preview/agent.blood`](../cli/preview/agent.blood). Freeze [`FrameReceiptRef`](viewport/contract.blood) at presentation, bump stream epoch outside simulation state on seek/rollback, use `partition()` for 240 Hz / 48 kHz spans, and resolve `pick` only against the frozen request's evidence.

### Media records v1

[`viewport/wire.blood`](viewport/wire.blood) writes big-endian 16-byte headers: `FLVP`, version `1` (`u8`), kind (`1` Config, `2` Frame, `3` Still, `4` Audio, `5` Discontinuity, `6` End), flags (`u16`, bit 0 = IDR on Frame), JSON length (`u32`) and payload length (`u32`), followed by UTF-8 metadata (decimal-string `ViewportCounter`s) and payload. Start with `Config`, require IDRs at motion start and after gaps, require a higher-epoch `Config` after `Discontinuity`, drain `ViewportDecoder.read` completely and call `finish` at EOF. Limits: 4 KiB JSON, 4 MiB H.264 AU, 64 MiB PNG, 256 KiB stereo PCM, 16,777,216 px.

[`viewport/delta.blood`](viewport/delta.blood) defines paged queries (`session.describe`, `scene.diff`, `feedback.since`, `feedback.get`, `replay.receipt`, `evidence.get`; <= 32 changes and <= 4 KiB JSON/page, `resync_required` recovery) and idempotent `opId`/`expectedRev` mutations.

## Images, rotations and offline exchange

- **PNG ([`png.blood`](png.blood)):** `PngCodec.encode_rgba8` writes 8-bit RGBA (`std.compress.deflate`) preserving alpha and RGB under zero alpha; `decode(bytes, .Some(extent))` rejects unexpected `IHDR` dimensions before inflating.
- **OpenEXR ([`exr/codec.blood`](exr/codec.blood)):** Uncompressed OpenEXR v2 single-part scanline (`HALF`/`FLOAT` in `ExrPlane.samples`, `UINT` IDs in `ExrPlane.integers`). Canonical `encode`/`decode`/`header`/`beauty` require explicit [`ExrColor.scene_linear(.AcesCg)`](exr/profile.blood); use `decode_ap1_offline` only for pre-profile offline migration. See [connect a plate](../../docs/compositing.md#connect-a-plate).
- **Rotations and 3D assets:** [`bvh.blood`](bvh.blood) / [`gltf_bvh.blood`](gltf_bvh.blood) use [double-precision quaternions](../math/README.md). [`glb/world.blood`](glb/world.blood) and [`usda.blood`](usda.blood) share [`floki_graph.world.build_room`](../graph/README.md#build-a-room). See [docs/interop.md](../../docs/interop.md), [docs/asset-migration.md](../../docs/asset-migration.md) and [docs/roblox-bridge.md](../../docs/roblox-bridge.md#produce-a-calibration-bundle) for `GlbCodec`, `StageCodec`, `VdbCodec`, `migration/` and `Forge` (USDC/USDZ/Alembic/multipart EXR unsupported).

## Export an edited polygon mesh to GLB

Call `GlbCodec.project_sop` ([`glb/sop.blood`](glb/sop.blood)) with an edited `SopMesh`, its `GeometryBinding` (or `mesh.bind(provider)?`) and material `Map<str, StableId>`:

```blood
let codec = floki_interop.GlbCodec {}
let asset = codec.project_sop(mesh, binding, materials)?
// Inspect asset.glb.losses; retain asset.binding and asset.primitives.
let bytes = std.bytes.Bytes.new()
codec.encode(asset.glb.document, mut bytes)?
let back = codec.decode_report(bytes.view_of())?
back.require_clean()?
```

Writes one identity node and right-handed Y-up metre mesh with one lexically sorted indexed primitive per material, matching `SceneInstance.from_sop` winding and keeping distinct source UVs split. For triangle `t` and corner `k` (`0..=2`), `j = primitive.indices[3 * t + k].to_u64()` indexes `asset.primitives[i].vertices[j]` to recover `(triangle.face, vertex.point.id)`, original `vertex.uv` and `source.material`. Losses always include identity/polygons/materials (no loops, creases, masks or baked textures); positions/UVs are binary32 and max mesh size is 1,048,576 triangles.

## Verification

```sh
blood --frozen test pkg/interop/viewport pkg/interop/exr pkg/interop/png_tests.blood pkg/interop/glb/sop_tests.blood
blood --frozen test pkg/interop/container
```
