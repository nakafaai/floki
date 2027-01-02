# Floki Architecture

Floki is a 100% Pure Blood 0.0.30 unified game, cinema, XR, mobile/web, and live agent-companion engine organized as a strict 6-layer, 50-package acyclic workspace ([workspace.blood](workspace.blood)) with 227 direct workspace dependency grants and 23 locked official Blood dependencies ([package.lock](package.lock)).

Every architectural boundary documented here is machine-enforced:

- `floki check-arch`: parses the [Canonical Package Table](#canonical-package-table) in this file and verifies zero drift against `workspace.blood`, every `pkg/*/package.blood` capability list, `pkg/cli/manifest/grants.blood` direct dependency grants, Layer 0-4 capability purity, and strict topological layer order (zero upward layer dependencies).
- `floki check-dag`: verifies all 50 manifests, 227 direct grants, compiler dependency map (`blood map --deps --limit 100000 --json`), and 19 negative controls ([pkg/cli/dag.blood](pkg/cli/dag.blood)).
- `floki audit-source`: enforces `only_blood_sources: true`, `native_source_files: []`, and 59 exact Git blob pins across manifests, lockfile, lint policy, licenses, and standalone scripts ([pkg/cli/source_audit.blood](pkg/cli/source_audit.blood)).
- `floki check-standards`: enforces zero-exception ceilings of `<= 800` non-doc lines per `.blood` file, `<= 25` non-test `.blood` files per folder, zero `pub` declarations in `*_tests.blood`, zero `<folder>/<folder>.blood` stutter modules (`stutter_module_name`), and zero catch-all folder names (`banned_folder_name`) ([pkg/cli/standards/limits.blood](pkg/cli/standards/limits.blood)).
- `floki check-docs`: enforces guide coverage, zero em dashes, and zero machine-local paths across modified Markdown documents ([pkg/cli/doc_gate.blood](pkg/cli/doc_gate.blood)).

## Six-Layer Acyclic DAG

All 50 workspace packages are partitioned into 6 strict topological layers (Layers 0 through 5). Every direct workspace dependency edge `A -> B` (`A` depends on `B`) obeys two hard invariants:

1. **No upward layer dependencies:** `layer(B) <= layer(A)`.
2. **Strict provider-first workspace order:** `workspace_index(B) < workspace_index(A)` in [workspace.blood](workspace.blood).

| Layer | Name | Packages | Host Caps | Responsibility |
| ---: | --- | ---: | --- | --- |
| 0 | Deterministic Foundation | 5 | `[]` | Clocks, seeds, scalar FFI ABIs, `f64` math, 3D visibility ABI/shaders, retained ink paths, 0-ULP GPU cloth XPBD |
| 1 | Universal World Graph and Interchange | 2 | `[]` | SoA Archetype ECS, `i64` mm World Partition, BLAS refit, procedural sets, GLB/USDA/VDB/EXR/PNG/WAV/MOV/MP4 codecs |
| 2 | Coupled 240 Hz Simulation, Cache, Rig, and Audio | 8 | `[]` | Shared 240 Hz multi-physics bus, `.ftake`/`.fpak` containers, deformable/rigid/continuum/room solvers, skeletal/facial rigs, 48 kHz spatial audio |
| 3 | Assets, Imaging, Film/Cinema Core, and GPU Backends | 15 | `[]` | Meshlets/KTX2/PCG, dual-gate cinema, physical film contract, ACEScg/AgX color, AOV denoise, pass/Metal/D3D12/Vulkan drivers, FrameGraph/VisBuf render, terrain, VFX |
| 4 | Game and Film Directors and Authoring | 10 | `[]` | Film direction (`FilmShow`), game title plans, FPS/TPS gameplay, branching narrative, HUD, 2D engine, Recast/Detour AI nav, vehicle dynamics, rollback/lockstep netcode, sandboxed scripting |
| 5 | Verification, Platform Hosts, Companion, and CLI | 10 | Explicit minimal host caps | Media/scene/game verification, one-binary film runtime, slim standalone game runtime, title player, generic hosts, loopback Live Companion, Steamworks Flat C API, mobile/web/console export, OpenXR 1.1, unified CLI and MCP daemon |

```mermaid
flowchart TD
  subgraph L0["Layer 0: Deterministic Foundation (5 pkgs, caps: empty)"]
    core["core | math | visibility | ink | cloth_xpbd"]
  end

  subgraph L1["Layer 1: World Graph and Interchange (2 pkgs, caps: empty)"]
    pkg_graph["graph (SoA ECS, LWC, BLAS refit)"]
    interop["interop (GLB, USDA, VDB, EXR, PNG, WAV, MOV, MP4)"]
  end

  subgraph L2["Layer 2: 240 Hz Simulation, Cache, Rig, and Audio (8 pkgs, caps: empty)"]
    sim["sim_core | cache (.ftake, .fpak)"]
    solvers["deformable | rigid | continuum | physics | rig | audio"]
  end

  subgraph L3["Layer 3: Assets, Imaging, Cinema/Film, and GPU (15 pkgs, caps: empty)"]
    imaging["assets | cinema | film | color | denoise | terrain | vfx"]
    apple["pass -> internal/mtl -> metal -> film_metal (+ film_pass)"]
    drivers["gpu (D3D12/DXR/NVENC, Vulkan 1.4, Metal 3/VT) -> film_gpu | render"]
  end

  subgraph L4["Layer 4: Game and Film Directors (10 pkgs, caps: empty)"]
    directors["film_show | title | game | narrative | hud | engine2d | ai_nav | vehicle | netcode | scripting"]
  end

  subgraph L5["Layer 5: Verification, Platform Hosts, Companion, and CLI (10 pkgs, explicit caps)"]
    verify_film["verify | film_host (.Fs, .Stdio)"]
    hosts["player | host | runtime | steam | mobile_web | xr (.Env, .Fs, .Stdio)"]
    edge["companion | cli (.Clock, .Env, .Fs, .Net, .Process, .Random, .Scheduler, .Stdio)"]
  end

  L0 --> L1
  L0 --> L2
  L1 --> L2
  L2 --> L3
  L3 --> L4
  L3 --> L5
  L4 --> L5
  verify_film --> hosts
  verify_film --> edge
  hosts --> edge
```

## Canonical Package Table

This table is parsed directly by `floki check-arch` ([pkg/cli/arch/audit.blood](pkg/cli/arch/audit.blood)). Rows follow exact provider-first [workspace.blood](workspace.blood) order. Every `Package` uses its `package.blood` identifier (`floki_<name>`), `Path` is its workspace member path, `Layer` is an integer in `0..=5`, `Caps` is its exact sorted `package.blood` capability set (`[]` or `[.Cap, ...]`), and `Deps` is its exact sorted direct workspace dependency grant set from [pkg/cli/manifest/grants.blood](pkg/cli/manifest/grants.blood) (`[]` or `[floki_dep, ...]`).

| Package | Path | Layer | Caps | Deps |
| --- | --- | --- | --- | --- |
| `floki_core` | `pkg/core` | 0 | `[]` | `[]` |
| `floki_math` | `pkg/math` | 0 | `[]` | `[floki_core]` |
| `floki_visibility` | `pkg/visibility` | 0 | `[]` | `[]` |
| `floki_ink` | `pkg/ink` | 0 | `[]` | `[floki_core, floki_visibility]` |
| `floki_cloth_xpbd` | `pkg/cloth_xpbd` | 0 | `[]` | `[]` |
| `floki_sim_core` | `pkg/sim_core` | 2 | `[]` | `[floki_core, floki_math]` |
| `floki_cache` | `pkg/cache` | 2 | `[]` | `[floki_core, floki_math, floki_sim_core]` |
| `floki_assets` | `pkg/assets` | 3 | `[]` | `[floki_cache, floki_core, floki_math]` |
| `floki_deformable` | `pkg/deformable` | 2 | `[]` | `[floki_cloth_xpbd, floki_core, floki_math, floki_sim_core]` |
| `floki_rigid` | `pkg/rigid` | 2 | `[]` | `[floki_core, floki_math, floki_sim_core]` |
| `floki_continuum` | `pkg/continuum` | 2 | `[]` | `[floki_core, floki_math, floki_sim_core]` |
| `floki_graph` | `pkg/graph` | 1 | `[]` | `[floki_core, floki_ink, floki_math]` |
| `floki_physics` | `pkg/physics` | 2 | `[]` | `[floki_cloth_xpbd, floki_core, floki_graph, floki_math]` |
| `floki_rig` | `pkg/rig` | 2 | `[]` | `[floki_core, floki_graph, floki_ink, floki_math]` |
| `floki_cinema` | `pkg/cinema` | 3 | `[]` | `[floki_core, floki_graph, floki_math, floki_physics, floki_rig]` |
| `floki_film` | `pkg/film` | 3 | `[]` | `[floki_core]` |
| `floki_color` | `pkg/color` | 3 | `[]` | `[floki_core, floki_math]` |
| `floki_denoise` | `pkg/denoise` | 3 | `[]` | `[floki_core, floki_math]` |
| `floki_audio` | `pkg/audio` | 2 | `[]` | `[floki_core, floki_graph]` |
| `floki_film_show` | `pkg/film_show` | 4 | `[]` | `[floki_audio, floki_color, floki_core, floki_film]` |
| `floki_pass` | `pkg/pass` | 3 | `[]` | `[floki_core]` |
| `floki_mtl` | `pkg/internal/mtl` | 3 | `[]` | `[floki_pass]` |
| `floki_metal` | `pkg/metal` | 3 | `[]` | `[floki_core, floki_mtl, floki_pass]` |
| `floki_film_pass` | `pkg/film_pass` | 3 | `[]` | `[floki_ink, floki_visibility]` |
| `floki_film_metal` | `pkg/film_metal` | 3 | `[]` | `[floki_film_pass, floki_ink, floki_metal, floki_mtl, floki_pass, floki_visibility]` |
| `floki_gpu` | `pkg/gpu` | 3 | `[]` | `[floki_core, floki_denoise, floki_film, floki_mtl, floki_pass, floki_visibility]` |
| `floki_film_gpu` | `pkg/film_gpu` | 3 | `[]` | `[floki_film_metal, floki_film_pass, floki_gpu, floki_ink, floki_metal, floki_pass, floki_visibility]` |
| `floki_render` | `pkg/render` | 3 | `[]` | `[floki_assets, floki_cinema, floki_core, floki_denoise, floki_film, floki_gpu, floki_graph, floki_math, floki_physics, floki_rig]` |
| `floki_interop` | `pkg/interop` | 1 | `[]` | `[floki_core, floki_graph, floki_math]` |
| `floki_title` | `pkg/title` | 4 | `[]` | `[floki_core]` |
| `floki_player` | `pkg/player` | 5 | `[.Env, .Fs, .Stdio]` | `[floki_core, floki_title]` |
| `floki_game` | `pkg/game` | 4 | `[]` | `[floki_audio, floki_core, floki_graph, floki_math]` |
| `floki_narrative` | `pkg/narrative` | 4 | `[]` | `[floki_core]` |
| `floki_hud` | `pkg/hud` | 4 | `[]` | `[floki_core, floki_math]` |
| `floki_engine2d` | `pkg/engine2d` | 4 | `[]` | `[floki_core, floki_ink, floki_math]` |
| `floki_ai_nav` | `pkg/ai_nav` | 4 | `[]` | `[floki_core, floki_graph, floki_math]` |
| `floki_terrain` | `pkg/terrain` | 3 | `[]` | `[floki_core, floki_graph, floki_math]` |
| `floki_vehicle` | `pkg/vehicle` | 4 | `[]` | `[floki_core, floki_graph, floki_math, floki_rigid]` |
| `floki_vfx` | `pkg/vfx` | 3 | `[]` | `[floki_core, floki_gpu, floki_graph, floki_math, floki_pass, floki_sim_core]` |
| `floki_netcode` | `pkg/netcode` | 4 | `[]` | `[floki_core, floki_game, floki_graph, floki_math]` |
| `floki_scripting` | `pkg/scripting` | 4 | `[]` | `[floki_core, floki_game, floki_graph, floki_math, floki_narrative]` |
| `floki_verify` | `pkg/verify` | 5 | `[.Fs, .Stdio]` | `[floki_audio, floki_cinema, floki_core, floki_graph, floki_interop, floki_math]` |
| `floki_film_host` | `pkg/film_host` | 5 | `[.Fs, .Stdio]` | `[floki_audio, floki_color, floki_core, floki_denoise, floki_film, floki_film_metal, floki_film_pass, floki_film_show, floki_gpu, floki_ink, floki_interop, floki_metal, floki_mtl, floki_pass, floki_render, floki_verify, floki_visibility]` |
| `floki_host` | `pkg/host` | 5 | `[.Env, .Fs, .Stdio]` | `[floki_audio, floki_cache, floki_core, floki_game, floki_gpu, floki_graph, floki_hud, floki_math, floki_narrative, floki_scripting, floki_title]` |
| `floki_runtime` | `pkg/runtime` | 5 | `[.Env, .Fs, .Stdio]` | `[floki_audio, floki_cache, floki_core, floki_game, floki_gpu, floki_host, floki_hud, floki_math, floki_rig, floki_title]` |
| `floki_companion` | `pkg/companion` | 5 | `[.Clock, .Env, .Fs, .Net, .Process, .Random, .Scheduler, .Stdio]` | `[floki_core, floki_gpu, floki_graph, floki_interop, floki_math, floki_render, floki_verify]` |
| `floki_steam` | `pkg/steam` | 5 | `[.Env, .Fs, .Stdio]` | `[floki_core, floki_verify]` |
| `floki_mobile_web` | `pkg/mobile_web` | 5 | `[.Env, .Fs, .Stdio]` | `[floki_core, floki_gpu, floki_graph, floki_render, floki_verify]` |
| `floki_xr` | `pkg/xr` | 5 | `[.Env, .Fs, .Stdio]` | `[floki_core, floki_gpu, floki_graph, floki_math, floki_render, floki_verify]` |
| `floki_cli` | `pkg/cli` | 5 | `[.Clock, .Env, .Fs, .Net, .Process, .Random, .Scheduler, .Stdio]` | `[floki_ai_nav, floki_assets, floki_audio, floki_cache, floki_cinema, floki_cloth_xpbd, floki_color, floki_companion, floki_continuum, floki_core, floki_deformable, floki_denoise, floki_engine2d, floki_film, floki_game, floki_gpu, floki_graph, floki_host, floki_hud, floki_interop, floki_math, floki_mobile_web, floki_narrative, floki_netcode, floki_pass, floki_physics, floki_player, floki_render, floki_rig, floki_rigid, floki_scripting, floki_sim_core, floki_steam, floki_terrain, floki_title, floki_vehicle, floki_verify, floki_vfx]` |

## Layer-by-Layer Package Roles and FFI Matrix

Across all 50 packages: 38 declare no `ffi` block (`ffi: .None`, of which 3 forward `allow_ffi: true` to upstream GPU edges for Blood Git authority checking), 4 Layer 5 host packages declare an empty `ffi: .Some { value: Ffi { symbols: [] } }` root (zero native symbols of their own), and 8 packages declare explicit OS system-library or WebAssembly FFI boundaries (`floki_mtl`, `floki_metal`, `floki_gpu`, `floki_film_gpu`, `floki_runtime`, `floki_steam`, `floki_mobile_web`, `floki_xr`). Zero C, Objective-C, C++, HLSL, Metal, or Slang source files exist in the repository.

### Layer 0: Deterministic Foundation (5 packages, all `caps: []`)

| Package | FFI Status | Architectural Role |
| --- | --- | --- |
| `floki_core` | None | `StableId`, exact rational 240 Hz / 48 kHz clocks (`RationalRate`), deterministic seed streams, `FlokiError`, 48-byte frame v2 records, scalar ABI declarations. |
| `floki_math` | None | Double-precision (`f64`) vectors, quaternions, `Mat3`/`Mat4`/SVD, reversed-Z cameras and `LensPair`, OBB/GJK/EPA, exact predicates, splines, Sobol/Morton, 3D PGA, CSR PCG. |
| `floki_visibility` | None | Canonical Pass 1 3D per-pixel GPU visibility ABI (`Vis3dCamera`, 80 B), DXR 1.1 / SM 5.1 / Metal 3 compute shaders, and Pass 2 perspective `1/z` depth-tag gating (32 B). |
| `floki_ink` | None | Retained 2D vector canvas (`Canvas2D`), surface-bound paths (`BoundPath`), clips, alpha masks, planar irradiance receiver shading, and compiled scene opcodes. |
| `floki_cloth_xpbd` | None | Deterministic graph-colored 0-ULP GPU compute cloth XPBD (HLSL SM 6.0 wave, SM 5.1 scalar, Metal 3 `simd_*`, and bit-exact CPU oracle) with seam interval parity. |

### Layer 1: Universal World Graph and Interchange (2 packages, all `caps: []`)

| Package | FFI Status | Architectural Role |
| --- | --- | --- |
| `floki_graph` | None | Procedural rooms and sets, generic SoA Archetype ECS, non-fragmenting `RelIndex`, `i64` mm World Partition, BLAS refit, 10M-instance LOD, and `ArtSpace` projection. |
| `floki_interop` | None | Bounded Pure Blood codecs and streaming writers for GLB/glTF 2.0, Floki USDA profile, OpenVDB, canonical ACEScg EXR, PNG, WAV, QuickTime MOV (`MuxMovie`/`MuxWriter`/`verify_mov`), AAC, and fast-start MP4. |

### Layer 2: Coupled 240 Hz Simulation, Cache, Rig, and Audio (8 packages, all `caps: []`)

| Package | FFI Status | Architectural Role |
| --- | --- | --- |
| `floki_sim_core` | None | Shared 240 Hz coupled multi-physics bus, `@repr(C)` cross-backend solver ABIs (`SimTickHeader`, `SolverBudget`, `CouplingImpulse`), Brick SDF Atlas, Swept-CCD BVH, C2 IPC barrier, and Newton's 3rd Law momentum ledger. |
| `floki_cache` | None | Content-addressed BLAKE3 chunk store, LZ77+RLE lossless block codec with CRC-32C and zip-bomb caps, `.ftake` v1 simulation cache container, and `.fpak` v1 chunked streaming asset archive. |
| `floki_deformable` | None | Dual-mode cloth (`FastXpbd0Ulp` + `HeroBarrierIpc` with physical edge tearing), tetrahedral volume-preserving Stable Neo-Hookean soft bodies, and quaternion-framed Cosserat elastic hair/fur. |
| `floki_rigid` | None | Large-scale 240 Hz rigid-body dynamics, sleeping constraint islands, SI/XPBD joints, guided cargo pile kernels, bonded stress-tensor fracture, debris chips, and 48 kHz Foley impact onsets. |
| `floki_continuum` | None | Sparse 8x8x8 APIC/FLIP liquid, MLS-MPM snow/mud/sand, sparse Pyro reactive combustion, and resident GPU compute solver contracts. |
| `floki_physics` | None | `WorldSolver` room forcing (wind, rain, smoke, fire, fluid), swept contact, reduced cinema physics, hair guides, and preflight directive validation. |
| `floki_rig` | None | Character body morphology, data-driven wardrobe specs, double-precision IK and skeletal skinning, motion matching, scalp hair guides, FACS facial actions, and `visemeSchema` 2 speech poses. |
| `floki_audio` | None | Zero-I/O 48 kHz studio mixer (`FlokiMixer`, `MixGraph`, `Pcm`), room impulse responses (`RoomIrBank`), spatial occlusion/transmission, BS.1770-4 loudness/true-peak metering, and `WavStream`. |

### Layer 3: Assets, Imaging, Film/Cinema Core, and GPU Backends (15 packages, all `caps: []`)

| Package | FFI Status | Architectural Role |
| --- | --- | --- |
| `floki_assets` | None | Quantized meshlet clustering (`< 5` bpv, backface cone culling), KTX2/Basis UASTC/ETC1S texture ABI, and kilobyte-scale procedural SDF/PBR operator graphs packed into `.fpak`. |
| `floki_cinema` | None | Dual-gate (43:30 master and 9:16 portrait) shot evaluation, canonical `EditList`/`EditTimeline` editorial compiler, lens optics, and linear compositing sequencer. |
| `floki_film` | None | Show-neutral physical film specification (`FilmScene`, lenses, volumes, materials, shutter schedules, benchmark plans, `LinearReference`, delivery manifests, and frame digest ledgers). |
| `floki_color` | None | Scene-linear ACEScg/XYZ colorimetry with Bradford adaptation, sRGB/Rec.709/PQ/HLG transfer curves, AgX/ACES/P3/Rec.2020 display views, OKLCH gamut compression, `.cube`/`.spi1d` codecs, and deterministic LUT baking. |
| `floki_denoise` | None | Typed HDR AOV descriptors (`DenoiseAov`), deterministic `HistoryKey` reset logic, and CPU spatial/temporal/combined denoise reference. |
| `floki_pass` | None | Backend-neutral GPU compute pass specifications (`PassSpec`, `PassFramePlan`), binding layouts, memory admission budgets, shader targets, and `PassReceipt` digests. |
| `floki_mtl` | `ffi: .Some` (macOS `objc`, `Foundation`, `Metal`; 65 selectors; zero `@indirect`, zero callbacks) | Repository-private (`pkg/internal/mtl`) Metal device, queue, autorelease pool, pipeline compiler, acceleration structure, and memory accounting bindings shared by `floki_metal` and `floki_gpu`. |
| `floki_metal` | `ffi: .Some` (macOS `objc`, `Foundation`, `Metal`; 24 selectors; zero `@indirect`, zero callbacks) | Typed Apple silicon Metal compute and ray-query pass executor (`check_pass`, `run_pass`), reflection validation, bounded texture readback, and GPU timestamps. |
| `floki_film_pass` | None | Backend-neutral film ink/visibility pass validation, scene scissors, turbulence tables, shader entry names, contact shading, strip-based `VisibilityCounts` witness verification, and `RetainedPlateIndex` plate caching. |
| `floki_film_metal` | None (forwards `allow_ffi` to `floki_mtl`, `floki_metal`) | Standalone Apple silicon Metal film scene recorder (`CompiledScene` + `Vis3dScene` exposures and owned readback) with zero dependency on `floki_gpu`. |
| `floki_gpu` | `ffi: .Some` (Windows `kernel32` + `@indirect`; Linux `dl`; macOS `objc` + 11 Apple frameworks) | Unified Pure Blood GPU driver and presenters: D3D12/DXR 1.1/DirectCompute/NVENC/WASAPI (`DxWorldPresenter`), Vulkan 1.4 compute/ray-query/WSI (`VkWorldPresenter`, POSIX `dlopen`), macOS AppKit/`CAMetalLayer` Metal 3.1 TBDR (`AppleWorldPresenter`), VideoToolbox/AudioToolbox, in-memory HLSL/MSL/Slang generators, and cross-OS desktop input. |
| `floki_film_gpu` | `ffi: .Some` (Windows `kernel32` + `@indirect` Win32 loader/heap/event/QPC) | Render-only generic film GPU session (`FilmGpuSession`, `FilmGpuHost`) executing `floki_ink.CompiledScene` opcodes and 3D visibility BLAS/TLAS dispatch on Windows D3D12. |
| `floki_render` | None (forwards `allow_ffi` to `floki_gpu`) | FrameGraph DAG planner, 32-bit Visibility Buffer (`VisPixel`) with Material Binning (`LookBin`), CPU path/NPR transport, and procedural scene builders. |
| `floki_terrain` | None | CDLOD streaming heightfields, Surface Nets voxel caves, procedural erosion and splines, foliage/wind scatter, 2D FFT ocean spectra, and Hillaire sky/atmosphere. |
| `floki_vfx` | None (forwards `allow_ffi` to `floki_gpu`) | GPU compute particle pools, 3D curl turbulence, bitonic sorting, ribbon/beam geometry, and projected decals with shared `@repr(C)` C/HLSL/Metal layouts. |

### Layer 4: Game and Film Directors and Authoring (10 packages, all `caps: []`)

| Package | FFI Status | Architectural Role |
| --- | --- | --- |
| `floki_film_show` | None | Direction seam (`FilmShow` layer, `FilmPlan.load`, shot cards, look parameters, proof inputs) isolating capability-free user film `show` packages from `floki_film_host`. |
| `floki_title` | None | Game title specification (`TitleSpec`), deterministic tick schedules, binary `FACT` action logs, BLAKE3 state traces, and content bundle verification contracts. |
| `floki_game` | None | Deterministic FPS/TPS controller, raycast prop interaction, `Area3D` triggers, stealth AI perception, mic amplitude stealth, and binary save/replay snapshots. |
| `floki_narrative` | None | Ink/Yarn-style declarative branching dialogue compiler and VM, deterministic episode direction, typewriter cadence, and ICU plural/RTL/LTR localization. |
| `floki_hud` | None | DPI-aware flex/anchor layout solver, sorted GPU 2D draw lists, MSDF text shaping, CVD accessibility color filters, and diegetic UI widgets. |
| `floki_engine2d` | None | Deterministic Box2D v3-class 2D rigid-body physics, SFNT font shaping, sparse 16x16 chunked tilemaps, sprite batching/rigging, and 2D Radiance Cascades GI. |
| `floki_ai_nav` | None | Recast voxel-to-polygon NavMesh builder, Detour/HPA* pathfinding, RVO2/ORCA crowd avoidance, 10,000-unit RTS flow fields, and BT/GOAP/HTN/Utility Decision AI. |
| `floki_vehicle` | None | Double-precision wheeled vehicle dynamics (Pacejka MF5.2 tires, suspension, drivetrain), aircraft aerodynamics, and Archimedes marine vessel buoyancy. |
| `floki_netcode` | None | Bit-packed delta snapshot replication, authoritative prediction/rewind, GGPO rollback, 10,000-unit RTS lockstep ledger, and 20 ms voice packet framing/playout (zero sockets). |
| `floki_scripting` | None | Sandboxed deterministic bytecode stack VM, `.fmod` container, script DSL compiler, capability-gated host ABI, and atomic hot-reload for gameplay rules and mods. |

### Layer 5: Verification, Platform Hosts, Companion, and CLI (10 packages, explicit host caps)

| Package | FFI Status | Architectural Role |
| --- | --- | --- |
| `floki_verify` | None | Framing, motion, audio loudness, provenance, ABBA benchmark review, title-independent game parity and H02 roofline verification (`pkg/verify/game/`), Steam offline package/client checks, and torture receipts with zero `floki_render` or FFI coupling (`[.Fs, .Stdio]`). |
| `floki_film_host` | Empty root (`symbols: []`; forwards `allow_ffi`) | One-binary show-neutral film runtime (`--lint`, `--params`, `--still`, `--render`, `--verify`, `--deliver`), Windows DXR/NVENC painter and delivery, Apple Silicon Metal 3 capture (`floki_film_metal`), shared-IOSurface VideoToolbox `.MetalPair`/`.Nv12Upload` delivery and AudioToolbox probing (`[.Fs, .Stdio]`). |
| `floki_host` | Empty root (`symbols: []`; forwards `allow_ffi`) | Generic title runtime (`TitleRuntime`), `DesktopHost`/`DesktopScene`, HUD command packet, 48 kHz audio ring, `.fpak` loader, settings/saves, and cross-OS `FpsHost` controls (`[.Env, .Fs, .Stdio]`). |
| `floki_runtime` | `ffi: .Some` (Windows `kernel32`, static `libvcruntime`, `-Wl,/SUBSYSTEM:WINDOWS`, `@indirect`) | Slim single-binary in-process standalone game runtime (`StandaloneRuntime`), OS-standard per-user data roots + atomic `.bak`-rollback saves, driver-versioned binary `FPSO` PSO cache, non-blocking async loading screen (`AsyncLoaderSession`), and structured 64-entry crash logger + guarded fatal dialog with zero CLI, film, or compiler bloat (`[.Env, .Fs, .Stdio]`). |
| `floki_companion` | Empty root (`symbols: []`; forwards `allow_ffi` incl. `watch`) | Loopback `127.0.0.1` Live Companion HTTP/1.1, SSE, optional TLS 1.3, WebSocket, and HTTP/2 server, interactive HTML scene plans, stepping, Pin-to-AI, and short-lived Ed25519/HS256 grants (`[.Clock, .Env, .Fs, .Net, .Process, .Random, .Scheduler, .Stdio]`). |
| `floki_steam` | `ffi: .Some` (Windows `kernel32`, Linux `dl`, `@indirect`) | Pure Blood Steamworks SDK 1.65 Flat C API dynamic loader (`steam_api64.dll` / `libsteam_api.*`) with SHA-256 verification and SteamPipe `.vdf` manifest generation (`[.Env, .Fs, .Stdio]`). |
| `floki_mobile_web` | `ffi: .Some` (`floki_wasm_*` exports; zero native links) | Multi-platform export targets (`windows-x64`, `macos-arm64`, `linux-x64`, `ios-arm64`, `android-arm64`, `web-wasm`, consoles), iOS/Android/Web host adapters, `wasm32` cdylib entry, and NDA-clean `ConsoleHost` HAL (`[.Env, .Fs, .Stdio]`). |
| `floki_xr` | `ffi: .Some` (Windows `kernel32`, Linux `dl`, `@indirect`) | Thin Pure Blood OpenXR 1.1 host targeting Windows x64 `XR_KHR_D3D11_enable` with `StereoRenderer`, Reversed-Z dual-eye swapchains, VRS foveation, and 26-joint hand tracking (`[.Env, .Fs, .Stdio]`). |
| `floki_player` | None | Title runner (`floki_player.Rules`), terminal/agent/scripted loop, action log and trace recorder, and thread-confined native C session bridge (`[.Env, .Fs, .Stdio]`). |
| `floki_cli` | Empty root (`symbols: []`; forwards `allow_ffi`) | Unified CLI (`floki_cli.main`), game/film/edit/color/study/showcase workflows, stdio MCP `2026-07-28` daemon, `--preview` Live Companion host, multi-platform export, and workspace audits (`[.Clock, .Env, .Fs, .Net, .Process, .Random, .Scheduler, .Stdio]`). |

## Capability Isolation Boundaries

Floki enforces capability isolation through Blood 0.0.30 package manifests, `floki check-dag`, and `floki check-arch`:

- **40 Pure Libraries (`caps: []`, Layers 0 through 4):** Every simulation, math, scene graph, interchange, rendering, GPU abstraction, audio, color, narrative, HUD, AI, netcode, scripting, film contract, and title contract package declares `caps: []`. They cannot read files, access environment variables, open sockets, read wall clocks, spawn processes, or draw OS randomness. Deterministic tests and consumer projects compose them freely without granting host authority.
- **10 Explicit Edge/Host Packages (Layer 5):**
  - **File and terminal only (`[.Fs, .Stdio]`):** `floki_verify` and `floki_film_host`.
  - **Local runtime and platform hosts (`[.Env, .Fs, .Stdio]`):** `floki_player`, `floki_host`, `floki_runtime`, `floki_steam`, `floki_mobile_web`, and `floki_xr`. None may request `.Net` or `.Process`.
  - **Loopback Companion and Unified CLI (`[.Clock, .Env, .Fs, .Net, .Process, .Random, .Scheduler, .Stdio]`):** `floki_companion` and `floki_cli`.
- **Strict `.Process` containment:** Upstream Blood `http` and `http.tls` manifests carry `.Process`; `pkg/cli/dag_manifest.blood` restricts `.Process` propagation strictly to `floki_companion -> http/http.tls` (with `source: .Blood`) and `floki_cli -> floki_companion`. `floki_companion` spawns zero subprocesses. Only `floki_cli` invokes trusted Blood compiler, game, and film binaries (with `BLOOD_TOOLCHAIN=local`), and [scripts/compile_slang.blood](scripts/compile_slang.blood) owns standalone external shader compilation.
- **`tls.Unaudited` and `crypto.Unaudited` root-layer pattern:** Blood 0.0.30 gates TLS behind `tls.Tls` and JWT cryptography behind `crypto.Crypto`. Floki keeps pre-alpha, unaudited cryptography isolated to explicit host roots: `floki_cli` supplies `tls.Unaudited` at its `daemon --preview` entrypoint ([pkg/cli/dispatch/entrypoint.blood](pkg/cli/dispatch/entrypoint.blood)), and `floki_companion` supplies `crypto.Unaudited` inside its short-lived grant issuer. Both are restricted to private loopback (`127.0.0.1`) workflows.
- **`std.Unsafe` boundary:** Pure Layer 0-4 libraries never provide `std.Unsafe`. Native device roots (`floki_cli.main` and explicit hardware test providers) supply `std.Unsafe` alongside typed backend service layers only for explicitly opt-in hardware commands (`--enable-hardware`).

## Unified Deterministic Timeline Contract

Games, cinema takes, editorial cuts, XR frames, and recorded audio share one integer-anchored timeline in [pkg/core](pkg/core/README.md):

- **240 Hz Fixed Simulation Clock:** Every physics solver (`floki_sim_core`, `floki_cloth_xpbd`, `floki_deformable`, `floki_rigid`, `floki_continuum`, `floki_physics`, `floki_vehicle`), gameplay controller (`floki_game`, `floki_player`), and showcase proof advances in exact integer ticks of `1/240 s`. Cameras never advance simulation state.
- **Exact Rational Cinema Frame Rates:** `floki_core.RationalRate` represents reduced positive rates (`24/1`, `30/1`, `60/1`, `24000/1001`, `30000/1001`, through `240/1`). `RationalRate.frame(FrameIndex)` computes half-open `[start, end)` intervals of both 240 Hz simulation ticks and 48 kHz audio samples directly via wide checked integer arithmetic with `std.bigint` overflow fallback, eliminating cumulative floating-point drift (for example, 5 frames at `30000/1001` cover exactly 8,008 stereo pairs; 1 frame at `30/1` covers exactly 8 ticks and 1,600 stereo pairs).
- **48 kHz Stereo Audio Lock:** Every 240 Hz tick spans exactly `200` stereo audio sample frames at 48 kHz (`48000 / 240 = 200`). Interactive games stream 200-frame stereo packets per tick; cinema cuts and multi-stratum shutter takes lock impacts and acoustic stems to the same exact sample indices and pass BS.1770-4 loudness verification (`-14.2 +/- 0.5 LUFS`, `<= -1.0 dBTP`, zero clipping).
- **Current Runtime Formats Only:** Runtime paths accept only 48-byte frame v2 records, schema-2 game saves, `visemeSchema` 2 speech poses, canonical ACEScg OpenEXR files, modern MCP `2026-07-28`, and versioned Companion `/v1/s/{session}/control` and `/v1/s/{session}/events` routes. Explicit offline migration helpers (`floki migrate-visemes`, `decode_ap1_offline`) never run as runtime defaults.

## Unified Production Pipelines

### Game Pipeline

1. A consumer game workspace separates capability-free gameplay (`rules`, `caps: []`), presentation (`playable`), and a template-checked native bridge (`bridge` exposing only `floki_game_open`, `floki_game_advance`, `floki_game_frame`, `floki_game_close`).
2. `floki game check|plan|build|play|agent|run|replay|slice|package` validates project sources, emits binary `game.plan` and `floki.game.build.v3` receipts, and replays `FACT` action logs against per-tick BLAKE3 state digests.
3. `floki_host` (`TitleRuntime`, `DesktopHost`, `DesktopScene`), `floki_cli` (generic canvas/3D/WASAPI/CoreAudio player host), and `floki_steam` (Steamworks SDK 1.65 Flat C API + SteamPipe `.vdf`) drive live playback and store packaging without touching Layers 0-4.

### Film Pipeline

1. A consumer film workspace contains one capability-free `show` package (`caps: []`, zero FFI) implementing `floki_film_show.FilmShow` over `floki_core`, `floki_film`, `floki_color`, and `floki_audio`.
2. `floki film new|check|build|render|verify|deliver` stages a temporary native SDK workspace linking `floki_film_host` into a single standalone binary supporting offline `--lint`, `--params`, `--dump-layout`, `--verify`, Windows DXR capture (`--cache`/`--resume`), and NVENC QuickTime MOV delivery, while `floki film remux` publishes verified fast-start MP4 copies offline.
3. Editorial verification (`floki edit inspect|check|frame|roundtrip|benchmark`), color management (`floki color views|inspect|config-check|lut-check|bake`), linear frame comparisons (`floki linear-compare`), and independent Apple silicon Metal film applications (`floki_film_metal`) run directly on the shared Layer 0-3 libraries.

### XR Pipeline

`floki_xr` provides a thin Layer 5 OpenXR 1.1 host using reviewed `@indirect` loader calls (`LoadLibraryExW` / `dlopen`) targeting Windows x64 `XR_KHR_D3D11_enable`. Applications implement `StereoRenderer` (`select_device` matching the runtime adapter LUID and DXGI formats) while reusing Layers 0-4 simulation, scene graph, rendering, and audio unchanged.

### Mobile, Web, and Console HAL Pipeline

`floki_mobile_web` and `floki export TARGET` compile the same Layer 0-4 game libraries across `windows-x64`, `macos-arm64`, `linux-x64`, `ios-arm64` / `ios-sim-arm64` (Metal 3 + ASTC), `android-arm64` (Vulkan + ASTC), `web-wasm` (`wasm32-unknown-unknown` cdylib and `wasm32-wasip1` portable agent), and NDA-clean Console HAL contracts (`ConsoleHost` for `xbox-gdk`, `ps5`, `switch2`) with zero changes to Layers 0-4.

### Live Companion and MCP Agent Pipeline

- **One-shot journaled edits (`floki session`):** Atomic revisions with optimistic concurrency (`expectedRev`), idempotency keys (`opId`), immutable snapshots, bounded Psychoscript subset, and deterministic `"fix"` hints on every rejection.
- **Stdio MCP daemon (`floki daemon --stdio`):** Serves exclusively the modern MCP `2026-07-28` profile (`server/discover`, `tools/list`, `tools/call`) requiring per-request `_meta` (`io.modelcontextprotocol/protocolVersion`, `io.modelcontextprotocol/clientCapabilities`). Rejects handshake-era `initialize` requests, spawns zero subprocesses, opens zero sockets, and honors `--read-only`.
- **Loopback Live Companion (`floki daemon --preview`):** Runs `floki_companion` on `127.0.0.1` serving HTTP/1.1, persistent SSE, and versioned `/v1/s/{session}/control` and `/v1/s/{session}/events` routes, plus optional native TLS 1.3 (`tls.Unaudited`), dedicated WebSocket control (`--control-port`), HTTP/2 binary media (`--media-port`), and short-lived Ed25519/HS256 capability grants (`crypto.Unaudited`).

## GPU and Hardware Encoder ABI Boundaries

### Apple Silicon Typed Metal Path

```text
floki_pass (Layer 3, caps: [], zero FFI)
   |  backend-neutral PassSpec, PassFramePlan, PassReceipt, budgets
   v
floki_mtl (pkg/internal/mtl, Layer 3, repo-private, objc/Foundation/Metal)
   |  device/queue/pipeline/BLAS ownership, zero @indirect, zero callbacks
   v
floki_metal (Layer 3, typed compute + ray-query executor, reflection, timestamps)
   |
   v
floki_film_metal (Layer 3, + floki_film_pass, floki_ink, floki_visibility)
      standalone Apple silicon film recorder with zero floki_gpu dependency
```

Blood restricts `pkg/internal/mtl` strictly to packages in the same repository and revision. External Metal film clients depend on `floki_film_metal` and `floki_metal` without importing raw drivers, raw memory pointers, or C callbacks.

### Platform Driver and Hardware Encoder Stack (`floki_gpu` and `floki_film_gpu`)

- **Windows x64 (Direct3D 12, DXR 1.1, DirectCompute, NVENC, WASAPI):** `floki_gpu` and `floki_film_gpu` link only `kernel32` and resolve System32 DLLs (`d3d12.dll`, `dxgi.dll`, `d3dcompiler_47.dll`, `nvEncodeAPI64.dll`, `user32.dll`, `ole32.dll`, `advapi32.dll`, `xinput1_4.dll`) via `LoadLibraryExW` with `LOAD_LIBRARY_SEARCH_SYSTEM32` and typed `@indirect` COM vtable calls (`DxWorldPresenter`, `DxFrameRenderer`, `FilmGpuSession`). HLSL/DXBC/DXIL shaders are generated in-memory in Pure Blood or verified via BLAKE3 source/reflection/bytecode pins. NVENC streams H.264 and HEVC Annex B access units into `floki_interop` QuickTime MOV containers with exact 48 kHz stereo PCM.
- **Vulkan 1.4 (Compute, Inline Ray Queries, WSI Presenter):** `floki_gpu` loads the Vulkan loader dynamically via Win32 `LoadLibraryExW` or POSIX `dlopen` (`libvulkan.so.1`, Linux `dl`) and `@indirect` dispatch tables (`VkWorldPresenter`, `VkFrameRenderer`, `VkChain`). Offline Slang-to-SPIR-V recipes (`floki shader-plan` / `floki shader-audit`) are compiled out-of-band by [scripts/compile_slang.blood](scripts/compile_slang.blood) and verified against pinned reflections and SPIR-V modules.
- **macOS Apple Silicon (AppKit, Metal 3.1 TBDR, VideoToolbox, AudioToolbox):** `floki_gpu` drives native Pure Blood AppKit/`CAMetalLayer` + memoryless TBDR presentation (`AppleWorldPresenter`), Metal 3 rendering (`apple_probe.Renderer`), shared IOSurface BGRA and zero-copy `420v` NV12 VideoToolbox H.264/HEVC encoding (`apple_probe.FrameEncoder`, `AppleNv12Target`), Metal shared events and GPU counter timestamps, and AudioToolbox `AudioQueue` output via typed Objective-C message sends.

### Zero Native Source Files Policy

All 12 historical C, Objective-C, header, HLSL, and Slang source files were retired from Git after completing the 107-case parity verification across Vulkan (41), D3D12 (33), and Metal (33). See [docs/source-boundary.md](docs/source-boundary.md). Every commit is gated to maintain `only_blood_sources: true` and `native_source_files: []`. Hardware execution across all backends requires explicit `--enable-hardware` opt-in.

## Continuous Verification Gates

Run the workspace gates from the repository root after `blood pkg fetch`:

```sh
blood --frozen check
blood --frozen --read-only-store lint --json
blood --frozen --read-only-store build floki_cli.main --dev -o floki
blood --frozen --read-only-store map --deps --limit 100000 --json > map.json
./floki check-dag map.json
./floki check-arch
git ls-tree -r --full-tree HEAD > tree.txt
./floki audit-source tree.txt
./floki check-standards tree.txt
```

See [AGENTS.md](AGENTS.md), [README.md](README.md), [pkg/cli/README.md](pkg/cli/README.md), [docs/source-boundary.md](docs/source-boundary.md), and [docs/adr/0002-unified-game-cinema-companion.md](docs/adr/0002-unified-game-cinema-companion.md) for contributor rules, command references, and ADR history.
