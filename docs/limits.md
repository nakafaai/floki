# Floki Limits and Known Gaps

This document states what Floki ships and what remains open at the `8103f01` baseline (`only_blood_sources: true`, 29 workspace packages, Blood `0.0.26`). For the shipped four-phase cinema physics decomposition see [ADR 0001](adr/0001-coupled-pure-blood-cinema-architecture.md); for the unified game, cinema, live companion, and all-genre architecture (Phases G0 through G10) see [ADR 0002](adr/0002-unified-game-cinema-companion.md).

## 1. Pure Blood Source Boundary (Shipped: `only_blood_sources: true`)

- **Zero native or shader source files remain** in Git (`legacy_files == 0`, `only_blood_sources: true` in `floki audit-source`). All 12 historical C/Objective-C/HLSL/Slang boundary files were retired after completing 107/107 parity across Vulkan (41), D3D12 (33), and Apple Metal (33).
- **OS dynamic linkage boundary:** `pkg/gpu` links only OS system libraries (`kernel32` on Windows; `objc` and Apple frameworks on macOS) and reviewed `@indirect` / callback symbols with zero compiled C or Objective-C sources. See [docs/source-boundary.md](source-boundary.md).

## 2. Physics, Cache, and Scene Libraries: Shipped vs Runtime Integration Gaps

All Phase 2 through Phase 4 Pure Blood libraries from [ADR 0001](adr/0001-coupled-pure-blood-cinema-architecture.md) have landed as `caps: []` workspace packages with CPU verification suites and offline C11/HLSL/Metal shader generation:

- **Shipped as verified `caps: []` Layer 0-4 libraries (`8103f01`):**
  - `pkg/math`: Double-precision and GPU `f32` AAA mathematical core (`Mat3`, equilibrated `Mat4.inverse`, scaled Jacobi 3x3 SVD and polar decomposition, `DualQuat`, Reversed-Z infinite `Frustum`, `Obb`, `Triangle`, scale-normalized `GJK+EPA`, three-tier exact `orient2d`/`orient3d`, splines, Morton 3D, Halton/Owen-scrambled Sobol, `So3`/`Se3`, 3D `PGA`, and sparse CSR `PCG`).
  - `pkg/sim_core`: 240 Hz multi-physics bus, sparse 8x8x8 Brick SDF Atlas, Swept-CCD BVH, logarithmic IPC barrier primitives, conservative two-way `CouplingLedger`, and `@budget` checks.
  - `pkg/cache`: `.ftake` v1 BLAKE3 content-addressed tick container, chunked `.fpak` v1 streaming asset container, zero-copy take branching, zero-solver `inspect_bytes()`, and multi-GPU shard planning.
  - `pkg/assets`: Quantized meshlet codec (`<= 256` vertices/triangles, `< 5` bpv on smooth grids, backface normal cones, C11/HLSL/Metal ABI), KTX2/Basis `ETC1S`/`UASTC` parser/transcoder descriptor ABI, and deterministic SDF/PBR `.fpcg` procedural room/material graphs.
  - `pkg/deformable`: Dual-mode `cloth_xpbd` + Barrier-IPC anti-interpenetration cloth and tearing, Neo-Hookean tetrahedral soft bodies, and Cosserat rod hair/fur.
  - `pkg/rigid`: Broadphase/island sleeping, SI/XPBD joints, bonded stress-tensor fracture, and debris contact emission aligned to 48 kHz audio.
  - `pkg/continuum`: Sparse 8x8x8 APIC/FLIP liquid, MLS-MPM snow/mud/sand, and sparse Pyro combustion with `CouplingLedger` exchange.
  - `pkg/graph`: Generic SoA Archetype `WorldEcs` with Flecs-style non-fragmenting `RelIndex`, atomic `StableId`-sorted `WorldCommandBuffer`, exact `WorldAffineMm` 3x3 propagation, Large World Coordinates (`i64` mm) `WorldPartition` streaming, `BlasRefitPlanner`, and `HierarchicalInstanceWorld` verified at 10,000,000 procedural instances.
  - `pkg/render` + `pkg/gpu`: Declarative `FrameGraph` DAG planner with dead-pass culling, barrier synthesis, and `>= 40%` transient VRAM heap aliasing; 32-bit Visibility Buffer + conservative Hi-Z + WickedEngine-style `LookBin` dispatch across Photoreal OpenPBR, Retro VHS Horror, and Soot Storybook Cel (`XeGTAO` + OKLCH); 3D Radiance Cascades GI; 16384x16384 LRU Virtual Shadow Maps; YCoCg variance-clipped TSR; plus Pure Blood HLSL (`cs_6_0`/`cs_6_6`) and Metal 3 VisBuf compute shaders.
  - `pkg/game`, `pkg/narrative`, `pkg/hud`: FPS/TPS controller, raycast interaction, `Area3D` triggers, stealth AI, BLAKE3 save/replay; Ink/Yarn-style branching `StoryDirector` + BCP-47/CLDR/RTL `i18n`; DPI flex HUD layout, GPU draw lists, MSDF text, CVD Machado/Vienot accessibility, and diegetic widgets.
  - `pkg/engine2d` and `pkg/ai_nav`: Box2D v3 Soft Step 2D physics, chunked tilemap/Wang blob auto-tiling, 2D skeletal IK/LBS, and 2D Radiance Cascades GI; Recast/Detour NavMesh + HPA*, RVO2/ORCA crowd avoidance, 10k-unit RTS Flow Fields, and Blackboard/BT/GOAP/HTN/Utility AI/Smart Objects/Perception.
- **Shipped as Layer 5 host packages (`8103f01`):**
  - `pkg/companion` (`caps: [.Fs, .Stdio, .Env, .Net]`): RFC 9112 loopback `127.0.0.1` HTTP/1.1 + SSE + 14 JSON-RPC 2.0 methods, dark-mode `440px` live web inspector, SHA-256 pin ledger, BLAKE3 hot-reload contract, and `floki daemon --preview`.
  - `pkg/desktop` + `pkg/gpu/desktop`: Preserves Tide Tower right-drag mode while adding Win64 `WM_INPUT` raw FPS mouse lock, `MicCapture` stealth RMS/dBFS alerts, and `Win32Dxgi`/`MacOsMetal`/`LinuxWaylandX11` cross-OS host contracts.
  - `pkg/steam` & `pkg/mobile_web`: `@indirect` 24-symbol Valve `steam_api_flat.h` loader + SteamPipe `.vdf` generator (`floki steam vdf`), 9 export targets (`Windows`, `macOS`, `Linux/Steam Deck`, `iOS`, `Android`, `Web WASM`, NDA-clean `ConsoleHost` HAL), real `wasm32-unknown-unknown` cdylib export, and `floki export`.
- **Remaining integration gaps (tracked in ADR 0002 Phases G6 and G8-G10):**
  - **Tide Tower desktop runtime still uses D3D11 instanced boxes:** The Tide Tower interactive window has not yet been switched over to drive `pkg/sim_core`, `pkg/deformable`, `pkg/rigid`, `pkg/continuum`, and `BlasRefitPlanner` live through a native D3D12/Vulkan/Metal Visibility Buffer FrameGraph swapchain.
  - **Film study physics remain reduced models:** [Spindrift](spindrift.md) uses a 1D shore-normal transect with one-way spray/bubble sampling and single-scattering air volume; [Cinder](cinder.md) uses a reduced parcel combustion model; [Patina](patina.md) uses analytical capillary drop spreading.
  - **`pkg/physics` legacy solvers remain:** `RoomEffects` and ABI 1 serialized world preflight still route through `pkg/physics` rather than full GPU-coupled `pkg/sim_core` pipelines.

## 3. Remaining Roadmap Phases (Tracked in ADR 0002 G6 and G8-G10)

The following capabilities from [ADR 0002](adr/0002-unified-game-cinema-companion.md) remain in progress beyond `8103f01`:

- **Phase G6 Dual Proofs and Formal Hardware Benchmarks:** End-to-end playable psychological horror vertical slice (`< 50 MB` build, `120+ FPS` RTX 4070 Ti proof, live Companion Web Inspector capture, Web WASM bundle proof, offline Steam pack), 10M-instance World Partition + Visibility Buffer benchmark, and formal idle `Rainlight` ABBA measurement (`0/48` legs; requires an idle Windows reference host with `CPU <= 15%` and `GPU <= 10%`).
- **Phase G8 Open-World Expansion (`pkg/terrain`, `pkg/vehicle`, `pkg/vfx`):** CDLOD heightfield + voxel caves + hydraulic/thermal erosion + foliage + FFT ocean + Hillaire atmospheric sky/clouds; Pacejka combined-slip vehicle/aircraft/marine dynamics; GPU compute particles/ribbons/decals colliding with Depth Buffer and Brick SDF Atlas.
- **Phase G9 Multiplayer, Scripting, and Cross-Package AAA Upgrades (`pkg/netcode`, `pkg/scripting`):** Authoritative client-server + GGPO rollback + RTS lockstep netcode; sandboxed WASM/bytecode UGC scripting; Motion Matching/FABRIK in `pkg/rig`; DSP/HRTF/adaptive music in `pkg/audio`; FastCDC binary delta patching in `pkg/cache`; CPU/GPU frame profiler in `pkg/verify`.
- **Phase G10 Spatial XR and 7-Genre Proof Suite (`pkg/xr`):** Layer 5 OpenXR 1.1 `@indirect` `openxr_loader` (instanced stereo, foveation, hand tracking, haptics) and unified 7-genre executable proof suite.
- **External Distribution Holds:** Live Steam Store uploads and paid external service spend remain held for explicit owner authorization.

## 4. Hardware, GPU Backend, and Toolchain Boundaries

- **Explicit hardware opt-in required:** All GPU execution (`device-probe`, `device-query`, `device-compute`, `device-encode`, `direct-compute run`, `study render/print-check/export`, `rainlight render`, `sun-check`, `vk-frame render/stream`, `dx-frame capture`) is disabled by default and requires `--enable-hardware <adapter>` in a fresh disposable process. Unresolved GPU fence retirement (`retained_in_flight` / `WorkerUnproven`) requires exiting the process immediately rather than retrying in-process.
- **Platform-specific GPU availability:**
  - **Windows x64:** Supports D3D12/DXR 1.1 (feature level 12.0, `ID3D12Device5`, DXR Tier 1.1+, SM 6.6+), DirectCompute (SM 6.6), discrete Vulkan 1.4 compute/ray queries, NVIDIA NVENC dual-codec MOV export, and the D3D11/WASAPI Tide Tower desktop player.
  - **macOS (Apple silicon, macOS 15+):** Supports Pure Blood Metal 3 and VideoToolbox probes, queries, rendering, and encoding. Intel macOS is cross-compile only.
  - **Linux x86-64:** CPU verification, CLI audits, and offline shader planning/auditing; native Linux Vulkan/Wayland desktop windowing is tracked in Phase G3.
- **External shader compiler required for hardware runs:** `pkg/cli` declares zero process-spawning capability. Compiling emitted Slang plans to DXIL, SPIR-V, or MSL requires external `slangc` (and `dxv`/`dxc` on Windows for DXIL) installed on the build host, followed by offline `floki shader-audit` / `floki direct-compute audit` / `floki study shaders`.

## 5. Serialized World JSON, Agent Session, and DCC Interchange Limits

- **No Blender, Maya, or Houdini drop-in plugin:** Exchange with external tools uses explicit files: GLB, the [Floki USDA profile](interop.md), OpenVDB, mixed-precision OpenEXR, RGBA8 PNG, 24-bit WAV, and MOV.
- **ABI 1 JSON world bounds:** Serialized world JSON carries ABI 1 fields and cannot express every procedural Blood API binding. World manifests containing `cloth`, `hair`, `contact`, or `fracture` directives exit `1` during `preflight_directives` until bound from Blood code.
- **Agent session and MCP budgets (`docs/agent-session.md`):**
  - 1 MiB limit on source world JSON, canonical JSON, each JSON-RPC line, tool argument object, response payload, and journal request history.
  - Scene bounds: at most 64 sets, 64 parts, 1,024 shots, 24 hours per part, 128 lights per set, 128 actors per shot, and 8,192 combined prop and decal slots.
  - Live editing covers 6 numeric paths (`/exposure`, light intensity, `focal_mm`, `roll_deg`, `/style/gouache`, `/style/paper_contrast`) and a bounded 32 KiB assignment-only Psychoscript subset.
  - Session caps: 256 changes per edit, 8 immutable snapshots, 512 committed writes, 256 frames per CPU sampling job (2,048 planned frames per session), and 4,096 tool calls per stdio MCP connection.
  - `floki_inspect` uses a CPU bounding-box and room-slab ray proxy; `floki_clearance` uses bounding spheres.
- **Offline bridges only:** `floki studio` and `floki forge` (Roblox Studio bridge) operate strictly offline without network requests or publishing permissions. `floki steam` assembles and verifies local packages offline without launching executables or establishing Steam licenses.

## 6. Toolchain and Cryptographic Caveats

- **Blood 0.0.26 pre-alpha status:** Blood `0.0.26` makes no backwards-compatibility guarantee before `1.0`. Its `std.crypto` (SHA-256) and `std.hash` (BLAKE3) implementations are unaudited and are not certified for adversarial cryptographic security. Floki receipts and SHA-256/BLAKE3 pins catch accidental drift and corruption; authentication of binaries, operators, devices, and original media remains the host's responsibility.
