# Floki Steamworks Flat C API (`floki_steam`)

`floki_steam` is a Layer 5 host package from [ADR 0002](../../docs/adr/0002-unified-game-cinema-companion.md) implementing Valve Steamworks SDK 1.65 (`steam_api_flat.h` plus the exported launch and manual-dispatch entry points from `steam_api.h` and `steam_api_internal.h`) in 100% Pure Blood `0.0.30` with zero C/C++ wrapper files, strictly minimal host capabilities (`[.Fs, .Stdio, .Env]`), and reviewed `@indirect` dynamic symbol invocation.

## Dynamic Runtime Loader and ABI Surface

- `flat_abi.blood`: Declares the exact 1,024-byte `@repr(C)` `SteamErrMsg`, `SteamCallbackMsg` (`CallbackMsg_t`: 24 bytes, align 8 on Windows pack(8), field-compatible with the 20-byte POSIX pack(4) record at offsets 0, 4, 8, 16), `SteamInitResult` (`0 = Ok`, `1 = FailedGeneric`, `2 = NoSteamClient`, `3 = VersionMismatch`), and all 30 Steamworks 1.65 exports resolved at runtime: 24 flat ABI symbols (including `SteamAPI_InitFlat`, `SteamAPI_RunCallbacks`, `SteamAPI_Shutdown`, `SteamAPI_IsSteamRunning`, `SteamAPI_SteamApps_v009`, `SteamAPI_SteamRemoteStorage_v016`, `SteamAPI_SteamUserStats_v013`, `SteamAPI_SteamFriends_v018`) plus `SteamAPI_RestartAppIfNecessary`, `SteamAPI_GetHSteamPipe`, `SteamAPI_ManualDispatch_Init`, `SteamAPI_ManualDispatch_RunFrame`, `SteamAPI_ManualDispatch_GetNextCallback`, and `SteamAPI_ManualDispatch_FreeLastCallback`. Also declares exact `ISteamFriends::SetRichPresence` byte limits (64-byte key, 256-byte value including NUL), live `SteamThreadIdentity` querying, and slice-length boundary validation before every `@indirect` FFI call.
- `loader.blood`: Requires canonical absolute paths (rejecting bare filenames and relative paths before reading or loading), verifies the redistributable library SHA-256 and file identity before and after loading `steam_api64.dll` (`LoadLibraryExW` with `LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32` on Windows), `libsteam_api.dylib` (`dlopen` on macOS), or `libsteam_api.so` (`dlopen` on Linux) into a `linear struct SteamLoadedLibrary`, and resolves all 30 SDK 1.65 symbols (stale names such as `SteamAPI_SteamApps_v008` and `SteamAPI_SteamFriends_v017` fail closed as missing exports).
- `client_provider.blood`: Provides `restart_app_if_necessary(app_id: u32) -> bool` (true means Steam is relaunching the process and the caller must exit), `SteamFlatSession` (live thread-affinity checks on all session calls including `shutdown()`, Cloud Storage read/write/exists/size, Achievements set/clear/get/store, Rich Presence with Valve UTF-8 byte bounds, Overlay dialogs, and manual callback dispatch via `manual_dispatch_init`, `manual_dispatch_run_frame`, `manual_dispatch_get_next_callback`, `manual_dispatch_free_last_callback`, and `manual_dispatch_pump` returning safe opaque `SteamCallbackRecord` values), and `SteamFlatClient`, a direct `floki_verify.SteamClient` layer compatible with `floki_verify.steam_with_client` and `linear struct SteamPump`.
- Offline limits: every test uses deterministic in-memory or recording mocks and never loads a real Valve redistributable or contacts Steam. Callback payload bytes remain opaque (`SteamCallbackRecord` exposes only user, callback id, and byte count), and `SteamAPI_ManualDispatch_GetAPICallResult` plus callback registration APIs stay outside the 30-symbol surface.

## Multi-OS SteamPipe `.vdf` Generator

Use [`generate_steampipe_vdfs(spec)`](steampipe.blood) with a typed `AppBuildSpec` to produce a `SteamPipeManifest` in memory. It contains an `app_build_<appid>.vdf` and one `depot_build_<depotid>.vdf` per selected target. The supported targets are Windows x64, macOS arm64 and Linux/Steam Deck x64. A depot inherits the app's `ContentRoot` unless it specifies its own.

The generator defaults to [SteamPipe preview mode](https://partner.steamgames.com/doc/sdk/uploading). Disabling preview requires `live_upload_authorized`. Preview mode forbids `SetLive`, and the generator always rejects the branch names `public`, `default` and `none`. File mappings reject traversal, wildcards, quotes, braces, backslashes, `steam_appid.txt`, `.pdb` symbols, cross-OS Steamworks runtime libraries (`steam_api64.dll` / `libsteam_api.so` / `libsteam_api.dylib`), and case-insensitive destination collisions on Windows and macOS APFS. Generation runs offline and never invokes SteamCMD.

Use [`verify_steampipe_stage(spec, depot_id, stage_dir)`](accounting.blood) and `steampipe_stage_report` to perform offline disk-backed byte accounting and streaming SHA-256 verification across all non-excluded explicit mappings for one staged depot. Before hashing, it evaluates Valve SteamPipe `FileExclusion` globs (`*` and `?`, ASCII case-insensitive basename, path-segment, and `ContentRoot`-relative path matching via `steampipe_exclusion_matches` / `steampipe_file_excluded`); excluded mappings are omitted from `files`, `total_bytes`, `pins_verified`, `entries`, and `stage_sha256`, and counted in `excluded_files`. Included regular files are hashed incrementally in 64 KiB chunks (`STEAMPIPE_STREAM_CHUNK_BYTES`, no single-file buffer cap) via no-follow opens with `nlink == 1`, file-identity, and concurrent-growth checks. The report records `excluded_files`, `streaming_chunk_bytes`, `payload_bytes_verified_on_disk=true`, and `uploaded=false`, noting that live SteamPipe upload and private branch install wait solely on owner Steam App ID and credentials.

Use `write_steampipe_vdfs(spec, out_dir)` to stage the scripts in a new directory. It creates each file exclusively, reads it back without following a file link and checks its contents and SHA-256. It writes and verifies `steampipe.receipt` last. On failure, inspect any partial output and retry with a fresh directory.

### Reading the receipt

`steampipe_receipt(manifest)` returns the exact text stored in `steampipe.receipt`. Each line ends in LF, including the final line. Fields are separated by a single space. Fields ending in `_hex` encode UTF-8 bytes as lowercase hexadecimal, so the depot root `.` appears as `2e`.

| Record | Contents |
| --- | --- |
| `steampipe` | Format, app ID, preview and upload status, payload verification status, digest scope, depot count and pin count |
| `app` | Script filename, byte count and SHA-256 |
| `depot` | Depot ID, target, script filename, byte count and SHA-256, in ascending depot ID order |
| `pin` | Depot ID, local path, depot path and declared SHA-256, ordered by depot ID and then by both paths |
| `manifest_sha256` | Full digest of the ordered script names and SHA-256 values plus declared pins |

The receipt reports `uploaded=false` and `payload_bytes_verified_on_disk=false`. A pin records the caller's expected digest. The generator reads back only the scripts and receipt. Changing a pin changes the manifest digest even when both builds produce identical scripts.

## Running Tests

```sh
blood --frozen --read-only-store test pkg/steam --engine native
```
