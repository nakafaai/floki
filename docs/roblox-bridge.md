# Roblox asset forge and Studio bridge

The forge turns a closed mesh and a baked surface into GLB and PNG files. The bridge prepares individual [Studio MCP](https://create.roblox.com/docs/studio/mcp) requests for a trusted host. Every command runs offline. It has no Studio connection, upload, network, save, publish or permission escalation path.

A tool request is a proposed operation. A local receipt describes the supplied bytes or observations. Only an authorized operator in Studio can establish import fidelity, permissions, playback, replication and recovery. Stop at the asset bundle when a session, right or isolated place is missing.

For one copy, start with [access evidence](#record-access-and-read-the-copy), then [stage and recover](#stage-review-and-recover). For a paired rehearsal, read [the evidence checklist](#compare-two-independent-copies) before collecting anything. The [command router](../pkg/cli/studio_bridge.blood) accepts the same UTF-8 data as the public Blood functions. The asset and bridge records reject unknown fields. Keep the tool wrapper and private operator notes separate from each record.

Use a private working directory with trusted parents. Inputs must be regular files with one link, at most 64 MiB per JSON record. The exporter rejects a linked destination directory or file and checks the length and identity of each file when reading it back. Keep the directory free of concurrent writers.

## Produce a calibration bundle

Run these commands in a new private working directory. Examples use the CLI name without a platform suffix and UTF-8 redirection. Keep records private, especially script source, permissions and snapshots. Use a fresh name for each capture.

```sh
floki forge example beam > beam.json
floki forge export beam.json beam-out
floki forge example swatches > swatches.json
floki forge export swatches.json swatches-out
floki forge example gesture > gesture.json
floki forge export gesture.json gesture-out
floki forge example stride > stride.json
floki forge export stride.json stride-out
```

Each example prints a complete `ForgeRequest`. Edit the input or construct it with `floki_interop` in Blood. Each export writes `ColorMap.png`, `NormalMap.png`, `RoughnessMap.png`, `MetalnessMap.png`, a GLB per partition and `manifest.json`. The manifest contains the canonical input SHA-256, file sizes and hashes, bounds in studs, pivot offsets, collisions, and any bindings and markers. The writer creates files exclusively, reads them back and writes the manifest last. An identical export verifies the existing directory. Changed bytes, extra files and interrupted outputs require inspection and a fresh destination.

The [Forge writer](../pkg/interop/forge/glb.blood) uses glTF `extras` for part metadata and animation markers. Keep the manifest alongside the GLB if an importer drops that data. Floki's general [mesh reader](../pkg/interop/glb/mesh.blood) and [animation reader](../pkg/interop/glb/reader.blood) use a closed profile that rejects these fields. Use `forge import-check` for the Studio calibration comparison.

The swatches produce two closed spheres with matching color and normal data. Assign the same four maps to both. The left sphere samples roughness 16 and metalness 255. The right samples roughness 240 and metalness 0. Inspect the response under the same moving light. Each sphere is two studs across.

### Geometry and time

- Use metres, Y up, right-handed axes and forward along negative Z. GLB vertices are relative to the pivot. Static nodes carry its translation. The Studio profile uses [0.28 metres per stud](https://create.roblox.com/docs/physics/units). Convert once in the [Importer](https://create.roblox.com/docs/studio/importer). Disable unwanted resizing. The calibration beam is 2.8 × 0.28 × 0.56 m and should measure 10 × 1 × 2 studs.
- Supply indexed triangles with outward winding, unit normals, nonzero UV area and closed connected shells. The [mesh validator](../pkg/interop/forge/mesh.blood) matches edges at exported float precision and requires a single fan around each welded vertex. UV seams must agree on packed skin weights. Two pieces touching at just one vertex need separate shells. Use an ASCII letter followed by letters, digits, underscores or hyphens for identifiers, up to 64 characters. `forge_geometry` adapts an ABI 1 slab or prop proxy. It uses the geometry's Y-X-Z rotation and requires baked maps separately.
- `triangle_budget` is between 4 and 20,000. Static shells are packed in input order without slicing triangles. A shell over budget or a split skin fails. This profile does not decimate, repair self-intersections, build arbitrary collision hulls or certify avatar limits. See the [mesh specifications](https://create.roblox.com/docs/art/modeling/specifications) and [glTF 2.0 specification](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html).
- Choose `Box`, `Hull`, `Default` or `PreciseConvexDecomposition`. Configure [CollisionFidelity](https://create.roblox.com/docs/reference/engine/classes/TriangleMeshPart#CollisionFidelity) during import. The bridge checks it and can stage `CanCollide`. Test contacts, ray hits and walkable seams on the target device.
- A pose is the 12 values from [CFrame.GetComponents](https://create.roblox.com/docs/reference/engine/datatypes/CFrame#GetComponents), with translation in studs and a row-major rotation. `forge_cframe` takes metres and a unit quaternion. Import checks compare size, source mesh size, pivot and placement with bounds of 0.01 stud and 0.1 degree. A reflected matrix, shear or nonfinite value fails.
- Time keys and markers use integer nanoseconds from clip start. `forge_seconds` splits whole seconds from the remainder. `forge_bvh` converts local, metre-based BVH frames without accumulating a rounded interval. The GLB contains absolute single-precision seconds and requires strictly increasing times after conversion.

### Surface and animation

Inputs are equally sized RGBA8 rows from the top left, up to 4096 × 4096. Color is straight sRGB. Normal and ORM are opaque linear data. Set `normal_y_down` only for a normal map that needs a green-channel flip. ORM red is ambient occlusion, green is roughness and blue is metalness. AO has no output slot here. Its hash and nonwhite pixel count are in the report. The output maps use their own files. Assign them to the matching [SurfaceAppearance](https://create.roblox.com/docs/reference/engine/classes/SurfaceAppearance) properties and select `Overlay` or `Transparency`. The GLB's named material is a placeholder for this manual binding. Verify normal direction, alpha, color and the shiny and rough swatches under target lighting.

The gesture sample is an original 16-joint skinned reference and a one-second wave. Joint zero is an unweighted root. Use a frozen rest orientation and unit scale, a zero pivot for a skin, parent-first offsets in metres, local rotations and optional root motion. Each vertex needs one to four distinct positive non-root influences. The normalized unsigned 16-bit weights sum to 65,535. The R15 profile checks the complete parent chain and records attachment and historical Motor6D names. Use this sample for retargeting. Catalog avatars need separate validation.

Transfer the clip to the authorized R15 sandbox rig. GLB marker extras and the manifest are data. Add or verify `WavePeak` at 0.5 seconds in the animation editor. Verify the rest pose, wrist, extreme poses, root motion and any foot markers or loop seams in Studio. The server uses an existing [Animator](https://create.roblox.com/docs/reference/engine/classes/Animator) and [marker signal](https://create.roblox.com/docs/reference/engine/classes/AnimationTrack#GetMarkerReachedSignal). Record the Animation ID and the authorized creator. See [rigging](https://create.roblox.com/docs/art/modeling/rigging) and [animation playback](https://create.roblox.com/docs/animation/using).

The stride is a separate 0.8-second calibration cycle at 60 Hz. Its translated closing key advances 0.96 m along negative Z. The two foot contacts are `LeftPlant` at 0 and `RightPlant` at 0.4 seconds. The solver holds the stance foot at a fixed world point. Extract root motion for an in-place loop or accumulate the displacement between cycles. Check the retargeted contact and seam on the actual rig.

## Select a sandbox

The CLI emits a JSON array of `tools/call` parameters. Pass the `name` and `arguments` to an existing trusted MCP host, one request at a time. Stop on any error, unexpected shape, ambiguous match or truncated response. Keep raw responses locally. The CLI does not implement a transport or silently convert a service response into authorization.

1. Run `floki studio discover` and use the proposed `list_roblox_studios` call first. If empty, stop. Obtain explicit owner approval for one connected, private **test copy** with a nonzero place and universe ID. Require edit access, no concurrent writers or active playtest, an exclusive root and terrain region, a known baseline and recovery copy. Do not select a production place or an unsaved file with zero IDs.
2. Run `floki studio template > target.json`. The template is intentionally invalid. Fill in the exact `studio_id`, `place_id`, `universe_id`, `creator_type` (`User` or `Group`), `creator_id`, scope name and reserved `area`. IDs must be positive exact integers up to 2^53 - 1. Confirm the session identity every time it changes.
3. Run `floki studio session target.json`. Review `list_roblox_skills`, load applicable guides with `get_roblox_skill` and consult `get_best_practices`. Check `get_studio_state` and `get_permissions` for that universe. Use the current import, streaming and permissions guides when available. Resolve any target API differences before using generated payloads.
4. Obtain or import assets separately. Check ownership, licensing, experience access, moderation and completion of asynchronous jobs. Record source file hashes and IDs. On a lost import response, reconcile the original job and asset inventory before retrying. Do not upload again on a timeout. `insert_asset` takes an existing asset ID. See [asset operations](https://create.roblox.com/docs/cloud/open-cloud/usage-assets).
5. Inspect the prepared copy using `floki studio inspect target.json`. Review the tree, unique IDs, serials, properties and complete script sources. Strip only MCP line-number decoration from `script_read`. Preserve whitespace and final newlines. Refuse duplicates or foreign descendants. Store original sources as `{"server":"…","client":"…"}` with JSON-escaped strings. Verify file contents independently if the host normalizes whitespace.

### Required layout

Replace `Raft` with the target scope. All names are case-sensitive. The bridge creates no instances or scripts.

```text
Workspace
  Raft (Model)
    Chunk1 (Model, Atomic)   M01 M02 M03 M04
    Chunk2 (Model, Atomic)   M05 M06 M07 M08
    Chunk3 (Model, Atomic)   M09 M10 M11 M12
    Rig (Model)
      Humanoid (R15) / Animator
      HumanoidRootPart (anchored Part)
      RightLowerArm, RightHand and the rest of the bound R15 body
      Gesture (Animation)
ReplicatedStorage / RaftPulse (RemoteEvent)
ServerScriptService / RaftServer (Script)
StarterPlayer / StarterPlayerScripts / RaftClient (LocalScript)
```

- Enable streaming. Give the root exactly these four children and the attributes `FlokiSandbox` (boolean true), `FlokiArea` (the string printed by `floki studio area target.json` without JSON quotes), `FlokiRevision` (a unique baseline digest of 64 lowercase hex characters) and `FlokiPending` (empty string).
- Each chunk contains exactly four anchored, queryable, unlocked, unjoined MeshParts. Give each a unique, stable `FlokiSerial` identifier. Use one child `Surface` of class `SurfaceAppearance` with white tint and four valid asset URIs. Use zero part transparency and empty `MaterialVariant` and `TextureID`. The profile does not assign restricted mesh, collision fidelity or map properties. A permission error while reading any required property blocks the run.
- Keep each part and native mesh dimension positive and at most 2,048 studs. Frame coordinates must stay within ±32,768 studs. The supported base materials are Wood, WoodPlanks, Slate, Rock, Concrete, Metal, Plastic, SmoothPlastic, Glass, Sand, Granite, Brick and CorrodedMetal. Each R15 body part must be a direct child of the rig and match the corresponding Humanoid body-part type.
- Reserve a small [Terrain](https://create.roblox.com/docs/reference/engine/classes/Terrain) box. `x,y,z` are integer studs divisible by four. `nx,ny,nz` count four-stud voxels, at most 64 total. Use Air slot 0 and one configured solid slot 2 through 63 with no variant. The target material may be Grass, Rock, Sand, Ground, Slate, Snow, Mud or Concrete. Never change global slots as part of this transaction. Snapshot indexing is X then Y then Z, with Z fastest. All three channels, slot color and region coordinates are checked.
- Prepare the two script slots with the exact inactive texts from `floki studio sources target.json idle`. The active texts come from `floki studio sources target.json active`. Record both. The client uses the E key or a touch action. Playtest code checks Studio and the selected place. The server chooses the animation and rejects malformed, repeated, too frequent, dead or distant input.

## Record access and read the copy

Create a denied-by-default form with `floki studio access target.json > access.json`. Fill it from current evidence. These are **operator records**, separate from the MCP schemas. Match each required action to the permission keys returned by the connected Studio build. If the keys, owner, session or grant are unclear, stop. A digest identifies a file. It cannot grant a permission, authenticate a claim or prove freshness.

| Field | Required evidence |
| --- | --- |
| `selected` | Exact target, including the reserved area and current Studio session ID |
| `mode` and `datamodels` | `Edit` with `["Edit"]` for changes. For play probes use `Play` and confirm `Edit`, `Server` and `Client` are available |
| `exclusive` | Owner authorizes this isolated copy, root, script slots and Terrain box, with no other writers |
| `can_execute` | Permission to run the reviewed `execute_luau` payload and read every referenced property |
| `can_edit` | Approval for the specific Edit writes, including `multi_edit` when changing existing scripts |
| `can_play` | Permission to start, exercise and stop this test |
| `permissions_sha256` | SHA-256 of the current private permission evidence |
| `inspection_sha256` | SHA-256 of the matching identity, inspection and source evidence |
| `assets` | One record per distinct mesh, image and animation URI. Include **both** animation IDs so rollback remains possible |

Each [asset record](../pkg/cli/studio_bridge_access.blood) contains `uri` (`rbxassetid://` plus a canonical positive decimal ID), `kind` (`Mesh`, `Image` or `Animation`), `creator_type`, `creator_id`, `moderation`, `allowed`, `source_sha256` and `rights_sha256`. For forward operations require the selected place owner as creator, `Approved` moderation and `allowed: true` for this experience.

Match the source hash to the GLB or PNG. Hash the separate record of creator authorization and license terms for `rights_sha256`. Keep this identity stable across the two copies. For the animation use the source gesture GLB and retain the retargeting and marker edits in the private import record. Include current experience grants and moderation decisions in the permission evidence. Keep inspection and permission evidence distinct. Use 64 lowercase hexadecimal digits per SHA-256. A repeated single digit is an invalid placeholder.

```sh
floki studio snapshot access.json > snapshot-requests.json
```

After approving the read, pass the one proposed Edit request to the host. Extract the returned JSON **string value**, decode it once and save the object as `base.json`. Keep the tool wrapper separately. Do the same for fresh reads named `current.json`, `applied.json` and `restored.json`. A request file itself is never a snapshot. The selected ID comes from the host. The generated code checks the place, universe, creator, Edit mode, sandbox and region in Studio.

## Stage, review and recover

```sh
floki forge import-check beam.json 0 access.json base.json M01
floki studio raft access.json base.json rbxassetid://ANIMATION_ID > desired.json
floki studio plan base.json desired.json current.json > journal.json
floki studio review apply access.json journal.json current.json > review.json
floki studio request apply access.json journal.json current.json --approve APPROVAL
```

Replace `ANIMATION_ID` with the approved decimal ID. Replace `APPROVAL` with the exact `approval` from the review **after** confirming the operation, source, evidence, target and changes. Review and request are separate offline steps. Changing the operation, evidence or proposed payload invalidates the approval. No host should execute the review object.

- `import-check` takes a zero-based GLB partition index and the stable sandbox ID. Check the first unplaced beam in the export frame. The command rebuilds the files and compares geometry, collision, alpha and each channel's source receipt. A mismatch calls for correcting the import profile. It never silently rescales a part.
- `raft` is optional. It lays out three rows of four calibrated beams around the reserved box, fills the bottom layer with the configured terrain material and any upper layers with water, and points `Gesture` at the approved clip. Position the anchored R15 rig at the deck before the baseline capture. The default area places the top of the deck at Y = 1 stud. For a custom edit, copy the base and change only part `pose`, `material`, `collidable`, the animation URI or the leased cell vector. Keep the original revision.
- `plan` sorts by stable ID, validates serials and performs a three-way merge. User-only changes, including `cast_shadow`, survive. Two different edits to the same field reject the entire batch. The terrain block is one field. Existing fractional occupancies survive unchanged, while newly authored solid and liquid values must be 0 or 1. New poses are rounded to Studio precision before approval. A revision mismatch, ambiguous identity or unexpected in-progress token blocks application.
- Archive the journal and approved access record **before** handing over a request. The generated code rechecks the full preimage just before writing, marks the transaction pending, writes only the approved fields, checks the result, advances the revision and clears the token. Keep the copy exclusive. Even a single request can be interrupted and require compensation.
- Capture independently after each change. Run the following checks and keep the first journal. The repeated plan must have no changes. Its approved request is `[]` and performs no upload.

```sh
floki studio verify applied journal.json applied.json
floki studio plan base.json desired.json applied.json > repeated-plan.json
floki studio status journal.json applied.json
```

For the conflict control, use copies of `applied.json`. In the desired copy change the material of M01, move M02 and change M03 to another material. In the fresh copy give M03 a third material. Planning must fail before producing any write. Resolve the third change explicitly and replan against a new read. Unwind multiple accepted journals in reverse order.

On a lost reply, capture again and run `studio status` against the original journal. The outcomes are original, applied, or an interrupted ordered prefix with the exact pending token. A retry of an already applied operation emits no writes. For an interrupted prefix, compensate first. A foreign token, non-prefix result, partial terrain write, changed identity or drift in another managed field requires manual reconciliation. Never clear a token, discard a journal or reset a shared place just to force a retry.

```sh
floki studio review rollback recovery.json journal.json latest.json access.json
floki studio request rollback recovery.json journal.json latest.json access.json --approve APPROVAL
floki studio verify restored journal.json restored.json
```

Use fresh Edit evidence in `recovery.json` and the original approved record in `access.json`. The inspection digest must change. Only the outgoing replacement animation may lose its experience grant or become `Pending`, `Rejected` or `Revoked`. Record that change under a fresh permission digest. Keep all asset identities, source and rights hashes intact. Every asset in the restored scene must still be approved. A missing grant for Edit, execution or a retained asset blocks automatic rollback. Stop and ask the place owner to resolve the missing access.

Use a new rollback approval. The pending token identifies the journal and cannot approve a request. Recovery restores only confirmed writes in reverse order. Verify the initial revision, empty token, chunk and terrain digests, source files and preserved owner property. If a later owner edit changes an audited property, inspect it separately. The bridge never writes `CastShadow`. Place rollback cannot undo a prior upload.

## Script slots and playtest evidence

Script changes have a separate journal boundary. For each of `install-server` and `install-client`, compare both complete scripts against the generated inactive or active versions. Read both again after **each** response. Run `reset-client` then `reset-server` for the slots this task actually changed. Do not reset pre-existing active sources.

```sh
floki studio review install-server access.json observed-sources.json
floki studio request install-server access.json observed-sources.json --approve APPROVAL
```

Each request targets one file with one `multi_edit` replacement and no creation class. A matching destination yields an empty request. A foreign source in either slot blocks both. The MCP operation matches text, so an exclusive copy and a fresh exact source comparison are essential. Recheck the complete files after recovery. Keep the original inactive texts as the source backup.

The remaining commands require an explicitly approved Studio playtest. Use `review` first and `request` with the same arguments and `--approve APPROVAL` only for that review. The examples below show the review step.

```sh
floki studio review start access.json journal.json applied.json active-sources.json
floki studio probes playing.json
floki studio review invalid playing.json journal.json 1
floki studio review wave playing.json journal.json 1
floki studio review stop playing.json
floki studio verify-play journal.json applied.json observations.json
```

1. Start only after verifying Edit and reading back both active scripts. Refresh `get_studio_state`. Fill `playing.json` from fresh evidence. The exposed `start_stop_play` request has one boolean `is_start` and no player-count field. Use the approved Studio multi-client test controls for two players. A solo run cannot satisfy this check.
2. `probes` emits separate Server and Client reads and `get_console_output`. Save each decoded pair as `{"server":...,"client":...}`. Capture one controlled client throughout a sequence, alongside the server. Keep console output separately. Wait for replication to settle before recording. Verify the second client independently. Each visible beam gets an isolated [raycast](https://create.roblox.com/docs/reference/engine/classes/WorldRoot#Raycast) from one stud above its local top face. A collidable Box must hit at 1 ± 0.01 studs. A hidden or noncollidable part must report a miss (`-1`). The automated rehearsal accepts Box collisions only. Other shapes need their own reference tests.
3. Save seven pairs under `initial`, `invalid`, `wave`, `repeated`, `distant`, `returned` and `respawned` in one JSON object. Start fresh with two players and zero counters. The malformed input sends an unknown verb, a negative sequence and an extra argument. Expect three attempts and no accepted gestures. Move a living player within 18 studs of M01 and send sequence 1 once. Expect four attempts, one wave, a marker at 0.5 ± 0.1 seconds and a change of more than 0.01 stud or 0.1 degree in the hand relative to the rig root. Wait at least 1.25 seconds after the wave observation before repeating sequence 1. Expect five attempts and only one accepted gesture, marker and client event. Keep those counts through respawn.
4. Move far enough to unload at least one complete chunk on the client. A missing chunk is allowed only in `distant`. The server must retain every serial. Return, then respawn and return again. The rig, clip, all 12 serials and marker evidence must agree. Check late join, teleport, touch input, lighting, material seams and console diagnostics separately. A multiplayer receipt checks supplied data only. It cannot certify who collected it or why an object disappeared.
5. Stop the owned test, confirm Edit and take another independent snapshot. Reset only installed script slots, compensate the journal and compare everything with the original. Test reload on a separately authorized copy. Client and Server changes disappear at stop. Edit changes can survive it.

No tool here invokes `save_place`, publishing, activation or a plugin undo recording. If an authorized companion plugin is used, test [ChangeHistoryService](https://create.roblox.com/docs/reference/engine/classes/ChangeHistoryService) separately. Keep manual backups and operator approval for persistence, platform permissions and release.

## Compare two independent copies

```sh
floki studio verify-copies copy-a.json copy-b.json
```

This command checks two sets of recorded observations on the CPU. A successful result carries `scope` set to `offline-records` and `live_verified` set to `false`. It cannot authenticate the records, verify physical devices, authorize persistence or establish a live Studio pass.

Use two independently approved sandbox places under the same creator. Each needs its own `studio_id`, `place_id`, inspection evidence, journal, recovery record and two fresh play sessions. Use the same scope, area, beam, four maps, original clip, replacement gesture and owner edit. Each access catalog has exactly seven distinct assets. Per-copy serials may differ. The verifier checks each serial within its copy before comparing logical slots across copies.

### Collect a record for each place

Use the fields of [`StudioCopyEvidence`](../pkg/cli/studio_bridge_acceptance.blood) as JSON object keys. Embed decoded records, without file paths or tool envelopes. Keep raw private logs separately. The [CPU fixture](../pkg/cli/studio_bridge_acceptance_tests.blood) constructs synthetic observations for testing this format.

| Fields | Evidence to embed |
| --- | --- |
| `access`, `base`, `idle` | Original approved Edit access, validated snapshot and both reserved inactive script sources |
| `journal` | First `plan` result. After `base` and before the fresh read, change exactly one user-owned `CastShadow` value in the same slot on both copies. Plan the calibrated `raft` with an actual change to the clip and terrain |
| `interrupted`, `compensated` | Ordered partial write with the original revision, correct pending token and at least one but fewer than all changes, followed by a read after reversing just that prefix |
| `applied`, `repeated` | Independent Edit snapshots after retrying the original journal and after checking the identical proposal again. A repeated plan contains no edits. Store the snapshot in `repeated` |
| `active` | Both complete generated scripts read back in Edit |
| `keyboard`, `touch` | Separate [profile runs](../pkg/cli/studio_bridge_profiles.blood) against this applied revision |
| `stopped`, `recovery` | Fresh Edit snapshot after both play sessions stop and refreshed Edit rights for recovery |
| `restored`, `restored_sources` | Final scene and both inactive scripts after undo. Preserve the user's shadow edit |
| `persistence` | Operator audit of the optional local backup, uploads, publications and activations |

Use an authorized failure fixture for the interrupted case. A lost response alone says nothing about which writes completed. If the read shows a fully applied scene, use the normal repeat check. If there is no partial-write record, the paired failure exercise remains incomplete. Never interrupt a shared session or fabricate an observed prefix.

### Record the keyboard and touch runs

For each run, capture exactly two players. Keep the primary player's viewport and input capabilities stable. The keyboard profile requires keyboard input with touch disabled. The touch profile requires touch input. These describe reported capabilities, including emulation. Record the actual platform and physical input checks separately. Keep player identifiers and console logs private.

1. Put the seven-pair object from `verify-play` under `rehearsal`. Collect server and client samples in increasing `captured_at` order. Start near the raft. Only `distant` may exceed 18 studs from the calibrated M01 position. That observation must unload at least one complete client chunk. Every chunk must return before `returned`. Respawn changes `spawn_id` while keeping `connection_id`.
2. Between `repeated` and `distant`, capture the second client's view under `peer`. Require its own player, connection and character, a complete raft and a matching marker. Capture each client's data from its own authorized context. A single client reading the same view twice cannot satisfy the check.
3. After `respawned`, disconnect the first player. Record just the Server view under `disconnected` while one player remains. Rejoin with the first player, return near the raft and record the Server and Client pair under `reconnected`. Require the same server run, a new connection and character, all serials, the original marker and matching collision observations. The new client's `seen` is zero because the old event predates the connection. Its `device.displayed` is one because the client restored the count from replicated state.
4. Include `console_sha256` for the retained log and `console_errors` for the inspected error count. Any error blocks the check. Stop the playtest and confirm Edit before opening another run.

The verifier regenerates the canonical Forge sources, stages the proposal again, compares the readbacks, checks the retry and verifies the final rollback. The two `content_sha256` values cover matching logical slots, region, rig and owner property. The `assets_sha256` values cover the sorted approved inventories. Each `applied` and `restored` receipt retains its own target-specific state digest. Expect `repeat_changes` of zero and `rollback_changes` equal to the original change count.

The [local controls](../pkg/cli/studio_bridge_controls.blood) work on copies of the input. A conflict at M03 must reject the entire batch. Retaining the owner's M03 edit must leave only a material change to M01 and a move of M02. Inspect `conflict_control` for the blocked field and resolved edits. Loss of the replacement clip's grant and pending moderation must each block forward use while permitting removal. The controls do not change real permissions. The `retired_clip` field reports the actual supplied recovery record.

### Keep local saves and publication separate

Use this record when no persistence action was taken.

```json
{"local_save_sha256":"","uploads":0,"publications":0,"activations":0}
```

For a separately authorized local backup, record its digest in `local_save_sha256`. The other three counts must remain zero. The result reports the supplied audit for each place. The command never opens the backup, proposes a save or issues a release decision.

For a focused CPU check from the workspace root, run `blood --frozen test pkg/cli/studio_bridge_acceptance_tests.blood pkg/cli/studio_bridge_profiles_tests.blood pkg/cli/studio_bridge_controls_tests.blood pkg/cli/studio_bridge_recovery_tests.blood --engine native --dev`. The tests use generated records and an in-memory filesystem.
