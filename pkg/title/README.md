# Floki title contract

[`floki_title`](package.blood) defines the game plan, exact tick schedule, scene data, action log, state trace and offline verification contracts. It depends only on `floki_core` and declares `caps: []`. Files, terminal I/O and process execution belong to the [player](../player/README.md) and [CLI](../cli/README.md#plan-run-replay-and-package-a-game-scaffold).

A title is a separate Blood workspace. Keep its levels, action meanings and state transitions in the consumer's rules package. The [generated adapter](../cli/game/scaffold.blood) implements [`floki_player.Rules`](../player/rules.blood) and calls `floki_player.play(rules.title(), rules.resources(), create)` from `game.main`. Its separate `game.main --emit-plan` invocation writes a binary snapshot of the same specification.

## Define and validate a plan

[`TitleSpec`](spec.blood) holds an ordered set of levels, targets and content bindings. Use [`spec.validate()`](check.blood) before use. Each `TitleIssue` identifies the problem and its element index. Header issues use `std.u64.MAX`.

| Value | Contract |
| --- | --- |
| `TitleSpec` | Current `TITLE_SCHEMA`, nonblank `id` and `title`, `tick_hz = 240`, one or two audio channels and at least one level. |
| `LevelSpec` | Unique nonblank `id`, nonblank `world_key`, lowercase SHA-256 `world_sha256`, `seed` (default 0) and a positive `ticks` budget (default 2,400). `spec.level_at(id)` uses an exact match. |
| `TargetSpec` | Unique nonblank `slug`, nonblank `profile` and optional `budget_mib` (default 0). The CLI requires a declared target even though the library accepts an empty list. |
| [`ContentBinding`](content.blood) | Unique nonblank `id`, `kind`, nonblank lookup `key` and a 64-digit lowercase hexadecimal `sha256`. Kinds cover worlds, meshes, textures, audio, scripts, saves and shaders. |

[`TitleSpec.encode_plan()`](plan_codec.blood) writes `FLKPLAN1`, a little-endian `u32` schema and the fields in declaration order. UTF-8 byte lengths and list counts are little-endian `u64` values. `TitleSpec.decode_plan(bytes)?` consumes exactly one current record, at most 16 MiB. Decoding checks the representation. Validation checks the values. `plan_digest()` hashes the exact encoded bytes with SHA-256. `ContentLedger.digest()` hashes the `FLKCONT1` domain, schema and ordered bindings.

The [document policy](documents.blood) reserves JSON and glTF names in
world keys, content keys, resource keys and portable asset paths. Each component
is checked case-insensitively after removing trailing `.gz`, `.zst`, `.zip`,
`.xz` and `.bz2` layers. For example, `levels.JSONC.zip.gz/map.fmesh` fails
validation and `run.json.actions` remains a valid recording name. Plan validation
reports `UnsupportedWorldKey` or `UnsupportedContentKey` at the offending index.

### Supply resources before play

Declare one [Resource](resources/verify.blood) for each content binding. Provide the same ID, key and kind, the exact source bytes and any prerequisite IDs in `requires_ids`. Procedural games with no content bindings supply an empty list. The [player](../player/session.blood) verifies the complete set and rejects missing or duplicate entries, digest mismatches, unresolved prerequisites and cycles before creating the state. Resource order is independent of declaration order. Identify resources by ID in the factory.

For a world, encode a [LevelDocument](level/scene.blood) with `doc.encode_level()?` and hash those bytes. The level ID, world key and digest must match the corresponding level and binding. World validation decodes and cooks the document. Opaque kinds are checked against both digest pins and [content signatures](documents.blood): disguised UTF-8 JSON (`{`/`[`), XML/HTML (`<`), GLB (`glTF`), ZIP (`PK`), and native executable headers (`MZ`, ELF, Mach-O) are rejected even when renamed, and typed extensions (`.png`, `.ktx2`, `.r8`, `.exr`, `.wav`, `.fmesh`, `.fpcg`, `.fpak`) must match their declared `ContentKind`, magic header and size bounds. `.fmesh` admits only the single canonical version 3 (`FMESH\0\r\n` magic, `>= 88` bytes) under `ContentKind.Mesh`, and `.fpcg` admits version 1 (`FPCG\0\r\n\0` magic, `>= 20` bytes) under `ContentKind.World`, `ContentKind.Mesh`, or `ContentKind.Texture`. `is_runtime_asset_path` in [asset.blood](assets/asset.blood) admits `.fpcg` alongside `.fmesh`, `.ktx2`, `.wav`, `.exr`, `.png`, and `.fpak` without altering cook `AssetFormat` tags. Use the full asset decoder in the consumer when decoding pixel, geometry or sample buffers.

### Example

With a valid `spec` from the title, use the same bytes and identity on both sides of a recording. This example runs inside a function that can propagate `floki_core.FlokiError`.

```blood
let bytes = spec.encode_plan()
let decoded = floki_title.TitleSpec.decode_plan(bytes.view_of())?
assert decoded.validate().is_empty()
assert decoded.plan_digest() == spec.plan_digest()

let identity = floki_title.simulation_identity(decoded, 0, decoded.levels[0].seed)?
let log = floki_title.ActionLog.new(identity)
log.record(floki_title.ActionEvent { tick: 0, action: 1, value: 1 })?
let encoded = log.encode()
let playback = floki_title.ActionLog.decode(encoded.view_of(), identity)?
assert playback.next_tick(0)?.len() == 1
```

### Schedule

The [schedule](schedule.blood) uses 240 simulation ticks per second and 48,000 sample frames per second, or 200 sample frames per tick. `tick_samples(t)` covers `[t * 200, (t + 1) * 200)`. `spec.sample_range(first_tick, ticks)` requires a positive count. `spec.ticks_for_frames(fps_num, fps_den, frames)` uses `floki_core.RationalRate` for an exact projection. Both use checked arithmetic. A 60-tick run spans 12,000 sample frames. The range describes time and provides no evidence of sound playback.

## Record and replay a session

[`simulation_identity(spec, level, seed)`](trace.blood) validates the plan and returns BLAKE3 over `FLKSMID1`, the 64-byte plan digest in hexadecimal, the zero-based level index and the effective seed. Both integers are little-endian `u64` values. Reuse this identity when decoding the input and state trace.

- [`ActionLog`](input/actions.blood) records `ActionEvent { tick: u64, action: u32, value: i32 }`. Use nonzero IDs and strictly increasing `(tick, action)` pairs. `next_tick(tick)?` borrows the batch and rejects repeated ticks or skipped pending events without advancing. `at(tick)` is independent of playback. `rewind()` resets the cursor.
- [`SimulationTrace`](trace.blood) stores one 32-byte state digest after each tick, including ticks without input. Implement `Rules.step` for the transition, `Rules.digest` for a stable BLAKE3 over all gameplay-relevant state and `Rules.describe` for the interactive text display. The player supplies the level index, seed and verified resource list to the state factory.
- `trace.first_mismatch(other)` returns the first unequal or missing tick, zero for different identities, or `.None` on agreement. Equality only covers what the title includes in its digest.

The binary action log (`FACT`) and trace (`FTRC`) each start with four magic bytes, a little-endian `u32` version, a little-endian `u64` count and the 32-byte simulation identity. Each permits at most 1,048,576 records. An event occupies 16 bytes and a state digest occupies 32. Each section ends with a BLAKE3 checksum of all preceding bytes in that section.

The [CLI session runner](../cli/game/run.blood) writes one `game.run`, `game.preview` or `game.slice` file per recording command. [`RecordedRun.encode(build)`](receipt.blood) writes the following fields in order. All integers use little-endian byte order.

| Field | Encoding |
| --- | --- |
| Format | Eight bytes, `FLKRUN01` |
| Build digest | 32 raw bytes of SHA-256 over the exact `game.build` file |
| Level and seed | Zero-based level index and effective seed, each a `u64` |
| Input | `u64` byte length followed by the complete `FACT` record |
| Trace | `u64` byte length followed by the complete `FTRC` record |
| Checksum | 32 bytes of BLAKE3 over every preceding byte in the outer record |

`RecordedRun.decode(bytes, spec, build)?` requires the current build digest, an exact record within `RUN_MAX_BYTES`, a nonempty trace within the level budget and no action beyond the trace. Replay uses the embedded events with the verified current build and compares every post-tick digest. No separate input file is required. These checks detect corruption and divergence. They do not authenticate the producer.

## Scenes and levels

[Scene data](level/scene.blood) uses stable 128-bit `EntityId` values. Prefab entities can carry a millimetre transform, collider, trigger, interaction, spawn point or script hook. `merge_prefabs` merges by stable ID, deduplicates identical entities and rejects conflicts. `LevelDocument.cook()` expands instances into ordered entities. Check `CookedLevel.matches_source(doc)` before loading a cooked level.

| Record | [Encoder](level/encode.blood) | [Decoder](level/decode.blood) |
| --- | --- | --- |
| `FLKPREF1` | `Prefab.encode_prefab` | `decode_prefab` |
| `FLKLEVL1` | `LevelDocument.encode_level` | `decode_level` |
| `FLKCOOK1` | `CookedLevel.encode_cooked` | `decode_cooked` |

Each decoder requires one complete validated record within the [scene limits](level/limits.blood), including a 16 MiB document ceiling. `SceneRuntime.load` builds sparse `EntityTable<T>` storage. `apply_transition` and `apply_transitions` handle push, pop and replace operations on the scene stack.

## Assets and distribution

[Asset validation](assets/asset.blood) and [binary codecs](assets/codec.blood) distinguish the archive produced by `cook` or `import` from the desktop bundle produced by `package`. Keep the two outputs in separate directories. Both contain a file named `package.receipt` with different types.

| Producer | Output | Reader |
| --- | --- | --- |
| Cook or import | `cook.manifest` | `AssetManifest.decode` |
| Cook or import | `asset.ledger` | `AssetLedger.decode`, including per-asset receipts, losses and license decisions |
| Cook or import | `package.receipt` | `AssetPackageReceipt.decode` |
| Desktop package | `bundle.manifest` | `BundleManifest.decode` |
| Desktop package | `bundle.ledger` | `BundleDigestLedger.decode` |
| Desktop package | `package.receipt` | `PackageReceipt.decode` |

Use `verify_asset_package` to check agreement across the asset documents. `spdx_valid` checks expression syntax. Import requires a declaration and cook can record an unspecified license. The [host cooker](../cli/game/import_cmd.blood) owns source validation, `assets.fpak` creation, readback and reload checks.

[Bundle verification](deliver.blood) requires sorted, unique paths, positive sizes, file digests and entry kinds. `bundle_entries_digest` hashes the `FLKBENT1` encoding of the ordered entries. The CLI sets `build_recipe_sha256` to the SHA-256 of the compiled build receipt. `verify_bundle(manifest, ledger, receipt)` checks the payload rollup, ordered ledger, manifest digest, title, plan, target and receipt status. The [packager](../cli/game/staging.blood) performs the file copies and readback. Library checks alone cannot prove that a staged executable launches.

## Golden frames

[`GoldenCorpus.encode` and `GoldenCorpus.decode`](frame.blood) use `FLKGCOR1` with a 16 MiB ceiling and at most 4,096 frames. The approval digest binds the capture metadata, reference digest, threshold and reviewer under `FLKAPRV1`. Changing any of these requires a fresh approval. `compare_rgba_frames` returns the mean and maximum normalized error, changed pixel count and fraction, a threshold result and a highlight image. The [frame verifier](../cli/game/frame_diff.blood) checks supplied PNGs and approval pins. It cannot grant reviewer approval.

## Verification

Run the focused checks from the engine root with Blood 0.0.30 and the locked dependencies available.

```sh
blood --frozen check pkg/title
blood --frozen test pkg/title --engine native
```

See the [plan](plan_codec_tests.blood), [action](input/actions_tests.blood), [trace](trace_tests.blood), [recording](receipt_tests.blood), [scene](level/codec_tests.blood), [asset](assets/codec_tests.blood), [delivery](deliver_tests.blood) and [frame](frame_tests.blood) tests. Readers require the current version. Keep any future migration in an explicit offline tool.
