# Tide Tower packages and Steam delivery checks

For games authored in Blood, see [multi-platform SteamPipe previews](../pkg/cli/README.md#generate-a-steampipe-preview). The standalone `steam vdf` command accepts typed command arguments and writes KeyValues scripts and a text receipt. The package and replay commands below apply to Tide Tower.

Use `floki steam` to prepare a Windows package and exercise the [Tide Tower simulation](tide-tower.md) on the CPU. The CLI treats executables and libraries as data. It runs the game code compiled into Floki, reads and writes local files, and returns JSON. It cannot start a process, load a Steam library, log in, select a branch, upload or publish.

The [standalone CPU player](../pkg/cli/steam_entry.blood) has a separate entry point. Both entry points run the recorded route without a window or graphics device. A headless run always reports `offline: true` and `presents: 0`. Neither entry provides a Steam client. For a separate, interactive Windows build use the [desktop entry and packaging guide](../pkg/desktop/README.md). Its save and presentation receipts have their own format.

## Commands

```text
floki steam prepare PLAYER NOTICES REVISION 2 wasd|arrows NEW_INPUT
floki steam pack PLAN SOURCE NEW_PACKAGE
floki steam verify PACKAGE PIN
floki steam play PACKAGE PIN NEW_RUN
floki steam cycle PACKAGE_A PIN_A PACKAGE_B PIN_B NEW_RUN
floki steam preview GRANT GRANT_PIN RUNTIME PACKAGE PIN NEW_PREVIEW
floki steam review REVIEW REVIEW_PIN RUN
```

Use local paths and fresh private output directories with existing parents. Keep outputs outside the inputs and separate from user saves. Protect the directories from concurrent writes. A failed operation may leave a partial directory. Retain it for diagnosis and use another new directory when retrying.

[Argument validation](../pkg/verify/steam_cli.blood) runs before file access. Exit 2 means invalid usage. Exit 1 means validation, I/O or gameplay failed. On success the CLI returns 0 and prints one JSON value. Keep the approved SHA-256 digest of each index, grant or review outside the files being reviewed. A matching hash proves byte equality. Trust and redistribution rights require independent review.

## Prepare and pack the Windows player

After the [workspace checks](../README.md#development), build the CPU entry on Windows from the same source revision as the CLI. Keep the output and all staging directories outside the source tree. Replace `PLAYER_OUT` with the destination executable path.

```text
blood --frozen --read-only-store build floki_cli.tide_player.main -o PLAYER_OUT
```

1. Supply the reviewed x64 executable, its UTF-8 notice file, the actual 40-digit Git revision, the save schema and a control layout to `prepare`. The only accepted save schema is 2. A schema 1 package or checkpoint is rejected.
2. Review `NEW_INPUT/plan.json` and `NEW_INPUT/source`. The [recipe](../pkg/verify/steam_tide.blood) names the player `tide.exe`, copies `notices.txt` and generates `controls.pack.gz` plus one gzip bundle for each of the quay, mill, span and tower. Each page contains the game library's immutable collider and display templates. The control file expands to exactly `wasd` or `arrows`.
3. Include any separately approved Windows runtime DLLs in the source directory and the plan. Check the player's actual dependencies and notices. Keep symbols, credentials, editor tools, development overrides and Steam libraries out of the offline source.
4. Run `pack` with the plan, source and a fresh destination. Save the returned `offline_sha256` with the approved build record. Pass this digest as `PIN` to `verify` and `play`.

A typical sequence with placeholder values is shown below. Paths are relative to a private working directory. `REVISION` and `PIN` must be replaced with actual values.

```text
floki steam prepare player.exe notices.txt REVISION 2 arrows inputs
floki steam pack inputs/plan.json inputs/source package
floki steam verify package PIN
floki steam play package PIN run
```

The [package format](../pkg/verify/steam_package.blood) also accepts a separately authored plan. It uses a flat inventory with these required JSON fields.

| Field | Contract |
| --- | --- |
| `format` | Integer 1 |
| `revision` | Reviewed source revision, 40 lowercase hexadecimal digits |
| `entry` | One player leaf ending in `.exe`, without a `steam` prefix |
| `save_version` | Integer 2 |
| `files` | From 3 to 4,096 entries sorted strictly by name, including the player, at least one `.pack.gz` and `notices.txt` |
| Each file | `name`, positive `bytes` up to 512 MiB and `sha256` over the exact stored bytes |

Names follow the [verification file policy](../pkg/verify/pack_files.blood). Use 1 to 80 lowercase ASCII letters, digits, dots, underscores or hyphens, beginning with a letter or digit. Paths, device names, repeated dots and trailing dots are invalid. References use lowercase hexadecimal with at least two distinct digits. SHA-256 values have 64 digits. Text metadata and the notice supplied to `prepare` are limited to 1 MiB. Each gzip bundle may expand to at most 32 MiB. The Tide player also caps each compressed game input at 32 MiB.

`pack` checks the exact directory contents, file identity, lengths, digests, x64 PE headers, section bounds, gzip decoding and notice text. It checks the staged copy and writes the canonical `floki-release.json` last. `verify` checks this exact index against the external pin and rechecks every member. Extra, hidden, linked or altered files fail validation. These checks cover container structure. The game validates page identities and the layout when it opens the package. A structurally valid PE may still fail to launch.

## Replay the route and recover the save

`play` runs the [recorded route](../pkg/graph/game_route.blood) and reloads its save in a new game. To exercise the separate CPU binary after independent executable review, use the package as its working directory and supply an output path outside it.

```text
tide.exe --floki-offline PIN ../standalone-run
```

The standalone entry checks the directory against the supplied pin. The host must verify which binary it starts. Only the explicit offline form is accepted.

The CPU player admits all four pages with `TideGame.install_cell`. The `arrows` layout maps W, A, S, D and E to Up, Left, Down, Right and Space. The `wasd` layout preserves the recording. Both retain timestamps, mouse motion, right-click rebinding, controller removal and reconnection. These are replayed events. The desktop entry accepts physical input with an explicit local launch.

The [two local seats](../pkg/graph/game_replica.blood) submit movement and interaction to [one authority](../pkg/graph/game_authority.blood). Both reconcile the resulting cut and must drain their pending inputs. The game must finish at 180 seconds with 10,800 logic ticks, 43,200 physics steps, two respawns and one completion at (3, 0, 80) metres. The player checks the door, rotor, bridge, collapse and beacon. Reopening a [save](../pkg/graph/game_save.blood) replays its tape and verifies the exact schema by re-encoding it.

## Exercise update and rollback

Use two reviewed offline packages. The revisions and game payloads must differ, the entry name must stay the same and both packages must use current save schema 2. A notice-only change or a schema 1 package is insufficient. Run `cycle` with the two package paths, their independently approved pins and a fresh directory.

| Phase | Local copy | Save behavior |
| --- | --- | --- |
| `play` | A | Start from the packaged controls, complete the route and write the current save |
| `reload` | A | Load the current save without rewriting it |
| `update` | B | Load the original and write the current save |
| `updated-reload` | B | Reload the current save without modifying it |
| `rollback` | A | Restore the original installation and reload the original slot |

The [cycle](../pkg/verify/steam_cycle.blood) runs entirely in one process. It stages A under `installed`, writes an independent `baseline.sav` and switches directories on the same volume. It attempts to restore A before reporting any failure during B's game phases. On success `installed` holds A and `candidate` holds B. If a directory switch fails, retain the tree and check its actual release pins before recovery. The two renames do not form a crash-atomic transaction.

Each phase starts with a new game and a new evidence directory. Every phase records `state.bin` and writes `checkpoint.json` last. Only `play` records `input.bin`. Only `play` and `update` write `progress.sav`. The original tape and state must match through all five phases. A new default layout affects new games only. Every phase uses current save schema 2, and a schema 1 release or checkpoint is rejected. No local phase starts the packaged PE, contacts a depot, measures transfer size or counts a presentation.

## Prepare a private VDF preview offline

### Confirm partner access

The Steam client alone cannot establish entitlement to a demo or depot. An authorized partner must complete [Valve onboarding](https://partner.steamgames.com/doc/gettingstarted/onboarding) and confirm access to the relevant products. A [demo](https://partner.steamgames.com/doc/store/application/demos) needs its own App ID associated with the base game, its own configuration and an accessible depot. Confirm that the tester has the correct package, that it contains the demo and depot, and that the Windows launch entry points to the reviewed player.

Valve documents the build account permissions in [Uploading to Steam](https://partner.steamgames.com/doc/sdk/uploading). Review those grants separately from the tester's license. Confirm the [private branch](https://partner.steamgames.com/doc/store/application/branches) is password protected before assigning any build. Keep credentials and branch passwords outside manifests and logs. A local preview writes scripts. Running ContentBuilder in preview mode is a separate step that generates a manifest and logs. Neither establishes that the client installed the intended bytes.

### Prepare the preview

Use `preview` only with independent authorization. It reads a pinned grant, one separately approved x64 redistributable file and the pinned offline package. It performs no SDK discovery or builder invocation. Keep private identifiers, files and generated scripts outside Git and public outputs.

| Grant field | Required value |
| --- | --- |
| `target.authorized`, `target.protected_branch` | Both true after separate operator approval |
| `target.base_app`, `target.demo_app`, `target.depot` | Assigned integer IDs from 1 through 4,294,967,294, with distinct parent and demo IDs |
| `target.branch` | Approved private beta, using the leaf rules and at most 63 bytes. Excludes `none`, `public` and `default` |
| `target.runtime_sha256` | Trusted SHA-256 digest of the supplied runtime |
| `sdk_accepted`, `redistribution_allowed` | Both true after the owner has checked the relevant terms |
| `offline_sha256`, `launch_entry` | The approved offline index digest and exact player leaf |

The operator must verify the association between the demo and its parent, access to the depot, branch protection and the actual Windows launch option. A JSON grant records those decisions and cannot obtain access. The [preview writer](../pkg/verify/steam_pipe.blood) stages the runtime as `steam_api64.dll` under `content` alongside the reviewed files and a new index. Keep the returned `preview_sha256` separate from the offline pin.

`scripts/app.vdf` uses `Preview` set to 1, the demo ID, one depot and relative paths to `content` and `output`. `scripts/depot.vdf` maps every approved file and the index once. It uses no wildcards, recursion, install script or `SetLive`. The CLI reads back both scripts and leaves `output` empty. ContentBuilder acceptance requires a separately approved external check.

## Client lifecycle and review

The [client interface](../pkg/verify/steam_client.blood) has only an in-memory test provider here. A future authorized player host must independently verify its running executable, the approved adjacent runtime, launch context, installed build and callback thread. It must supply `SteamClient` in its own entry point. Neither Floki command line can select this service.

Follow the [Steamworks API lifecycle](https://partner.steamgames.com/doc/sdk/api) in that host. Keep `steam_appid.txt` out of both the installation and working directory. Require successful initialization before reading [the running App ID](https://partner.steamgames.com/doc/api/ISteamUtils#GetAppID) and [the licensed app, build, beta and installed depots](https://partner.steamgames.com/doc/api/ISteamApps). A provider must reject a truncated depot list. Floki checks up to 256 distinct valid depot IDs and rechecks the demo launch context and absence of an override before accepting the session. Pump callbacks on the owner thread every frame and keep dispatching during idle periods. Shut down the API on exit.

`steam_with_client` rejects an invalid target, a development App ID override, missing client, wrong demo, unapproved runtime or failed initialization. A successful initialization is paired with shutdown on every structured return. The subscription, demo, approved build, private beta and mounted depot must match before and after the callback. Call `steam_pump` on the initializing thread for each frame and propagate failures. A caught dispatch failure still invalidates the session. Dispatch count measures calls, not events.

The [private player API](../pkg/verify/steam_player.blood) requires a fresh run root for `play`. For `updated-reload` supply the `update` checkpoint. For every other load supply the original `play` checkpoint. The host returns the game's state, tape, save bytes for write phases, counters and actual successful presentations. A private phase needs positive presentations and at least as many callback pumps. It records `session.json` and the canonical release index after successful teardown. A headless checkpoint cannot satisfy this contract.

`review` is an offline consistency check. It requires the five phase directories above, plus separate operator-reviewed `client.bin` transfer records in `play`, `update` and `rollback`. Keep all binary evidence nonempty and at most 16 MiB per file. Supply a pinned [review JSON](../pkg/verify/steam_review.blood) with `target` as above and three objects named `clean`, `update` and `rollback`.

| Transfer field | Expected evidence |
| --- | --- |
| `from_build` | Zero for clean, A for update, B for rollback |
| `to.build` | Positive build ID up to 2,147,483,647 |
| `to.manifest` | Nonzero unsigned 64-bit manifest ID as a canonical decimal string |
| `to.release_sha256` | Approved private index SHA-256 for this build |
| `downloaded_bytes` | Positive for clean and update. Rollback may use cached bytes |
| `evidence_sha256` | SHA-256 of that phase's distinct `client.bin` |

A and B must differ in build, manifest, release and game payload. Rollback must return to A exactly. The reader verifies both saves by replay, checks session identity and counters, and compares transfer record bytes with the review. It reports counts only. Authentication, the meaning of the operator records and actual downloads remain external.

Reserve `playable_local` for observed standalone gameplay, completion, save and reload on a clean target. Reserve `steam_private_verified` for an independently reviewed, authorized private client install, update and rollback with matching gameplay. Native CPU tests, generated VDF files and simulated client records earn neither status. Public release requires separate owner approval.
