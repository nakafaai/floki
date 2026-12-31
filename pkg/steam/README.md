# Floki Steamworks Flat C API (`floki_steam`)

`floki_steam` is a Layer 5 host package from [ADR 0002](../../docs/adr/0002-unified-game-cinema-companion.md) implementing Valve's `steam_api_flat.h` C ABI in 100% Pure Blood `0.0.28` with zero C/C++ wrapper files, strictly minimal host capabilities (`[.Fs, .Stdio, .Env]`), and reviewed `@indirect` dynamic symbol invocation.

## Dynamic Runtime Loader and ABI Surface

- `flat_abi.blood`: Declares the exact 1,024-byte `@repr(C)` `SteamErrMsg`, `SteamInitResult` (`0 = Ok`, `1 = FailedGeneric`, `2 = NoSteamClient`, `3 = VersionMismatch`), all 24 Valve `steam_api_flat.h` C ABI symbol names (`SteamAPI_InitFlat`, `SteamAPI_RunCallbacks`, `SteamAPI_Shutdown`, `SteamAPI_IsSteamRunning`, `ISteamApps_v008`, `ISteamRemoteStorage_v016`, `ISteamUserStats_v013`, `ISteamFriends_v017`), exact `ISteamFriends::SetRichPresence` byte limits (64-byte key, 256-byte value including NUL), live `SteamThreadIdentity` querying, and slice-length boundary validation before every `@indirect` FFI call.
- `loader.blood`: Requires canonical absolute paths (rejecting bare filenames and relative paths before reading or loading), verifies the redistributable library SHA-256 and file identity before and after loading `steam_api64.dll` (`LoadLibraryExW` with `LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32` on Windows), `libsteam_api.dylib` (`dlopen` on macOS), or `libsteam_api.so` (`dlopen` on Linux) into a `linear struct SteamLoadedLibrary`.
- `client_provider.blood`: Provides `SteamFlatSession` (live thread-affinity checks on all session calls including `shutdown()`, Cloud Storage read/write/exists/size, Achievements set/clear/get/store, Rich Presence with Valve UTF-8 byte bounds, and Overlay dialogs) and `SteamFlatClient`, a direct `floki_verify.SteamClient` layer compatible with `floki_verify.steam_with_client` and `linear struct SteamPump`.

## Multi-OS SteamPipe `.vdf` Generator

- `steampipe.blood`: Generates deterministic `app_build_<appid>.vdf` and per-OS `depot_build_<depotid>.vdf` KeyValues scripts (Windows x64, macOS arm64, Linux/Steam Deck x64).
- Depots inherit the app-level `ContentRoot` cleanly when `content_root` is omitted (empty), emitting `"ContentRoot"` only on explicit per-depot overrides.
- Records normalized per-file SHA-256 pins in `file_pins`, hashes them into `manifest_sha256`, and labels offline script digests (`payload_bytes_verified_on_disk: false`, `digest_scope: "vdf_scripts_and_declared_pins"`) honestly.
- Enforces preview-by-default (`"Preview" "1"` unless `live_upload_authorized: true`), blocks `SetLive` in preview mode or on `"public"`/`"default"`/`"none"`, rejects path traversal, wildcards, quotes, braces, backslashes, `steam_appid.txt`, and `.pdb` symbols, and verifies every staged `.vdf` file on disk by SHA-256 readback.

## Running Tests

```sh
blood --frozen --read-only-store test pkg/steam --engine native
```
