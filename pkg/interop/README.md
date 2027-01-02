# Interchange

The [Annex B reader](container/codec/access_unit.blood) preserves the terminal escape byte of H.264 CABAC zero words in coded slices. It checks the active PPS entropy mode and rejects malformed four-byte escapes. The [regression cases](container/mux/mux_annex_tests.blood) cover repeated zero words, a CAVLC slice and invalid fourth bytes.

Use [the MOV writer](../../docs/mux.md) to package each Annex B camera with its exact stereo sample interval and resume an interrupted write. `MuxMovie` owns the validated stream, sample tables and PCM; `MovieMix` and `mux_movie(stream, mix)` in [container/mux/mov/movie.blood](container/mux/mov/movie.blood) are the generic helper that builds a movie from a drained `MuxStream` view, packet list, Annex B bytes and interleaved stereo 48 kHz float samples with an edit origin and file limit. `MovieMix` carries `first_frame`, `first_sample`, `samples` and `file_limit`; the view must carry the same `first_frame` and the mix origin must equal the view sample range start.

For a file-backed camera, [MuxWriter](container/mux/mov/write.blood) validates each access unit and its exact stereo interval against the same frame clock, codec state and layout as `MuxMovie`. Persist each emitted media part privately and follow [the replay protocol](../../docs/mux.md#stream-a-camera) before publication. The 64 GiB streamed limit is separate from the 1 GiB owned-buffer limit. The writer emits an extended `mdat` only when needed and selects `stco` or `co64` independently for each track.

`verify_mov(bytes)` in [container/mux/mov/verify.blood](container/mux/mov/verify.blood) strictly parses the QuickTime MOV profile written by `MuxMovie`: `ftyp`/`mdat`/`moov`, movie and track headers, `avc1`/`hvc1` (AVC/HEVC parameter-set boxes validated), `lpcm` version 2 (`chan`, 48 kHz stereo float32) sample descriptions, `stts`/`stss`/`stsc`/`stsz` and `stco` or `co64` tables, sample layout and NAL length framing, edit-free clock consistency, exact interleaved `mdat` coverage and no gaps or overlaps. It returns typed `MovError` failures, the parsed `MovVideoTrack` and `MovAudioTrack` facts, and SHA-256 digests of the raw video sample payloads and audio PCM bytes. The [picture and access-unit reader](container/codec/access_unit.blood) validates each track's canonical decoder configuration against the parameter sets, extent and optional coded frame rate, preserves legal terminal `00 00 03` H.264 CABAC zero-word escapes after verifying the active PPS entropy mode while rejecting CAVLC, HEVC and illegal four-byte escapes, and rejects silent midstream parameter-set or resolution changes. It checks access unit and slice headers, picture order and IDR agreement with the sync table. Entropy-coded picture data and PCM samples remain undecoded.

For a file, supply a [`MovSource`](container/isobmff/window.blood) layer and call `verify_mov_source(length)` with a callback that receives the zero-based chunk index and its 32-byte PCM SHA-256. Only use the observations if verification succeeds. The in-memory entry point uses the same parser. The reader requests aligned blocks of at most 64 KiB, retains the validated track tables and reads across block boundaries without allocating a complete movie, metadata box or sample. The [film host](../film_host/movie.blood) owns file handles, stable identity checks and block pins.

To deliver an approved AVC (`avc1`) or HEVC (`hvc1`) camera as a fast-start (`moov < mdat`) MP4, use [`remux_mov_source`](container/delivery.blood) or `remux_mov_bytes` with its trusted MOV SHA-256, or [`remux_source`](container/remux_mp4.blood) (with [Annex-B streaming](container/remux_annex.blood)) to auto-detect MOV (`qt  `), MP4 (`avc1`/`hvc1`/`hev1`), and raw Annex-B (H.264/HEVC) inputs. Both exact rational cinema rates (`24000/1001` -> `timescale = 24000, delta = 1001`, `30000/1001` -> `timescale = 30000, delta = 1001`, and generalized `fps_num/fps_den`) and integer cinema rates (`24`, `25`, `30`, `48`, `60` -> `timescale = fps * 1000, delta = 1000`) are preserved with zero-drift 64-bit integer timing, 64-bit `co64` chunk offsets beyond 4 GiB, and ISO/IEC 14496-15 [`hvcC`/HEVC](container/codec/hevc.blood) (`ftyp` compatible brands `isom`, `iso2`, `hvc1`, `mp41`, plus `stss` sync flagging for IDR/CRA/BLA keyframes). MP4 passthrough preserves exact per-packet AAC `stts` durations and input edit lists without synthesizing priming delays or trimming short final packets, and rejects unsupported edit lists, coded-duration shortfalls, or differing in-band parameter sets explicitly. Streaming MOV remux keeps the two-pass zero-allocation 48 kHz stereo AAC-LC path and bounded 64 KiB block window. Use [`verify_delivery_mp4_rational`](container/verify.blood) to validate emitted AVC and HEVC fast-start deliveries offline. See [delivery clocks, staging and limits](../../docs/mux.md#make-a-fast-start-mp4).

When two codecs share the same absolute sample interval, verify the first movie with both the mux replay and the independent container reader. Then use [`MuxMovie.into_pcm(move movie)`](../../docs/mux.md#prepare-a-camera) to transfer the original float32 vector to the next mix. Consuming the movie ends access to its stream and tables. The transfer preserves every sample bit without another PCM allocation.

The [GLB](glb/world.blood) and [USDA](usda.blood) exporters accept the same room recipes. Both use [`floki_graph.world.build_room`](../graph/README.md#build-a-room) to place props and surfaces before conversion.

## Live viewport contracts

[ADR 0003](../../docs/adr/0003-live-companion-viewport.md) defines the producer, media and review boundaries. [Companion](../companion/README.md) consumes these CPU-only contracts in its authenticated loopback transports.

Freeze the [frame key and receipt](viewport/contract.blood) at presentation. Its project, session incarnation, build, applied revision, epoch, view, request and sequence identify the picture. Keep the stream guard outside saved simulation state. Advance it on every seek, rollback or reconfiguration and reject completions for another epoch or request. [JSON counters](viewport/wire.blood) are unsigned decimal strings, including for values above the browser's safe integer range.

Use `FrameReceiptRef.partition()` for the half-open 240 Hz tick and 48 kHz sample intervals of an absolute exposure. For a pick, supply the matching full source extent, crop, rotation and painted rectangle in backing pixels. `pick` rejects bars, samples the centre and retains the outward-rounded source footprint. Resolve only against evidence for the frozen request. Refine a scaled or ambiguous pick on the original lossless layer at 1:1. A miss remains a miss.

### Media records v1

The [binary codec](viewport/wire.blood) writes `FLVP`, version 1 (u8), kind (u8), flags (u16), JSON byte count (u32), then payload byte count (u32). Integers are big endian. Follow those 16 bytes with UTF-8 metadata and the exact binary payload. Flag 1 is an IDR on a motion frame. Reject all other flag bits. Kinds 1 through 6 are Config, Frame, Still, Audio, Discontinuity and End.

Start with Config. Each track starts at or above its configured sequence. Use independent increasing sequences for motion, stills and audio. Start motion with an IDR and require another after a sequence gap. After Discontinuity require a new Config with a higher epoch before any further data. End closes the stream. `ViewportDecoder.read` advances the offset by reference and returns at most one owned record. Drain coalesced bytes before passing the next chunk at offset zero. Discard a failed decoder. Call `finish` at EOF.

The limits are 4 KiB of JSON, 4 MiB per H.264 access unit, 64 MiB per PNG, 256 KiB of stereo PCM and 16,777,216 decoded pixels. Companion checks PNG dimensions and RGBA bytes with the independent Blood image decoder. Motion producers still need an IDR check against their encoded access units. The framing tests use synthetic bytes.

### Agent requests

The [typed method and params](viewport/delta.blood) cover `session.describe`, `scene.diff`, `feedback.since`, `feedback.get`, `replay.receipt` and `evidence.get`. A delta cursor is the last event consumed. Pass the returned `rev` as the next scene `baseRev`, even halfway through a revision. Stop at `more: false`. Every result page fits both 32 changes and 4 KiB of compact JSON. A null change value removes a field. On `resync_required`, describe the bound session again and recover a scoped snapshot before applying more changes.

The writer verifies `opId` and `expectedRev` against durable records using normalized operation bytes. An identical retry receives the original commit. A conflicting reuse fails. Lookup IDs refer to authorized records, never filesystem paths. These CPU contracts stay in `caps: []`. The [agent adapter](../cli/preview/agent.blood) binds these types to official Blood JSON-RPC and MCP.

Run `blood --frozen test pkg/interop/viewport` for the CPU contracts.

## Rotations

The [BVH adapter](bvh.blood) uses the [double-precision quaternion product](../math/README.md) to compose a parent rotation with each local pose. The conjugate removes a unit parent rotation when returning to local space. The [Euler conversion](gltf_bvh.blood) applies channels in the declared order.

## PNG

Use [`PngCodec.encode_rgba8`](png.blood) for pixels that already have a display transform. The input must contain four bytes per pixel in row order. The encoder uses `std.compress.deflate` and always writes 8-bit RGBA (PNG color type 6). It preserves the alpha channel on opaque frames and preserves RGB values under zero alpha.

The linear-image encoder quantizes normalized samples without applying a transfer curve. Out-of-range samples fail. The [decoder](png.blood) checks the Floki profile and bounds decompression by the image dimensions. When the expected raster is known, `codec.decode(bytes, .Some(extent))` rejects a different `IHDR` before collecting or inflating image data.

Run `blood --frozen test pkg/interop/png_tests.blood` for round trips and malformed input checks. Encoders can choose different filters. Compare decoded pixels when checking image fidelity.

## OpenEXR

Use [`ExrCodec.inspect`](exr/reader.blood) to read the header and `decode_image` to validate the scanlines and load every named channel. [`encode_image`](exr/writer.blood) accepts the planes in any order and writes them in lexical order. The codec supports a single uncompressed OpenEXR v2 scanline part with contiguous chunks and full-resolution channels. Both line orders decode to rows starting at the signed data window minimum. Preserve the separate display window when exporting a crop.

- Store finite HALF and FLOAT values in `ExrPlane.samples`. HALF rounds to nearest with ties to even on output and rejects magnitudes above 65,504. FLOAT retains the full float32 bit pattern of finite samples.
- Store UINT values in `ExrPlane.integers`. Keep object IDs in this array through masking so adjacent values above 2²⁴ stay distinct.
- Set [`ExrColor.scene_linear(.AcesCg)`](exr/profile.blood) only for known linear AP1 samples. [`image.beauty(.AcesCg)`](exr/codec.blood) requires a matching explicit color ID and floating R, G, B and A planes. It preserves associated values, including light at zero coverage. The [compositing guide](../../docs/compositing.md#connect-a-plate) shows how to pass them to the renderer.

The `encode` and `decode` API uses origin-zero ACEScg RGBA HALF files with an explicit scene-linear ACEScg profile ID and AP1 chromaticities. Neither API performs a color conversion. `header` and `decode` reject pre-profile AP1 files that lack a color ID with `Unsupported`; the generic typed reader (`inspect` and `decode_image`) preserves the absent profile as metadata, and `decode_aov` and `beauty` require the explicit profile. `ExrCodec.decode_ap1_offline` is an explicit offline migration helper for those pre-profile RGBA HALF files; it is never the default header, decode or beauty path.

Run `blood --frozen test pkg/interop/exr` to check the canonical layout, explicit-profile rejection, the offline helper, mixed samples and invalid files.

## Offline asset exchange

Use [GlbCodec](glb/reader.blood) for embedded GLB 2.0 assets, [StageCodec](stage/codec.blood) for editable ABI 1 USDA layers with shot physics and [VdbCodec](volume/reader.blood) for sparse scalar OpenVDB grids. Inspect `GlbProjection.losses` before using room proxies. The [profile guide](../../docs/interop.md) explains the limits, CPU tests and paired UsdVol export.

Use [offline asset migration](../../docs/asset-migration.md) to repack one file or check a package against the selected Floki stage variants. Inspect each file's losses and the stage's deferred payloads before replacing originals. The GLB position cache samples fixed topology on the rational stage clock. USDC, USDZ, Alembic and deep or multipart EXR remain unsupported.

## Prepare Roblox imports

Use [Forge](forge/glb.blood) to turn closed shells, baked RGBA maps and an optional skin into a GLB per partition, four PNGs and a manifest. The [calibration guide](../../docs/roblox-bridge.md#produce-a-calibration-bundle) covers scale, the metal and rough spheres, a hand gesture and a planted stride. Retain the manifest for marker and material data. Studio import fidelity requires a separate authorized check.

## Export an edited polygon mesh to GLB

Use `GlbCodec.project_sop` with the edited `floki_graph.SopMesh`, its `GeometryBinding` and a `Map<str, floki_core.StableId>` keyed by exact face material names. For cooked geometry, pass the binding that selected the mesh. For a newly authored revision, obtain its binding with `mesh.bind(provider)?`. A stale binding, invalid mesh or unresolved material fails before export.

```blood
let codec = floki_interop.GlbCodec {}
let asset = codec.project_sop(mesh, binding, materials)?
// Inspect asset.glb.losses and retain asset.binding and asset.primitives.
// Continue only if the reported changes are acceptable.
let bytes = std.bytes.Bytes.new()
codec.encode(asset.glb.document, mut bytes)?
let back = codec.decode_report(bytes.view_of())?
back.require_clean()?
```

The document has one identity node and one mesh in right-handed Y-up metres. Each distinct material name gets one indexed primitive and a same-named, nonmetallic placeholder. Names sort lexically and faces sort by full ID within each name. Each polygon starts at its lowest point ID and follows the original winding. This gives the same fan and triangle IDs as `SceneInstanceV2.from_sop`. A vertex is shared only within one primitive for the same point ID and equal source UV. Distinct UVs stay split even when they round to the same binary32 pair.

### Trace a decoded corner

Keep the returned map with this exact export. Check that the decoded document equals `asset.glb.document` before using its indices. Another tool can reorder or merge vertices. Keep the original mesh and binding for edits.

```blood
let primitive: view floki_interop.GlbPrimitive = back.document.meshes[0].primitives[i]
let source: view floki_interop.GlbSopPrimitive = asset.primitives[i]
let triangle = source.triangles[t]
let j = primitive.indices[3 * t + k].to_u64()
let vertex: view floki_interop.GlbSopVertex = source.vertices[j]
```

For triangle `t` and corner `k` in 0 through 2, the pair `(triangle.face, vertex.point.id)` identifies the authored corner. `vertex.uv` is its original UV. `triangle.id`, `triangle.origin`, `vertex.point.origin` and `source.material` preserve the triangle identity, face and point lineage, and resolved material ID. Numeric slots can change after an edit. Use IDs for comparisons across revisions.

### Limits

- Only the document is encoded. The projection always reports identity, polygon and material losses, so `asset.glb.require_clean()` fails. A clean decode concerns the encoded GLB alone. The file cannot recover polygon loops, groups, wear, creases, sculpt masks, edit history or the external IDs. No textures or shading are baked.
- Positions and UVs are stored at binary32 precision. The projection reports each channel that rounded. Nonfinite packed values, collapsed or reversed geometric triangles and degenerate fans fail. A collinear edge split can produce such a fan even on a valid polygon.
- The mesh is limited to 1,048,576 triangles. Each material consumes three accessors. The existing GLB table, component and byte limits still apply.

Run `blood --frozen test pkg/interop/glb/sop_tests.blood` for the CPU round trips and failure cases. The USDA, stage and GLB world round-trip tests construct `floki_graph.calibration_studio()` directly in memory without reading host fixture files.
