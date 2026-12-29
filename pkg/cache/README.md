# Floki cache

`floki_cache` is the canonical 100% Pure Blood library package implementing Floki's `.ftake` v1 content-addressed indexed simulation container and `.fpak` v1 chunked streaming asset container. It declares zero host capabilities (`caps: []`), zero host I/O, zero FFI imports, and zero `std.Unsafe`, operating exclusively on byte slices, buffers, and in-memory BLAKE3 chunk catalogs.

## Exports

- **Lossless block codec and sparse deltas (`codec.blood`):** deterministic Pure Blood LZ77 + RLE block compressor (`compress_block`, `store_raw_block`, `decompress_block`) with automatic incompressible raw fallback, CRC-32C verification, strict `max_raw_bytes` zip-bomb caps, and XOR sparse byte-delta helpers (`encode_sparse_delta`, `apply_sparse_delta`).
- **BLAKE3 content-addressed chunk store (`chunk_store.blood`):** 32-byte `ChunkId` digests (`ChunkId.from_bytes`, `to_hex`, `from_hex`) and `ChunkStore` automatic deduplication of identical static, sleeping, and inherited branch prefix payloads with read-back digest verification (`verify_all`).
- **`.ftake` container, branching, and zero-solver inspect (`ftake.blood`):**
  - Fixed 128-byte superblock (`FTAKE\0\r\n`, version 1, little-endian, manifest and whole-file BLAKE3 digests), 240 Hz rational clock header, O(1) tick and checkpoint lookup, and typed codecs for `RigidPoseRecord` and `floki_sim_core.CouplingImpulse`.
  - Zero-byte-copy take branching via `TakeArchive.branch_at(fork_tick, new_branch_tag, new_seed)` (delta `.ftake` encoding with `read_channel_with_parent`) and shared in-memory `TakeRepository`.
  - Zero-solver `inspect_bytes()` reading only the superblock, manifest, and chunk table metadata without decompressing chunk payloads, producing deterministic JSON (`TakeInspection.to_json()`).
- **`.fpak` chunked streaming asset container (`fpak.blood`):**
  - Fixed 128-byte superblock (`FPAK\0\r\n`, version 1, little-endian, table and whole-file BLAKE3 digests), canonical asset table keyed by normalized path, `AssetKind`, and content-addressed `ChunkId` slices.
  - Per-chunk `FpakCodec` framing supporting `Raw`, `Zstd`, `Deflate`, and tile-parallel `GDeflate`-compatible blocks via `std.compress`, with CRC-32C and BLAKE3 verification plus explicit `max_raw_bytes` ceilings.
  - O(1) lookup by logical path (`lookup_path`) and asset BLAKE3 digest (`lookup_hash`), streaming single-chunk and byte-range reads (`read_asset_chunk`, `read_asset_range`, `read_fpak_range_from_bytes`), and zero-decompress `inspect_fpak_bytes()` producing deterministic JSON (`FpakInspection.to_json()`).
- **Multi-GPU farm sharding (`sharding.blood`):** `plan_shards` and `plan_shards_range` partition inclusive tick ranges into balanced contiguous disjoint slices with nearest resume checkpoints, deduplicated required BLAKE3 chunk sets, and provable per-shard BLAKE3 manifest hashes.

## Offline verification

Run the CPU suite without a GPU or host capabilities:

```sh
blood --frozen test pkg/cache
```
