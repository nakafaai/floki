# Floki Steamworks Flat C API (`floki_steam`)

`floki_steam` is a Layer 5 host package from [ADR 0002](../../docs/adr/0002-unified-game-cinema-companion.md) implementing Valve's `steam_api_flat.h` C ABI in 100% Pure Blood `0.0.26` with zero C/C++ wrapper files, strictly minimal host capabilities (`[.Fs, .Stdio, .Env]`), and reviewed `@indirect` dynamic symbol invocation.

## Dynamic Runtime Loader and ABI Surface

- `flat_abi.blood`: Declares the exact 1,024-byte `@repr(C)` `SteamErrMsg`, `SteamInitResult` (`0 = Ok`, `1 = FailedGeneric`, `2 = NoSteamClient`, `3 = VersionMismatch`), all 24 Valve `steam_api_flat.h` C ABI symbol names (`SteamAPI_InitFlat`, `SteamAPI_RunCallbacks`, `SteamAPI_Shutdown`, `SteamAPI_IsSteamRunning`, `ISteamApps_v008`, `ISteamRemoteStorage_v016`, `ISteamUserStats_v013`, `ISteamFriends_v017`), the `@indirect` `SteamRawCalls` extern service, and the swappable `SteamFlatCalls` service boundary.
- `loader.blood`: Verifies the redistributable library SHA-256 via `floki_verify.pack_read` before loading `steam_api64.dll` (`LoadLibraryExW`/`GetProcAddress`/`FreeLibrary` on Windows), `libsteam_api.dylib` (`dlopen`/`dlsym`/`dlclose` on macOS), or `libsteam_api.so` (`dlopen`/`dlsym`/`dlclose` on Linux) into a `linear struct SteamLoadedLibrary`.
- `client_provider.blood`: Provides `SteamFlatSession` (thread-affinity checks, Cloud Storage read/write/exists/size, Achievements set/clear/get/store, Rich Presence, and Overlay dialogs) and `SteamFlatClient`, a direct `floki_verify.SteamClient` layer compatible with `floki_verify.steam_with_client` and `linear struct SteamPump`.

## Multi-OS SteamPipe `.vdf` Generator

- `steampipe.blood`: Generates deterministic `app_build_<appid>.vdf` and per-OS `depot_build_<depotid>.vdf` KeyValues scripts (Windows x64, macOS arm64, Linux/Steam Deck x64).
- Enforces preview-by-default (`"Preview" "1"` unless `live_upload_authorized: true`), blocks `SetLive` in preview mode or on `"public"`/`"default"`/`"none"`, rejects path traversal, wildcards, quotes, braces, backslashes, `steam_appid.txt`, and `.pdb` symbols, and verifies every staged `.vdf` file on disk by SHA-256 readback.

## Running Tests

```sh
blood --frozen --read-only-store test pkg/steam --engine native
```
