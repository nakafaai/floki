# Floki title contract

`floki_title` defines the Pure Blood game plan, 240 Hz / 48 kHz schedule, binary asset admission, scene codecs, action log, state trace, delivery verification and golden frame contracts.

- **Capabilities ([`package.blood`](package.blood)):** `caps: []` (zero host I/O, zero FFI, zero `std.Unsafe`).
- **Dependencies:** `floki_core` only.
- **Hosts:** Filesystem, terminal I/O and process execution live in [`floki_player`](../player/README.md) and the [game CLI](../cli/README.md#plan-run-replay-and-package-a-game-scaffold). Titles stay in a consumer workspace implementing [`floki_player.Rules`](../player/rules.blood).

## Module map

| Area | Modules | Purpose |
| --- | --- | --- |
| Plan and schedule | [`spec.blood`](spec.blood), [`check.blood`](check.blood), [`plan_codec.blood`](plan_codec.blood), [`content.blood`](content.blood), [`schedule.blood`](schedule.blood) | `TitleSpec`, `LevelSpec`, `TargetSpec`, `ContentBinding`, `FLKPLAN1`/`FLKCONT1`, 240 Hz / 48 kHz schedule |
| Admission | [`documents.blood`](documents.blood), [`resources/verify.blood`](resources/verify.blood) | Anti-JSON/glTF path policy, disguised-payload and typed binary checks (`.fmesh`, `.fpcg`, `.fpak`, etc.) |
| Traces and runs | [`input/actions.blood`](input/actions.blood), [`trace.blood`](trace.blood), [`receipt.blood`](receipt.blood) | `simulation_identity` (`FLKSMID1`), `ActionLog` (`FACT`), `SimulationTrace` (`FTRC`), `RecordedRun` (`FLKRUN01`) |
| Scenes and delivery | [`level/scene.blood`](level/scene.blood), [`encode.blood`](level/encode.blood), [`decode.blood`](level/decode.blood), [`assets/asset.blood`](assets/asset.blood), [`codec.blood`](assets/codec.blood), [`deliver.blood`](deliver.blood), [`frame.blood`](frame.blood) | `FLKPREF1`/`FLKLEVL1`/`FLKCOOK1`, `SceneRuntime`, `is_runtime_asset_path`, cook/bundle receipts, `GoldenCorpus` |

## Define and validate a plan

Validate [`TitleSpec`](spec.blood) via [`spec.validate()`](check.blood) (`TitleIssue` uses `std.u64.MAX` for header errors): `TITLE_SCHEMA`, nonblank `id`/`title`, `tick_hz = 240`, 1-2 audio channels, >= 1 `LevelSpec` (unique `id`, `world_key`, lowercase SHA-256 `world_sha256`, `seed`, positive `ticks`), `TargetSpec`s (CLI requires >= 1), and [`ContentBinding`](content.blood)s (unique `id`, `kind`, `key`, 64-hex SHA-256).

[`TitleSpec.encode_plan()`](plan_codec.blood) writes little-endian `FLKPLAN1` (max 16 MiB); `plan_digest()` hashes exact encoded bytes with SHA-256, and `ContentLedger.digest()` hashes `FLKCONT1`.

**Anti-JSON/glTF and continuation-token policy ([`documents.blood`](documents.blood)):** World keys, content keys, resource keys and portable asset paths reject JSON-family, glTF, and private `.dat` audio continuation token extensions in every path segment case-insensitively after stripping trailing `.gz`, `.zst`, `.zip`, `.xz` and `.bz2` layers (`is_json_or_gltf_path`, `is_private_continuation_path`). For example, `levels.JSONC.zip.gz/map.fmesh` and `audio/sound.dat.gz` fail closed (`UnsupportedWorldKey`, `UnsupportedContentKey`, or `resource.format.continuation`), while `run.json.actions` and `audio/ambience.dat.wav` stay valid.

### Supply resources before play

Provide one [`Resource`](resources/verify.blood) per `ContentBinding` (empty list for procedural titles). [`floki_player`](../player/session.blood) verifies the full set before state creation, rejecting missing/duplicate entries, digest mismatches, unresolved `requires_ids` and cycles regardless of order.

- **Worlds:** Encode a [`LevelDocument`](level/scene.blood) via `doc.encode_level()?`; validation verifies ID/key/digest pins and cooks the level.
- **Opaque assets and canonical `.fmesh`/`.fpcg` admission ([`documents.blood`](documents.blood)):** Non-world payloads fail closed on disguised UTF-8 JSON (`{`/`[`), XML/HTML (`<`), GLB (`glTF`), ZIP (`PK`) and native executables (`MZ`, ELF, Mach-O) even if renamed, and typed extensions must match `ContentKind`, magic and bounds:
  - `.fmesh`: single canonical version 3 meshlet binary (`FMESH\0\r\n`, >= 88 B) under `ContentKind.Mesh`.
  - `.fpcg`: canonical version 1 procedural asset (`FPCG\0\r\n\0`, >= 20 B) under `World`, `Mesh`, or `Texture`; `is_runtime_asset_path` ([`assets/asset.blood`](assets/asset.blood)) admits `.fpcg` and `.qoa` alongside `.fmesh`, `.ktx2`, `.wav`, `.exr`, `.png` and `.fpak` without changing cook `AssetFormat` tags.
  - `.png`, `.ktx2`, `.exr` (`Texture`), `.r8`, `.wav`, `.qoa` (`qoaf`, >= 16 B, `Audio`), `.fpak`. Private `.dat` continuation files (`ambience.dat`, `sound.dat.gz`) fail closed with `resource.format.continuation`.

### Schedule and plan example

[`schedule.blood`](schedule.blood) defines 240 ticks/s and 48,000 samples/s (200 frames/tick; `tick_samples(t) = [t * 200, (t + 1) * 200)`), with checked `sample_range` and `ticks_for_frames` (`RationalRate`).

```blood
let decoded = floki_title.TitleSpec.decode_plan(spec.encode_plan().view_of())?
assert decoded.validate().is_empty() && decoded.plan_digest() == spec.plan_digest()
let id = floki_title.simulation_identity(decoded, 0, decoded.levels[0].seed)?
let log = floki_title.ActionLog.new(id)
log.record(floki_title.ActionEvent { tick: 0, action: 1, value: 1 })?
assert floki_title.ActionLog.decode(log.encode().view_of(), id)?.next_tick(0)?.len() == 1
```

## Record and replay a session

[`simulation_identity(spec, level, seed)`](trace.blood) hashes `FLKSMID1`, 64-byte hex plan digest, and little-endian `u64` level index and seed with BLAKE3.

- [`ActionLog`](input/actions.blood) (`FACT`): <= 1,048,576 16-byte `ActionEvent` records in strictly increasing `(tick, action)` order with nonzero IDs and trailing BLAKE3 (`next_tick` enforces sequential reads; `rewind` resets cursor).
- [`SimulationTrace`](trace.blood) (`FTRC`): one 32-byte post-tick state digest per tick (including idle ticks, <= 1,048,576) with trailing BLAKE3; `first_mismatch` locates the first diverging tick.
- [`RecordedRun`](receipt.blood) (`FLKRUN01`, written by [`../cli/game/run.blood`](../cli/game/run.blood) as `game.run`, `game.preview`, `game.slice`): 8 B magic + 32 B SHA-256 of `game.build` + `u64` level + `u64` seed + length-prefixed `FACT` + length-prefixed `FTRC` + 32 B trailing BLAKE3. `RecordedRun.decode(bytes, spec, build)?` enforces build digest, `RUN_MAX_BYTES`, nonempty trace and no actions past the trace.

## Scenes, assets, bundles and golden frames

- **Scenes ([`level/scene.blood`](level/scene.blood), [`encode.blood`](level/encode.blood), [`decode.blood`](level/decode.blood), [`limits.blood`](level/limits.blood)):** 128-bit `EntityId` prefabs (`FLKPREF1`), `LevelDocument` (`FLKLEVL1`) and `CookedLevel` (`FLKCOOK1`, <= 16 MiB). `merge_prefabs` deduplicates by ID; `cook()` expands instances; `SceneRuntime.load` fills sparse `EntityTable<T>` storage and `apply_transition` runs push/pop/replace transitions.
- **Cook/import vs desktop bundles ([`assets/codec.blood`](assets/codec.blood), [`deliver.blood`](deliver.blood)):** Keep outputs in separate directories (both write differently typed `package.receipt` files):
  - Cook/import ([`../cli/game/import_cmd.blood`](../cli/game/import_cmd.blood)): `cook.manifest` (`AssetManifest`), `asset.ledger` (`AssetLedger` + `spdx_valid`), `package.receipt` (`AssetPackageReceipt`), checked by `verify_asset_package`.
  - Desktop bundle ([`../cli/game/staging.blood`](../cli/game/staging.blood)): `bundle.manifest` (`BundleManifest`, `FLKBENT1`), `bundle.ledger` (`BundleDigestLedger`), `package.receipt` (`PackageReceipt`), checked by `verify_bundle`.
- **Golden frames ([`frame.blood`](frame.blood)):** `GoldenCorpus` (`FLKGCOR1`, <= 16 MiB, <= 4,096 frames), `FLKAPRV1` reviewer approval digest, and `compare_rgba_frames` metrics (used offline by [`../cli/game/frame_diff.blood`](../cli/game/frame_diff.blood)).

## Verification

```sh
blood --frozen check pkg/title
blood --frozen test pkg/title --engine native
```
