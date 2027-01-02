# Steam offline packages and delivery checks

For games authored in Blood, see [multi-platform SteamPipe previews](../pkg/cli/README.md#generate-a-steampipe-preview) and [`pkg/steam`](../pkg/steam/README.md). The standalone `floki steam vdf` command accepts typed command arguments and writes KeyValues scripts and a text receipt. The offline package commands below assemble, verify, and preview flat Windows release bundles without executing packaged binaries or contacting Steam.

Use `floki steam` to pack, verify, and stage private VDF previews for reviewed Windows packages. The CLI treats executables and libraries as data, reads and writes local files, and returns JSON. It cannot start a process, load a Steam library, log in, select a branch, upload or publish.

For title-independent game update/rollback cycle and 180-second parity verification, see [`pkg/verify/game`](../pkg/verify/README.md#game-benchmarks-and-title-independent-parity).

## Commands

```text
floki steam pack PLAN SOURCE NEW_PACKAGE
floki steam verify PACKAGE PIN
floki steam preview GRANT GRANT_PIN RUNTIME PACKAGE PIN NEW_PREVIEW
floki steam vdf ...
```

Use local paths and fresh private output directories with existing parents. Keep outputs outside the inputs and separate from user saves. Protect the directories from concurrent writes. A failed operation may leave a partial directory. Retain it for diagnosis and use another new directory when retrying.

[Argument validation](../pkg/verify/steam_cli.blood) runs before file access. Exit 2 means invalid usage. Exit 1 means validation or I/O failed. On success the CLI returns 0 and prints one JSON value. Keep the approved SHA-256 digest of each index or grant outside the files being reviewed. A matching hash proves byte equality. Trust and redistribution rights require independent review.

## Pack and verify a Windows release

1. Author a canonical release plan (`plan.json`) naming the reviewed x64 executable, UTF-8 `notices.txt`, `.pack.gz` bundles, and any separately approved Windows runtime DLLs. Keep symbols, credentials, editor tools, development overrides and Steam libraries out of the offline source.
2. Run `floki steam pack plan.json source package` with a fresh destination. Save the returned `offline_sha256` with the approved build record. Pass this digest as `PIN` to `floki steam verify package PIN`.

The [package format](../pkg/verify/steam_package.blood) uses a flat inventory with these required JSON fields.

| Field | Contract |
| --- | --- |
| `format` | Integer 1 |
| `revision` | Reviewed source revision, 40 lowercase hexadecimal digits |
| `entry` | One player leaf ending in `.exe`, without a `steam` prefix |
| `save_version` | Integer 2 |
| `files` | From 3 to 4,096 entries sorted strictly by name, including the player, at least one `.pack.gz` and `notices.txt` |
| Each file | `name`, positive `bytes` up to 512 MiB and `sha256` over the exact stored bytes |

Names follow the [verification file policy](../pkg/verify/pack_files.blood). Use 1 to 80 lowercase ASCII letters, digits, dots, underscores or hyphens, beginning with a letter or digit. Paths, device names, repeated dots and trailing dots are invalid. References use lowercase hexadecimal with at least two distinct digits. SHA-256 values have 64 digits. Each gzip bundle may expand to at most 32 MiB.

`pack` checks the exact directory contents, file identity, lengths, digests, x64 PE headers, section bounds, gzip decoding and notice text. It checks the staged copy and writes the canonical `floki-release.json` last. `verify` checks this exact index against the external pin and rechecks every member. Extra, hidden, linked or altered files fail validation. A structurally valid PE may still fail to launch.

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

## Client lifecycle contract

The [client interface](../pkg/verify/steam_client.blood) defines the `SteamClient` service and `steam_with_client` lifecycle guard used by [`pkg/steam`](../pkg/steam/README.md). Neither Floki CLI entry supplies a live Steam client provider.

Follow the [Steamworks API lifecycle](https://partner.steamgames.com/doc/sdk/api) in any authorized player host. Keep `steam_appid.txt` out of both the installation and working directory. Require successful initialization before reading [the running App ID](https://partner.steamgames.com/doc/api/ISteamUtils#GetAppID) and [the licensed app, build, beta and installed depots](https://partner.steamgames.com/doc/api/ISteamApps). A provider must reject a truncated depot list. Floki checks up to 256 distinct valid depot IDs and rechecks the demo launch context and absence of an override before accepting the session. Pump callbacks on the owner thread every frame and keep dispatching during idle periods. Shut down the API on exit.

`steam_with_client` rejects an invalid target, a development App ID override, missing client, wrong demo, unapproved runtime or failed initialization. A successful initialization is paired with shutdown on every structured return. The subscription, demo, approved build, private beta and mounted depot must match before and after the callback. Call `steam_pump` on the initializing thread for each frame and propagate failures. A caught dispatch failure still invalidates the session. Dispatch count measures calls, not events.

Native CPU tests, generated VDF files and simulated client records do not establish live Steam licenses or public release authorization. Public release requires separate owner approval.
