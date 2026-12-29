# Floki Limits and Known Gaps

This document states what Floki ships and cannot do today at the `714e91a` baseline (`only_blood_sources: true`, 20 workspace packages, Blood `0.0.26`). For the shipped four-phase cinema physics decomposition see [ADR 0001](adr/0001-coupled-pure-blood-cinema-architecture.md); for the active unified game, cinema, and live companion expansion (Phases G0 through G6) see [ADR 0002](adr/0002-unified-game-cinema-companion.md).

## 1. Pure Blood Source Boundary (Shipped: `only_blood_sources: true`)

- **Zero native or shader source files remain** in Git (`legacy_files == 0`, `only_blood_sources: true` in `floki audit-source`). All 12 historical C/Objective-C/HLSL/Slang boundary files were retired after completing 107/107 parity across Vulkan (41), D3D12 (33), and Apple Metal (33).
- **OS dynamic linkage boundary:** `pkg/gpu` links only OS system libraries (`kernel32` on Windows; `objc` and Apple frameworks on macOS) and reviewed `@indirect` / callback symbols with zero compiled C or Objective-C sources. See [docs/source-boundary.md](source-boundary.md).

## 2. Physics, Cache, and Scene Libraries: Shipped vs Runtime Integration Gaps

All Phase 2 through Phase 4 Pure Blood libraries from [ADR 0001](adr/0001-coupled-pure-blood-cinema-architecture.md) have landed as `caps: []` workspace packages with CPU verification suites and offline C11/HLSL/Metal shader generation:

- **Shipped as verified `caps: []` libraries (`714e91a`):**
  - `pkg/sim_core`: 240 Hz multi-physics bus, sparse 8x8x8 Brick SDF Atlas, Swept-CCD BVH, logarithmic IPC barrier primitives, conservative two-way `CouplingLedger`, and `@budget` checks.
  - `pkg/cache`: `.ftake` v1 BLAKE3 content-addressed tick container, zero-copy take branching, zero-solver `inspect_bytes()`, and multi-GPU shard planning.
  - `pkg/deformable`: Dual-mode `cloth_xpbd` + Barrier-IPC anti-interpenetration cloth and tearing, Neo-Hookean tetrahedral soft bodies, and Cosserat rod hair/fur.
  - `pkg/rigid`: Broadphase/island sleeping, SI/XPBD joints, bonded stress-tensor fracture, and debris contact emission aligned to 48 kHz audio.
  - `pkg/continuum`: Sparse 8x8x8 APIC/FLIP liquid, MLS-MPM snow/mud/sand, and sparse Pyro combustion with `CouplingLedger` exchange.
  - `pkg/graph`: `BlasRefitPlanner` (`blas_refit.blood`) for zero-copy VRAM refit schedules and `HierarchicalInstanceWorld` (`instancing.blood`) verified at 10,000,000 procedural instances in bounded CPU memory.
- **Remaining integration gaps (tracked in ADR 0002 Phases G1-G6):**
  - **Not yet wired end-to-end into the real-time interactive renderer:** The Tide Tower desktop player still renders via its D3D11 instanced box path rather than driving `pkg/sim_core`, `pkg/deformable`, `pkg/rigid`, `pkg/continuum`, and `BlasRefitPlanner` live inside a real-time D3D12/Vulkan/Metal Visibility Buffer FrameGraph (tracked in **Phase G2B**).
  - **Film study physics remain reduced models:** [Spindrift](spindrift.md) uses a 1D shore-normal transect with one-way spray/bubble sampling and single-scattering air volume; [Cinder](cinder.md) uses a reduced parcel combustion model; [Patina](patina.md) uses analytical capillary drop spreading.
  - **`pkg/physics` legacy solvers remain:** `RoomEffects` and ABI 1 serialized world preflight still route through `pkg/physics` rather than full GPU-coupled `pkg/sim_core` pipelines.

## 3. Game Engine, Live Companion, and Multi-Platform Gaps (Tracked in ADR 0002 G1-G6)

The following capabilities from [ADR 0002](adr/0002-unified-game-cinema-companion.md) are **not yet shipped** at `714e91a`:

- **No Live Companion (`pkg/companion`, Phase G1):** `floki daemon --stdio` is headless only; there is no `floki daemon --preview` native GPU viewport, local `127.0.0.1` Blood `pkg/http` web inspector, live frame-stepping RPC, one-click `pin_feedback`, or `--export-rt`/`--emit dylib` hot-reload host yet.
- **No tiny-footprint asset/PCG pipeline (`pkg/assets` + `.fpak`, Phase G2A):** There is no quantized meshlet codec (`< 5` bpv), KTX2/Basis `ETC1S`/`UASTC` parser/descriptor ABI, procedural SDF/PBR operator graph, or chunked `.fpak` asset pack yet.
- **No unified 32-bit Visibility Buffer + Material Binning FrameGraph (`pkg/render` + `pkg/gpu`, Phase G2B):** Photoreal OpenPBR/ReSTIR, Retro VHS/CRT Horror, Soot Storybook Cel/XeGTAO, and offline path tracing do not yet share a unified FrameGraph DAG with transient VRAM heap aliasing and `LookBin` dispatch.
- **Tide-specific ECS and desktop input (`pkg/graph` + `pkg/desktop`, Phase G3):** `pkg/graph/game_ecs.blood` hardcodes Tide Tower `GameKind` variants and lacks Flecs-style non-fragmenting `RelIndex` relationships and World Partition cell streaming; `pkg/gpu/desktop/input.blood` uses right-mouse drag instead of raw `WM_INPUT` FPS mouse lock, lacks microphone amplitude stealth capture, and does not yet host native macOS Metal or Linux/Steam Deck Wayland/X11 windows.
- **No general gameplay, branching narrative, or diegetic HUD libraries (`pkg/game`, `pkg/narrative`, `pkg/hud`, Phase G4):** FPS/TPS interaction controllers, `Area3D` trigger volumes, AI stalker sight/hearing/stealth, declarative branching dialogue graphs, and GPU-ready 2D/diegetic UI (menus, subtitles, SMS phone, CCTV) are not shipped yet.
- **No live Steamworks Flat C API provider or mobile/web export host (`pkg/steam`, `pkg/mobile_web`, `floki export`, Phase G5):** `floki_verify.SteamClient` has only an in-memory test provider (no live `@indirect` calls into `steam_api64.dll` / `libsteam_api.*`), and there is no unified `floki export <target>` for iOS, Android, Web WASM/WebGPU, or Console HAL seam yet.
- **No playable episodic horror vertical slice or formal idle Rainlight ABBA evidence yet (Phase G6):** Formal `Rainlight` ABBA measurement (`0/48` legs) requires an idle Windows reference host (`CPU <= 15%`, `GPU <= 10%`); public GitHub Releases and live Steam uploads remain held for explicit owner authorization.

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
