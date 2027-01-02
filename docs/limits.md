# Floki Limits and Known Gaps

Floki has 50 [workspace packages](../workspace.blood) on Blood 0.0.30 (40 `caps: []` libraries, 2 `.Fs/.Stdio` packages, 6 `.Fs/.Stdio/.Env` hosts, and 2 loopback-network hosts), enforced by 213 direct DAG grants, 19 negative controls, 59 source-audit pins, and 23 locked official Blood packages. This guide separates library support, recorded outputs, and the platform facilities a host must supply. See [ADR 0001](adr/0001-coupled-pure-blood-cinema-architecture.md), [ADR 0002](adr/0002-unified-game-cinema-companion.md), [ADR 0007](adr/0007-game-pipeline.md), and [ADR 0008](adr/0008-film-runtime-show-boundary.md) for design history.

## 1. Pure Blood Source Boundary (Shipped: `only_blood_sources: true`)

- **Zero native or shader source files remain** in Git (`native_source_files == 0`, `only_blood_sources: true` in `floki audit-source`). All 12 historical C/Objective-C/HLSL/Slang boundary files were retired after completing 107/107 parity across Vulkan (41), D3D12 (33), and Apple Metal (33).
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
  - `pkg/ink`, `pkg/film`, `pkg/film_show`, `pkg/color`, `pkg/denoise`, `pkg/pass`, `pkg/internal/mtl`, `pkg/metal`, `pkg/film_pass`, `pkg/film_metal`, `pkg/film_gpu`, and `pkg/title`: retained vector drawing and surface bindings; show-neutral film contracts, schedules, cache schema 2, parity, and five-scene benchmark specs; `FilmShow` direction seam and exact rational shutter clocks; linear RGB/XYZ, AgX/ACES views, HDR transfer, gamut compression, color config and `.cube`/`.spi1d` LUT codecs; AOV-guided CPU denoise; typed Metal/D3D12 film passes (`CompiledScene` + 3D visibility + camera feeds); and pure game title plans, actions, traces, scenes, and bundle verification.
- **Shipped as host packages:**
  - `pkg/verify` and `pkg/film_host` (`caps: [.Fs, .Stdio]`): framing/motion/provenance/ABBA/decoded-pair verification and the one-binary film runtime (`--lint`, `--params`, `--dump-layout`, Windows DXR capture with `--cache`/`--resume`, Windows NVENC MOV delivery, and offline verification).
  - `pkg/player` and `pkg/host` (`caps: [.Fs, .Stdio, .Env]`): deterministic 240 Hz game player (terminal, agent protocol 2, WASI Preview 1, ARM64 native bridge, desktop asset bindings) and generic title host runtime (`TitleRuntime`, `DesktopHost`, HUD packets, audio ring, `.fpak` loader).
  - `pkg/companion` (`caps: [.Fs, .Stdio, .Env, .Net, .Clock, .Random, .Scheduler, .Process]`): RFC 9112 loopback `127.0.0.1` HTTP/1.1 + SSE with versioned `/v1/session` and `/v1/s/{session}/...` routes, including `/v1/s/{session}/control` and `/v1/s/{session}/events`, an authenticated dark-mode live web inspector, SHA-256 pin ledger, BLAKE3 hot-reload contract, and `floki daemon --preview`. TLS and grants use the `tls.Tls` and `crypto.Crypto` capabilities through the `tls.Unaudited` and `crypto.Unaudited` layers.
  - `pkg/desktop` + `pkg/gpu/desktop`: Preserves Tide Tower right-drag mode while adding Win64 `WM_INPUT` raw FPS mouse lock, `MicCapture` stealth RMS/dBFS alerts, and `Win32Dxgi`/`MacOsMetal`/`LinuxWaylandX11` cross-OS host contracts.
  - `pkg/steam` & `pkg/mobile_web`: `@indirect` 24-symbol Valve `steam_api_flat.h` loader + SteamPipe `.vdf` generator (`floki steam vdf`), 9 export targets (`Windows`, `macOS`, `Linux/Steam Deck`, `iOS`, `Android`, `Web WASM`, NDA-clean `ConsoleHost` HAL), real `wasm32-unknown-unknown` cdylib export, and `floki export`.
- **Remaining integration gaps:**
  - **Film host capture and delivery are Windows DXR/NVENC only:** `pkg/film_host` runs DXR capture and NVENC MOV delivery on Windows x64; Apple silicon `pkg/film_metal` renders verified standalone multi-exposure HD takes and AudioToolbox runs on macOS, but Metal capture and VideoToolbox delivery are not yet wired into `floki_film_host`. `floki film remux` converts approved AVC MOV masters to fast-start AAC MP4 offline for whole frame rates dividing 48,000 (NTSC fractional rates and HEVC masters are rejected).
  - **Film SDK build stages a pinned Git checkout:** Blood 0.0.30 restricts `std.Unsafe` to local FFI packages, so `floki film check` and `floki film build` clone the CLI's pinned SDK revision from GitHub into a temporary workspace and require network access.
  - **Game viewer device modes are Windows D3D11/WASAPI:** `floki game view --inspect` and terminal/agent/replay commands run cross-platform on CPU, while `--readback`, `--audio-preview`, `--probe-av`, and `--window --audio` require Windows; interactive Tide Tower likewise still uses D3D11 instanced boxes rather than driving `pkg/sim_core`, `pkg/deformable`, `pkg/rigid`, `pkg/continuum`, and `BlasRefitPlanner` through a native D3D12/Vulkan/Metal Visibility Buffer FrameGraph swapchain.
  - **Film study physics remain reduced models:** [Spindrift](spindrift.md) uses a 1D shore-normal transect with one-way spray/bubble sampling and single-scattering air volume; [Cinder](cinder.md) uses a reduced parcel combustion model; [Patina](patina.md) uses analytical capillary drop spreading.
  - **`pkg/physics` existing solvers remain:** `RoomEffects` and ABI 1 serialized world preflight still route through `pkg/physics` rather than full GPU-coupled `pkg/sim_core` pipelines.

## 3. Runtime and verification coverage

The [seven executable recordings](../pkg/cli/README.md#record-a-decision-and-replay-both-outcomes) replay the original and alternate decisions, including checkpoint restoration. The [showcases](showcase.md) photograph the primary routes. A deterministic replay supplies no evidence about live network latency, headset tracking or desktop frame rate. Verification uses the current editorial policy with no tension-cue quota and no `--profile` flag.

- [Terrain](../pkg/terrain/README.md), [vehicles](../pkg/vehicle/README.md) and [effects](../pkg/vfx/README.md) have separate simulation and rendering paths. See the [device matrix](benchmarks.md) for the exact cases tested on physical hardware.
- [Netcode](../pkg/netcode/README.md) accepts datagrams and encoded voice packets from its host. The host supplies transport, capture, encoding and decoding. The co-op example simulates loss and reordering locally.
- [Scripting](../pkg/scripting/README.md) runs inside its declared capabilities. [Ink](../pkg/ink/README.md) binds paths to fitted surfaces. The host supplies the graphics device.
- The [OpenXR host](../pkg/xr/README.md) targets Windows x64 with an application-supplied D3D11 renderer and a compatible runtime. The two co-op views use ordinary cameras. They do not measure headset performance.
- The [internal candidate audit](candidate.md) requires independent comparisons, rollback evidence and private platform access. A source release or a successful CI preflight cannot authorize an installation, a store upload or an external service purchase.

## 4. Hardware, GPU Backend, and Toolchain Boundaries

- **Explicit hardware opt-in required:** All GPU execution (`device-probe`, `device-query`, `device-compute`, `device-encode`, `direct-compute run`, `study render/print-check/export`, `showcase capture/export`, `rainlight render`, `sun-check`, `vk-frame render/stream`, `dx-frame capture`, `film --still/--stills/--preview/--crop/--pick/--render`) is disabled by default and requires `--enable-hardware <adapter>` in a fresh disposable process. Unresolved GPU fence retirement (`retained_in_flight` / `WorkerUnproven`) requires exiting the process immediately rather than retrying in-process.
- **Platform-specific GPU availability:**
  - **Windows x64:** Supports D3D12/DXR 1.1 (feature level 12.0, `ID3D12Device5`, DXR Tier 1.1+, SM 6.6+), DirectCompute (SM 6.6), discrete Vulkan 1.4 compute/ray queries, NVIDIA NVENC dual-codec MOV export, and the D3D11/WASAPI Tide Tower desktop player.
  - **macOS (Apple silicon, macOS 15+):** Supports Pure Blood Metal 3 and VideoToolbox probes, queries, rendering, and encoding. Intel macOS is cross-compile only.
  - **Linux x86-64:** CPU verification, CLI audits, and offline shader planning/auditing; native Linux Vulkan/Wayland desktop windowing is tracked in Phase G3.
- **External shader compiler required for hardware runs:** The CLI does not launch shader compilers. Its Process grant covers the upstream HTTP manifests. Compiling emitted Slang plans to DXIL, SPIR-V, or MSL requires external `slangc` (and `dxv`/`dxc` on Windows for DXIL) installed on the build host, followed by offline `floki shader-audit` / `floki direct-compute audit` / `floki study shaders`.

## 5. Serialized World JSON, Agent Session, and DCC Interchange Limits

- **No Blender, Maya, or Houdini drop-in plugin:** Exchange with external tools uses explicit files: GLB, the [Floki USDA profile](interop.md), OpenVDB, mixed-precision OpenEXR, RGBA8 PNG, 24-bit WAV, and MOV.
- **ABI 1 JSON world bounds:** Serialized world JSON carries ABI 1 fields and cannot express every procedural Blood API binding. World manifests containing `cloth`, `hair`, `contact`, or `fracture` directives exit `1` during `preflight_directives` until bound from Blood code.
- **Agent session and MCP budgets (`docs/agent-session.md`):**
  - 1 MiB limit on source world JSON, canonical JSON, each JSON-RPC line, tool argument object, response payload, and journal request history.
  - Scene bounds: at most 64 sets, 64 parts, 1,024 shots, 24 hours per part, 128 lights per set, 128 actors per shot, and 8,192 combined prop and decal slots.
  - Live editing covers 6 numeric paths (`/exposure`, light intensity, `focal_mm`, `roll_deg`, `/style/gouache`, `/style/paper_contrast`) and a bounded 32 KiB assignment-only Psychoscript subset.
  - Session caps: 256 changes per edit, 8 immutable snapshots, 512 committed writes, 256 frames per CPU sampling job (2,048 planned frames per session), and 4,096 tool calls per stdio MCP connection. MCP serves only protocol 2026-07-28 with per-request metadata.
  - `floki_inspect` uses a CPU bounding-box and room-slab ray proxy; `floki_clearance` uses bounding spheres.
- **Current formats only:** frame packets use the 48-byte v2 record, Tide saves use schema 2, runtime speech uses `visemeSchema` 2 and canonical EXR decoding requires an explicit ACEScg profile. Explicit offline helpers (`migrate_visemes`, `decode_ap1_offline`) are separate from runtime defaults.
- **Offline bridges only:** `floki studio` and `floki forge` (Roblox Studio bridge) operate strictly offline without network requests or publishing permissions. `floki steam` assembles and verifies local packages offline without launching executables or establishing Steam licenses.

## 6. Toolchain and Cryptographic Caveats

- **Blood 0.0.30 pre-alpha status:** Blood `0.0.30` makes no backwards-compatibility guarantee before `1.0`. TLS operations need the `tls.Tls` capability and cryptographic operations need `crypto.Crypto`; Floki supplies the pre-alpha `tls.Unaudited` and `crypto.Unaudited` layers. Its `std.crypto` (SHA-256) and `std.hash` (BLAKE3) implementations are unaudited and are not certified for adversarial cryptographic security. Floki receipts and SHA-256/BLAKE3 pins catch accidental drift and corruption; authentication of binaries, operators, devices, and original media remains the host's responsibility.
