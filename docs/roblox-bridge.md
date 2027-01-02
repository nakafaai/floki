# Roblox asset forge and Studio bridge

`floki forge` exports closed meshes and baked PBR maps into GLB and PNG bundles. `floki studio` builds offline [Studio MCP](https://create.roblox.com/docs/studio/mcp) JSON requests, verifies readbacks, and enforces two-step operator approval and rollback. Every command runs offline with zero Studio connection, network, upload, `save_place`, publish, or permission escalation path.

The [router](../pkg/cli/studio/bridge.blood) rejects unknown JSON fields, symlinks/multi-link inputs, and JSON records over 64 MiB. Work in a private directory with fresh output paths. Local receipts check supplied bytes only; an authorized Studio operator must confirm import fidelity, permissions, playback, and recovery.

## Produce a calibration bundle

```sh
floki forge example beam > beam.json && floki forge export beam.json beam-out
floki forge example swatches > swatches.json && floki forge export swatches.json swatches-out
floki forge example gesture > gesture.json && floki forge export gesture.json gesture-out
floki forge example stride > stride.json && floki forge export stride.json stride-out
floki forge import-check beam.json 0 access.json base.json M01
```

Each `forge export` writes `ColorMap.png`, `NormalMap.png`, `RoughnessMap.png`, `MetalnessMap.png`, one GLB per partition, and `manifest.json` (input SHA-256, file hashes, stud bounds, pivots, collisions, bindings, markers) exclusively, reads files back, and writes `manifest.json` last. The [Forge writer](../pkg/interop/forge/glb.blood) stores part metadata and markers in glTF `extras`; keep `manifest.json` because Floki's general [GLB readers](../pkg/interop/glb/mesh.blood) use a closed profile.

- **Geometry and units:** Metres, Y up, right-handed, `-Z` forward, [0.28 m/stud](https://create.roblox.com/docs/physics/units) (`beam` = `2.8 x 0.28 x 0.56 m` = `10 x 1 x 2` studs). [Mesh validation](../pkg/interop/forge/mesh.blood) requires closed manifold shells, outward winding, unit normals, nonzero UV area, `4..=20,000` triangles/partition, and `CollisionFidelity` (`Box`, `Hull`, `Default`, `PreciseConvexDecomposition`). `import-check` verifies size, pivot, and placement within `0.01` stud and `0.1` degree without rescaling.
- **Maps and rigs:** RGBA8 inputs up to `4096 x 4096` (straight sRGB color; linear normal with optional `normal_y_down`; ORM green=roughness, blue=metalness; assign manually to [SurfaceAppearance](https://create.roblox.com/docs/reference/engine/classes/SurfaceAppearance)). `swatches` emits two 2-stud spheres (roughness 16/metalness 255 vs 240/0). `gesture` is a 16-joint R15 1.0 s wave (`WavePeak` at `0.5 s`, weights summing to 65,535); `stride` is a 0.8 s 60 Hz cycle advancing `0.96 m` along `-Z` (`LeftPlant` at `0 s`, `RightPlant` at `0.4 s`).

## Command reference

All `floki studio` subcommands take UTF-8 JSON inputs and write JSON to stdout (`review` prints a summary + 64-hex `approval`; `request ... --approve SHA256` emits the MCP `tools/call` array).

| Command | Purpose |
| --- | --- |
| `floki studio discover` / `template` | Emit `list_roblox_studios` request (never target production or zero IDs) or blank `StudioTarget` JSON. |
| `floki studio session\|inspect TARGET.json` | Emit Studio skill/state/permission checks or tree/attribute/`script_read` inspection requests. |
| `floki studio area TARGET.json` / `sources TARGET.json idle\|active` | Print exact `FlokiArea` attribute string or expected inactive/active script texts. |
| `floki studio access TARGET.json` / `snapshot ACCESS.json` | Emit denied-by-default `StudioAccess` form or read-only Edit Luau snapshot request. |
| `floki studio raft ACCESS.json BASE.json rbxassetid://ANIM_ID` | Generate optional calibrated 12-beam + Terrain + `Gesture` target state (`desired.json`). |
| `floki studio plan BASE.json DESIRED.json CURRENT.json` | Three-way merge into ordered `StudioJournal` (`journal.json`); rejects field conflicts. |
| `floki studio status JOURNAL.json CURRENT.json` | Classify state as original, applied, or interrupted ordered prefix with pending token. |
| `floki studio verify applied\|restored JOURNAL.json STATE.json` | Verify post-apply or post-rollback snapshot against the journal. |
| `floki studio review\|request apply ACCESS JOURNAL CURRENT [--approve SHA]` | Review or emit guarded Edit write payload. |
| `floki studio review\|request rollback RECOVERY JOURNAL LATEST ACCESS [--approve SHA]` | Review or emit reverse-order compensation for confirmed writes. |
| `floki studio review\|request install-server\|install-client\|reset-server\|reset-client ACCESS SOURCES [--approve SHA]` | Separate `multi_edit` boundary for server/client scripts (blocks on foreign source text). |
| `floki studio review\|request start\|stop\|wave\|invalid ... [--approve SHA]` | Guarded 2-player playtest actions (`start`: `ACCESS JOURNAL APPLIED ACTIVE_SOURCES`; `wave`/`invalid`: `PLAYING JOURNAL SEQ`; `stop`: `PLAYING`). |
| `floki studio probes PLAYING.json` / `verify-play JOURNAL APPLIED OBS` | Emit Server/Client 1-stud Box raycast probes or check the 7-pair rehearsal (`initial`, `invalid`, `wave`, `repeated`, `distant`, `returned`, `respawned`). |
| `floki studio verify-copies COPY_A.json COPY_B.json` | Offline CPU parity check across two independently recorded sandbox places. |

## Sandbox layout and access contract

The bridge creates no instances or scripts. Prepare an isolated, streaming-enabled test copy (replacing `Raft` with `target.scope`):

```text
Workspace / Raft (Model: FlokiSandbox=true, FlokiArea, FlokiRevision, FlokiPending="")
  Chunk1..Chunk3 (Model, Atomic) -> M01..M04, M05..M08, M09..M12 (anchored MeshPart + SurfaceAppearance)
  Rig (Model: R15 Humanoid/Animator, anchored HumanoidRootPart, body parts, Gesture Animation)
ReplicatedStorage / RaftPulse (RemoteEvent)
ServerScriptService / RaftServer (Script) | StarterPlayerScripts / RaftClient (LocalScript)
```

Reserve a Terrain box (`x,y,z` multiples of 4 studs, `nx*ny*nz <= 64` 4-stud voxels, Air slot 0 + one solid slot `2..63`). MeshParts need unique `FlokiSerial` IDs, white `SurfaceAppearance` tint with four valid URIs, zero transparency, and bounds `<= 2,048` studs within `+-32,768` studs.

Populate `access.json` ([access.blood](../pkg/cli/studio/access.blood)) from live evidence: `selected`, `mode` (`Edit` with `["Edit"]`, or `Play` with `["Edit","Server","Client"]`), `exclusive`, `can_execute`, `can_edit`, `can_play`, distinct 64-hex `permissions_sha256` and `inspection_sha256`, and `assets` (every distinct `Mesh`/`Image`/`Animation` URI including **both** baseline and replacement animations with `creator_type`, `creator_id`, `moderation: "Approved"`, `allowed: true`, `source_sha256`, `rights_sha256`).

## Staging, safety, and rollback

```sh
floki studio raft access.json base.json rbxassetid://ANIMATION_ID > desired.json
floki studio plan base.json desired.json current.json > journal.json
floki studio review apply access.json journal.json current.json > review.json
floki studio request apply access.json journal.json current.json --approve APPROVAL
floki studio verify applied journal.json applied.json
```

- **Approval binding:** Any edit to the operation, access record, snapshot, or journal invalidates `APPROVAL`. Archive `journal.json` and `access.json` before dispatching; never execute review JSON directly.
- **Merge and conflict rules:** `plan` preserves user-only properties (e.g., `CastShadow`), treats the leased Terrain region as one field, rounds poses to Studio precision, and rejects the whole batch on same-field conflicts. Re-planning against `applied.json` produces zero edits (`request` emits `[]`).
- **Recovery and rollback:** After a lost reply, re-snapshot and run `floki studio status journal.json latest.json`; never clear `FlokiPending` manually. Pass fresh Edit evidence (`recovery.json`) plus original `access.json` to `review rollback` / `request rollback --approve NEW_APPROVAL`, then run `verify restored`. Rollback unwinds confirmed writes in reverse, keeps owner `CastShadow`, and allows revoked/pending status only on the outgoing replacement clip.
- **Scripts and playtests:** Install/reset only slots this task changed, reading back both scripts after each call. Run playtests with two Studio clients, stop back to Edit, reset installed scripts, and verify rollback.

## Compare two independent copies

```sh
floki studio verify-copies copy-a.json copy-b.json
```

`verify-copies` runs strictly on the CPU (`scope: "offline-records"`, `live_verified: false`). Supply two independently approved places under the same creator (distinct `studio_id`/`place_id`, same scope/area and 7 assets) using [`StudioCopyEvidence`](../pkg/cli/studio/acceptance.blood):

| Fields | Embedded decoded record |
| --- | --- |
| `access`, `base`, `idle` | Approved Edit access, baseline snapshot, and both idle scripts. |
| `journal`, `interrupted`, `compensated` | First `plan` (preserving one shared user `CastShadow` edit), authorized partial-write snapshot, and post-compensation snapshot. |
| `applied`, `repeated`, `active` | Applied snapshot, zero-edit repeat snapshot, and both active scripts. |
| `keyboard`, `touch` | Separate 2-player [profile runs](../pkg/cli/studio/profiles.blood): 7-pair `rehearsal`, independent `peer`, `disconnected`, `reconnected`, `console_sha256`, `console_errors: 0`. |
| `stopped`, `recovery`, `restored`, `restored_sources` | Post-stop Edit snapshot, refreshed recovery access, and restored scene/scripts preserving `CastShadow`. |
| `persistence` | `{"local_save_sha256":"","uploads":0,"publications":0,"activations":0}` (optional local backup digest only; other counts `0`). |

The verifier rebuilds Forge inputs, checks `content_sha256`/`assets_sha256`, enforces `repeat_changes == 0` and full `rollback_changes`, and runs [conflict/revocation controls](../pkg/cli/studio/controls.blood). Offline CPU test suite:

```sh
blood --frozen test pkg/cli/studio/acceptance_tests.blood pkg/cli/studio/profiles_tests.blood \
  pkg/cli/studio/controls_tests.blood pkg/cli/studio/recovery_tests.blood --engine native --dev
```
