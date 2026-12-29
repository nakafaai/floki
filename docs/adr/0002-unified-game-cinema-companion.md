# ADR 0002: Unified Game, Cinema, and Live Companion Architecture (27-Package Forever DAG)

Floki expands from its 20-package `714e91a` baseline (`only_blood_sources: true`, Blood `0.0.26`) into a permanent 6-layer, 27-package, 100% Pure Blood engine serving offline VFX cinema, stylized episodic horror games, and photoreal open-world AAA games from one shared scene, simulation, visibility, and asset pipeline. We lock this 27-package DAG contract and its capability boundaries now so Phases G1 through G6 can execute in parallel across disjoint packages without rewriting the core or breaking downstream `package.lock` consumers such as `nakafaai/studio`.

## Context: Verified Live Baseline at `714e91a`

All four phases of [ADR 0001](0001-coupled-pure-blood-cinema-architecture.md) and the Blood `0.0.26` migration have landed on `origin/main` (`714e91a`):

| Metric | Live baseline (`714e91a`) | Authoritative source |
| --- | --- | --- |
| Blood toolchain | `0.0.26` (zero legacy syntax across all 7 rewrite passes) | [workspace.blood](../../workspace.blood), [ci.yml](../../.github/workflows/ci.yml) |
| Workspace packages | 20 strict DAG members (`67` direct grants) | [dag.blood](../../pkg/cli/dag.blood) |
| Zero-capability libraries (`caps: []`) | 18 of 20 packages (`pkg/gpu` links only OS libs/reviewed `@indirect`) | [dag_manifest.blood](../../pkg/cli/dag_manifest.blood), [source-boundary.md](../source-boundary.md) |
| Host entry packages | 2 (`pkg/cli`, `pkg/desktop`, capped to `.Fs`, `.Stdio`, `.Env`) | [dag_manifest.blood](../../pkg/cli/dag_manifest.blood) |
| Committed `.blood` files | 1,335 (`only_blood_sources: true`, `legacy_files: []`, 0 native files) | [source_audit.blood](../../pkg/cli/source_audit.blood) |
| Coupled physics & cache libraries | `sim_core`, `cache` (`.ftake`), `deformable`, `rigid`, `continuum`, `blas_refit`, `instancing` | [ADR 0001](0001-coupled-pure-blood-cinema-architecture.md) |
| Existing interactive foundation | `i64` millimetre coordinates (+-9.2B km), 60/240 Hz clocks, Win32/DXGI desktop player, `SteamClient` contract + `floki steam` offline CLI | [game_ecs.blood](../../pkg/graph/game_ecs.blood), [steam_client.blood](../../pkg/verify/steam_client.blood) |

Four architectural gaps prevent Floki from shipping general-purpose stylized and AAA games alongside cinema VFX from one codebase:

1. **No real-time Live Companion:** `floki daemon --stdio` is headless. Human directors and players cannot watch AI edits live at 60-120 FPS in a native GPU viewport alongside a local browser inspector, frame stepper, and one-click spatial pin feedback.
2. **No unified multi-style GPU Visibility Buffer or KB-MB asset pipeline:** Desktop play still uses a D3D11 Tide Tower box path rather than a Frostbite-style FrameGraph with a 32-bit Visibility Buffer (`4 B/px`) and Material Binning serving Photoreal OpenPBR/ReSTIR, Retro VHS/CRT Horror, Soot Storybook Cel/XeGTAO, and Offline Cinema Path Tracing from one scene graph. There is also no meshlet bit-packed codec (`< 5` bits/vertex), KTX2 supercompressed texture ABI, procedural SDF/PBR synthesis graph, or chunked `.fpak` asset container.
3. **Tide-specific ECS and desktop input:** `pkg/graph/game_ecs.blood` hardcodes `GameKind` variants for Tide Tower without Flecs-style non-fragmenting parent-child relationships or World Partition cell streaming; `pkg/gpu/desktop/input.blood` uses right-mouse drag rather than raw FPS `WM_INPUT` mouse lock, microphone stealth capture, and cross-OS window host contracts.
4. **No general gameplay, narrative, HUD, live Steam Flat API, or multi-platform export host:** Building episodic horror or multi-platform games requires clean Layer 4 directors (`game`, `narrative`, `hud`) and Layer 5 thin hosts (`companion`, `steam` via Valve `steam_api_flat.h`, and `mobile_web` + Console HAL under `floki export <target>`).

## Decision: Permanent 6-Layer, 27-Package Pure Blood Forever DAG

Floki preserves all 20 existing packages and adds exactly 7 modular packages (`assets`, `game`, `narrative`, `hud`, `companion`, `steam`, `mobile_web`) in strict provider-first topological order.

### Layer & Capability Contract

- **Layers 0 through 4 + `pkg/verify` (22 packages):** MUST declare `caps: []` with zero host I/O, zero FFI, and zero `std.Unsafe` (except `pkg/gpu`, which remains the sole Layer 3 GPU driver boundary linking OS system libraries and reviewed `@indirect` / callback symbols with zero C/C++/ObjC/shader source files).
- **Layer 5 Thin Hosts (5 packages: `desktop`, `companion`, `steam`, `mobile_web`, `cli`):** Declare explicit minimal host capabilities in `package.blood`, enforced by `floki check-dag` and pinned by Git blob SHA-1 in `pkg/cli/source_audit.blood`. No workspace package may declare `.Process` (`scripts/compile_slang.blood` remains the sole standalone process-capable build helper).
- **100.00% Pure `.blood` invariant:** Zero `.c`, `.cc`, `.cpp`, `.h`, `.m`, `.mm`, `.hlsl`, `.metal`, `.slang`, `.rs`, `.py`, `.js`, or `.ts` source files may enter Git. `floki audit-source` MUST report `only_blood_sources: true` and `legacy_files: []` on every commit.
- **Downstream `package.lock` stability:** `pkg/visibility`, `pkg/cloth_xpbd`, `pkg/sim_core`, `pkg/deformable`, and existing `TideGame` public APIs stay backward-compatible for `nakafaai/studio` and all existing tests.

### Complete 27-Package Provider-First DAG Order

| # | Package | Layer | Host Caps | Status | Responsibility |
| ---: | --- | --- | --- | --- | --- |
| 1 | `pkg/core` | Layer 0 | `[]` | Live | `StableId`, rational 240 Hz / 48 kHz clocks, deterministic seeds, FFI scalar ABI |
| 2 | `pkg/math` | Layer 0 | `[]` | Live | `f64` cameras, SIMD/0-ULP vectors, matrices, quaternions, bounds |
| 3 | `pkg/visibility` | Layer 0 | `[]` | Live | Canonical 3D visibility ABI and GPU shaders (`nakafaai/studio` pinned) |
| 4 | `pkg/cloth_xpbd` | Layer 0 | `[]` | Live | Deterministic 0-ULP graph-colored GPU cloth XPBD (`nakafaai/studio` pinned) |
| 5 | `pkg/sim_core` | Layer 2 | `[]` | Live | Shared 240 Hz multi-physics bus, Brick SDF Atlas, Swept-CCD BVH, IPC barriers, momentum ledger |
| 6 | `pkg/cache` | Layer 0 | `[]` | Live + G2A | `.ftake` BLAKE3 simulation container + chunked `.fpak` streaming asset archive |
| 7 | `pkg/assets` | Layer 3 | `[]` | New (G2A) | Quantized meshlets (`< 5` bpv, cone cull), KTX2/Basis UASTC/ETC1S ABI, procedural SDF/PBR operator graph |
| 8 | `pkg/deformable` | Layer 2 | `[]` | Live | Dual-mode XPBD + Barrier-IPC cloth/tearing, Tet FEM soft body, Cosserat hair |
| 9 | `pkg/rigid` | Layer 2 | `[]` | Live | Sleeping islands, SI/XPBD joints, stress-tensor fracture, debris to 48 kHz Foley |
| 10 | `pkg/continuum` | Layer 2 | `[]` | Live | Sparse 8x8x8 APIC/FLIP liquid, MLS-MPM snow/mud/sand, sparse Pyro combustion |
| 11 | `pkg/graph` | Layer 1 | `[]` | Live + G3 | Generic SoA Archetype ECS, non-fragmenting `RelIndex`, `i64` mm World Partition, BLAS refit, 10M LOD |
| 12 | `pkg/physics` | Layer 2 | `[]` | Live | Swept contact, room fields, and cinema reduced physics solvers |
| 13 | `pkg/rig` | Layer 2 | `[]` | Live | Skeletal skinning, IK, sockets, morphology, facial visemes |
| 14 | `pkg/cinema` | Layer 4 | `[]` | Live | Dual-gate shot timeline, lens optics, linear compositing sequencer |
| 15 | `pkg/audio` | Layer 2 | `[]` | Live | 48 kHz spatial room acoustics, occlusion/transmission, mix, BS.1770-4 |
| 16 | `pkg/gpu` | Layer 3 | `[]` (OS FFI) | Live + G2B/G3 | Pure Blood D3D12/DXR, Vulkan 1.4, Metal 3, NVENC/VT, raw FPS `WM_INPUT` + cross-OS input |
| 17 | `pkg/render` | Layer 3 | `[]` | Live + G2B | FrameGraph DAG planner, 32-bit Visibility Buffer, Material Binning (`OpenPbr`/`RetroVhs`/`SootCel`), path tracer |
| 18 | `pkg/interop` | Layer 1 | `[]` | Live | GLB/glTF 2.0, Floki USDA profile, OpenVDB, EXR, PNG, WAV, MOV |
| 19 | `pkg/game` | Layer 4 | `[]` | New (G4) | FPS/TPS controller, raycast interact, `Area3D` triggers, AI stalker sight/hearing, mic stealth, save/replay |
| 20 | `pkg/narrative` | Layer 4 | `[]` | New (G4) | Declarative branching dialogue graph (knots/nodes, variables, typewriter, choices, `<<commands>>`, cuts) |
| 21 | `pkg/hud` | Layer 4 | `[]` | New (G4) | GPU-ready 2D and diegetic UI draw-list engine (menus, keybinds, subtitles, `[E]` prompts, SMS phone, CCTV) |
| 22 | `pkg/verify` | Layer 5 lib | `[]` | Live | Framing, motion, provenance, ABBA review, Steam package and `SteamClient` verification contracts |
| 23 | `pkg/desktop` | Layer 5 host | `[.Fs, .Stdio, .Env]` | Live + G3 | Win32 + macOS Metal + Linux/Steam Deck Wayland/X11 host, raw FPS capture, mic amplitude stealth |
| 24 | `pkg/companion` | Layer 5 host | `[.Fs, .Stdio, .Env, .Net, .Clock, .Random, .Scheduler]` | New (G1) | `floki daemon --preview`: local `127.0.0.1` Blood `pkg/http` JSON-RPC/SSE/WS dashboard, stepping, Pin-to-AI, dylib hot-reload |
| 25 | `pkg/steam` | Layer 5 host | `[.Fs, .Stdio, .Env]` (Steam `@indirect`) | New (G5) | Pure Blood `@indirect` FFI to `steam_api_flat.h` (`steam_api64.dll`/`libsteam_api.*`), `SteamClient` live provider, SteamPipe `.vdf` |
| 26 | `pkg/mobile_web` | Layer 5 host | `[.Fs, .Stdio, .Env]` | New (G5) | Multi-platform thin adapters (iOS Metal/`ui.ios`, Android Vulkan/`ui.android`, Web WASM/WebGPU/`ui.web`) + Console HAL seam |
| 27 | `pkg/cli` | Layer 5 host | `[.Fs, .Stdio, .Env]` (+ loopback companion opts) | Live + G1/G5 | Unified CLI, MCP stdio/preview daemon, `floki export <target>`, `floki steam`, workspace DAG/source/doc audits |

### Architecture Diagram: 6-Layer Forever DAG

```mermaid
flowchart TD
  subgraph L0["Layer 0: Deterministic Foundation (caps: empty)"]
    core["core"]
    math["math"]
    vis["visibility"]
    cloth["cloth_xpbd"]
    cache["cache (.ftake + .fpak)"]
  end

  subgraph L1["Layer 1: Universal World and Interop (caps: empty)"]
    graph["graph (SoA ECS, RelIndex, i64 mm LWC, 10M LOD)"]
    interop["interop (GLB, USDA, VDB, EXR, PNG, MOV)"]
  end

  subgraph L2["Layer 2: Coupled 240 Hz Physics, Rig and Audio (caps: empty)"]
    sim["sim_core"]
    solvers["deformable | rigid | continuum | physics"]
    rig["rig"]
    audio["audio"]
  end

  subgraph L3["Layer 3: Unified RenderGraph, Visibility Buffer and Tiny Assets"]
    assets["assets (Meshlets, KTX2, SDF/PBR PCG)"]
    gpu["gpu (D3D12, Vulkan 1.4, Metal 3, Input)"]
    render["render (FrameGraph, 32-bit VisBuf, LookBin)"]
  end

  subgraph L4["Layer 4: Cinema and Game Directors (caps: empty)"]
    cinema["cinema"]
    game["game"]
    narrative["narrative"]
    hud["hud"]
  end

  subgraph L5["Layer 5: Thin Platform Hosts and Companion (explicit minimal caps)"]
    verify["verify (caps: empty)"]
    desktop["desktop (Win32, Mac, Linux/Deck)"]
    companion["companion (127.0.0.1 pkg/http + Preview)"]
    steam["steam (steam_api_flat.h @indirect)"]
    mobile["mobile_web (iOS, Android, WASM, Console HAL)"]
    cli["cli (MCP, export, steam, audits)"]
  end

  core --> math
  core --> sim
  math --> sim
  sim --> cache
  cache --> assets
  sim --> solvers
  cloth --> solvers
  math --> graph
  graph --> interop
  graph --> rig
  graph --> audio
  graph --> solvers
  vis --> gpu
  assets --> render
  gpu --> render
  cinema --> render
  graph --> game
  audio --> game
  core --> narrative
  math --> hud
  render --> verify
  game --> verify
  narrative --> verify
  hud --> verify
  verify --> desktop
  desktop --> companion
  verify --> steam
  verify --> mobile
  companion --> cli
  steam --> cli
  mobile --> cli
```

### Multi-Platform Target & Console HAL Contract

Because Layers 0 through 4 declare `caps: []`, one game project compiles across seven targets through `floki export <target>` using Blood `0.0.26` cross-compilation (`--target TRIPLE --opt z --lto full`):

| Target | Triple / Runtime | GPU Backend | Host Adapter |
| --- | --- | --- | --- |
| Windows x64 | `x86_64-pc-windows-msvc` | D3D12 / DXR 1.1 / Vulkan 1.4 | `pkg/desktop` + `pkg/steam` (`steam_api64.dll`) |
| macOS Apple Silicon | `aarch64-apple-darwin` | Metal 3 + VideoToolbox | `pkg/desktop` + `pkg/steam` (`libsteam_api.dylib`) |
| Linux / Steam Deck | `x86_64-unknown-linux-gnu` | Vulkan 1.4 (Wayland / X11) | `pkg/desktop` + `pkg/steam` (`libsteam_api.so`) |
| iOS Native | `aarch64-apple-ios` | Metal 3 | `pkg/mobile_web` (`ui.ios` + ASTC KTX2) |
| Android Native | `aarch64-linux-android` | Vulkan | `pkg/mobile_web` (`ui.android` + ASTC KTX2) |
| Web Browser | `wasm32-unknown-unknown` | WebGPU / WGSL | `pkg/mobile_web` (`ui.web` + `.fpak` stream) |
| Consoles (NDA HAL) | Xbox Series X\|S (GDK), PS5, Switch 2 | D3D12 (Xbox) / Private NDA HAL | Private NDA Layer 5 plugin implementing `ConsoleHost` seam (0% Layer 0-4 changes) |

### KB-MB Footprint & Performance Budget

Floki targets builds 10x to 50x smaller than conventional C++/VM game runtimes through three pillars:

1. **Procedural-First Synthesis (`pkg/assets`):** Architectural rooms, surface PBR recipes, and SDF geometry stored as deterministic operator graphs (`< 2 KB` per recipe) baked into VRAM on startup.
2. **GPU-Native Compression (`pkg/assets` + `pkg/cache`):** Quantized meshlet streams (`<= 256` vertices and `<= 256` triangles per cluster, `u8` local micro-indices, packed `4x i8` backface cone axis+cutoff, `< 5` bits/vertex target) paired with KTX2 supercompressed textures (`ETC1S`/`UASTC` targeting `BC7`/`ASTC` VRAM formats, cutting VRAM 75%-87.5% vs uncompressed RGBA8 PNG) inside BLAKE3-verified chunked `.fpak` archives.
3. **Zero-Overhead Runtime (`pkg/render` + `pkg/graph`):** Native LLVM Blood executables (`--opt z --lto full`), 64-byte-aligned SoA archetype chunks with non-fragmenting `RelIndex`, 32-bit Visibility Buffer (`4 B/px`) with Material Binning (`LookBin`) eliminating warp divergence, and zero-copy in-VRAM simulation to BLAS/TLAS refit.

Target envelopes (measured honestly, never estimated as shipped until verified on hardware):
- Procedural micro horror game: `500 KB - 4 MB`, boot `< 100 ms`.
- Episodic narrative horror (*Fears to Fathom*-class vertical slice): `< 50 MB` total build, `120+ FPS` on RTX 4070 Ti.
- Stylized interactive cinema (*Nenek Sukahati* + Opus voice): `40 MB - 180 MB`, `60-120 FPS` real-time.
- Photoreal open-world AAA benchmark: 10M-instance World Partition streaming + Visibility Buffer + Material Binning.

### Agent-First Live Companion Protocol (`pkg/companion`)

`floki daemon --preview` preserves Pure Blood `.blood` files and transactional JSON revision journals as the single source of truth (zero binary GUI editor files) while adding two synchronized live surfaces:

- **Surface A (Native GPU Viewport):** Full-speed D3D12 / Metal / Vulkan window over `pkg/desktop` supporting free-cam, direct playtest, and hot-reload (`--export-rt` / `--emit dylib` contract).
- **Surface B (Local Web Inspector on `127.0.0.1`):** 100% Pure Blood HTTP/SSE/WebSocket server using official Blood `0.0.26` `pkg/http` serving a self-contained dark-mode HTML dashboard (zero JS bundler, zero external CDN).
- **Live JSON-RPC Protocol (Bevy-BRP-inspired):** Supports `stepping.status`, `stepping.enable`, `stepping.disable`, `stepping.step_frame`, `stepping.continue_frame`, live ECS/scene queries, per-pass frame budget ms telemetry, and one-click `pin_feedback` returning camera pose, `StableId`, tick, and operator note directly into the AI session journal.

### Consolidation of Remaining Floki vNext Deliverables

With `#60` through `#87` merged at `714e91a`, the three remaining open items from the earlier Floki vNext track are absorbed cleanly into Phases G0 through G6 so only one unified roadmap exists:

1. **Formal idle `Rainlight` ABBA benchmark (`0/48` legs):** Executed only when the Windows reference host is genuinely idle (`CPU <= 15%`, `GPU <= 10%`); otherwise its idle-window prerequisite is recorded transparently.
2. **Interactive Tide Tower + live Steamworks depot verification (`S3`):** Absorbed directly into Phase G5 (`pkg/steam` Flat C API + SteamPipe `.vdf` manifest generation) and Phase G6 offline/private package verification.
3. **Public GitHub Release tag and final `S1-S4` release evidence:** Absorbed into Phase G6; public external publication (GitHub Release tags, live Steam store uploads, paid audio spend) remains held for explicit owner authorization.

## Execution Phases (G0 through G6)

| Phase | Packages | Exit Gate |
| --- | --- | --- |
| **G0** | `docs/adr/0002-unified-game-cinema-companion.md`, `docs/limits.md`, `README.md` | `check`, `lint`, `audit-source`, `check-dag`, `check-docs`, full test suite green |
| **G1** | `pkg/companion`, `pkg/cli` (`daemon --preview`) | Live `127.0.0.1` `pkg/http` RPC/SSE/WS dashboard, stepping, `pin_feedback`, hot-reload contract tests |
| **G2A** | `pkg/assets`, `pkg/cache` (`.fpak`) | Meshlet `< 5` bpv tests, KTX2/Basis ABI tests, procedural SDF/PBR bake tests, BLAKE3 `.fpak` round-trip |
| **G3** | `pkg/graph`, `pkg/desktop`, `pkg/gpu/desktop` | Non-fragmenting `RelIndex` ECS, `i64` mm World Partition, `WM_INPUT` raw mouse lock, mic stealth, cross-OS host contracts, 100% `TideGame` parity |
| **G2B** | `pkg/render`, `pkg/gpu` | FrameGraph DAG + transient heap aliasing, 32-bit `VisPixel` + `LookBin` + Hi-Z mipchain, live RTX renders across Photoreal, VHS Horror, and Soot Cel |
| **G4** | `pkg/game`, `pkg/narrative`, `pkg/hud` | `caps: []` FPS/interact/trigger/AI/stealth, branching narrative director, diegetic SMS/CCTV/HUD draw-list suites |
| **G5** | `pkg/steam`, `pkg/mobile_web`, `pkg/cli` (`floki export`) | Pure Blood `@indirect` `steam_api_flat.h` provider + `.vdf` pack, iOS/Android/WASM/Console HAL adapters, real `.wasm` size proof |
| **G6** | `examples/` + `pkg/verify` | Playable *Fears to Fathom*-class horror vertical slice (`< 50 MB`, `120+ FPS` RTX, WASM demo, Steam offline pack) + 10M-instance AAA benchmark + visual proof report |

## Considered Options

### Option A: Port or wrap Godot 4 / Unity / Unreal C++ runtime
- **Why rejected:** Introduces millions of lines of C++/C# runtime bloat, 40-90 MB empty export templates, fragile GUI-authored scene files, GC pauses, and breaks Floki's 100% Pure Blood capability and deterministic replay guarantees.

### Option B: Build a separate game engine repository decoupled from Floki cinema
- **Why rejected:** Duplicates `i64` mm world transforms, 240 Hz coupled physics (`sim_core`, `rigid`, `deformable`, `continuum`), spatial acoustics, and Pure Blood D3D12/Vulkan/Metal backends, causing asset and shader divergence between films and interactive games.

### Option C: Unified 6-Layer 27-Package Pure Blood Forever DAG (Chosen)
- **Why chosen:** Preserves 100% of existing cinema/physics investments and `nakafaai/studio` `package.lock` stability, enforces strict acyclic `caps: []` library boundaries via `floki check-dag`, and scales from KB-MB episodic horror and Web WASM to 10M-instance AAA worlds and VFX films on one Visibility Buffer and asset pipeline.

## Consequences

- Every new package added in Phases G1 through G5 MUST update `workspace.blood`, `pkg/cli/dag.blood`, `pkg/cli/dag_manifest.blood`, `pkg/cli/dag_tests.blood`, `pkg/cli/source_audit.blood`, `pkg/cli/source_audit_tests.blood`, `.github/workflows/ci.yml`, `README.md`, and its own `pkg/<name>/README.md` in the same pull request.
- Any external Blood package pinned to `package.lock` (such as official `http` for `pkg/companion`) MUST be reviewed, locked with `blood pkg lock`, pinned by Git blob in `source_audit.blood`, and reflected in `candidate_package.blood` and CI checks.
- `docs/limits.md` remains the authoritative honest ledger distinguishing shipped verified capabilities from in-progress G1-G6 deliverables.
