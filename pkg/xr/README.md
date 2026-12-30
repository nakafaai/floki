# Floki OpenXR 1.1 Runtime Host (`floki_xr`)

`floki_xr` is a Layer 5 thin host package implementing the Khronos OpenXR 1.1 C ABI, hardened dynamic loader, asymmetric stereo Reversed-Z rendering math, Variable Rate Shading (VRS) foveation, and 6-DoF/26-joint hand-tracking session runtime in 100% Pure Blood `0.0.26` with zero C/C++ wrapper files and strictly minimal host capabilities (`[.Fs, .Stdio, .Env]`).

## Modules

- `openxr_abi.blood`: Exact Khronos OpenXR 1.1 `XrVersion` packing (`XR_API_VERSION_1_0`, `XR_API_VERSION_1_1`), `XrResult` status and error codes (`0..9`, `-1..-51`, OpenXR 1.1 permission/dependency codes), `XrStructureType` constants (`XR_TYPE_HAPTIC_VIBRATION = 13`, `XR_TYPE_HAND_TRACKER_CREATE_INFO_EXT = 1000051001`, etc.), 64-bit `@repr(C)` structs deriving `abi.C` with layout assertions (`openxr_abi_layout_valid`, `openxr_c_header`), 16 `@indirect` FFI bindings (`OpenXrRawCalls`, `OpenXrDispatch`, `OpenXrCalls.Indirect`, `OpenXrCalls.Checked`), and the swappable `OpenXrBackend` trait.
- `loader.blood`: Hardened dynamic loader for `openxr_loader.dll` (`LoadLibraryExW` with `LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32`), `libopenxr_loader.dylib`, and `libopenxr_loader.so` (`dlopen` with `RTLD_NOW | RTLD_LOCAL`). Enforces canonical absolute paths (rejecting bare names, relative paths, `..`, wildcards, UNC paths, and NUL/control bytes), verifies `nlink == 1`, file ID, size bounds, and SHA-256 before open with post-open TOCTOU identity confirmation, manages the OS module via `linear struct XrLoadedLibrary`, and strictly parses Khronos `active_runtime.json` manifests (`parse_active_runtime_json`, `discover_active_runtime`).
- `stereo_foveated.blood`: Asymmetric OpenXR tangent-frustum Reversed-Z infinite perspective projection (`z = -near -> 1.0`, `z -> -inf -> 0.0`, matching `floki_math.perspective_reversed_z_infinite`), floating-origin LWC `i64` mm stereo view builder (`StereoEyeView`, `StereoFrameViews`, `build_stereo_views`), provably conservative single-pass instanced stereo union culling frustum (`build_stereo_union_frustum`), fixed and eye-tracked Variable Rate Shading rate maps (`VrsShadingRate`, `FoveatedConfig`, `FoveatedGrid`, `build_vrs_rate_map`) achieving `>= 45%` peripheral pixel-shading savings while preserving native `1x1` foveal resolution, and `HeadsetProfile` presets (`quest3`, `vision_pro`, `steamvr_index`).
- `session_tracking.blood`: Complete Khronos OpenXR 1.1 session state machine (`XrSessionState`, `XrSessionDriver`, `XrFrameTiming`), frame pacing/drop/reprojection diagnostics, `LossPending` recovery, 6-DoF HMD and motion controller structs, all 26 `XR_EXT_hand_tracking` joints (`XrHandJoint`, `XrHandSkeleton`) with biomechanical bone-length validation and real-time pinch (with hysteresis), grip curl, and pointing-ray gesture recognition, safety-clamped `XrHapticPulse` -> `XrHapticVibration` conversion, LWC `i64` mm `XrSpatialAnchor` persistence bridged to `floki_graph.PointMm`, and deterministic `MockOpenXrRuntime` with 60-frame BLAKE3 telemetry verification.

## Running Verification

```sh
blood --frozen check
blood --frozen --read-only-store lint pkg/xr --json
blood --frozen --read-only-store test --release --engine native pkg/xr
# On Linux/macOS CI, all Blood 0.0.26 rewrite passes (including leading-dot error variants such as `.XrCallFailed` in session_tracking.blood) must report zero pending edits.
```
