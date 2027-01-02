# ADR 0001: Coupled Pure Blood Cinema Architecture

**Status:** Implemented (all four phases shipped from the `f0e66b1` baseline). Extended by [ADR 0002](0002-unified-game-cinema-companion.md) through [ADR 0008](0008-film-runtime-show-boundary.md); for the live 49-package, 6-layer workspace topology and capability matrix, see [ARCHITECTURE.md](../../ARCHITECTURE.md).

Floki will evolve from its 15-package `f0e66b1` baseline (which retains a 101-file `pkg/physics` monolith and 12 native C/Objective-C/shader boundary files) into a decoupled, four-phase, 100% Pure Blood, GPU-first cinema simulation and rendering architecture built around a shared 240 Hz multi-physics bus (`pkg/sim_core`) and a content-addressed `.ftake` simulation container (`pkg/cache`). We make this architectural cut now because solver boundaries, binary container formats, and cross-repository `package.lock` contracts are expensive to change after downstream production scenes depend on them.

## Context: Live Baseline at `f0e66b1`

The verified repository state on `origin/main` at commit `f0e66b1` (Blood `0.0.25`, store vintage `#e480e909`) establishes the starting point:

| Metric | Live baseline (`f0e66b1`) | Source of truth |
| --- | --- | --- |
| Workspace packages | 15 strict DAG members | [workspace.blood](../../workspace.blood), [dag.blood](../../pkg/cli/dag.blood) |
| Zero-capability libraries (`caps: []`) | 13 of 15 packages | [dag_manifest.blood](../../pkg/cli/dag_manifest.blood) |
| Host entry packages (`Fs`, `Stdio`, `Env`) | 2 (`pkg/cli`, `pkg/desktop`; `pkg/desktop` since retired in favor of `pkg/host` and `pkg/player`) | [dag_manifest.blood](../../pkg/cli/dag_manifest.blood) |
| External locked dependencies | 4 (`abi`, `timeline`, `color`, test-only `verify`) | [package.lock](../../package.lock) |
| Total `.blood` source files | 1,293 | `git ls-tree -r --full-tree HEAD` |
| Monolithic `pkg/physics` `.blood` files | 101 | [pkg/physics](../../pkg/physics/README.md) |
| Pinned native/shader boundary files (`native_source_files`) | 12 (3 Windows D3D12/NVENC, 2 Apple Metal, 7 Vulkan/Slang) | [source_audit.blood](../../pkg/cli/source_audit.blood), [source-boundary.md](../source-boundary.md) |
| Adapter parity retirement gate | 107 total cases (Vulkan 41, D3D12 33, Metal 33); awaiting Apple Metal 33/33 hardware sign-off before literal `only_blood_sources: true` | [source-boundary.md](../source-boundary.md), [parity_plan.blood](../../pkg/cli/parity_plan.blood) |

Three structural pressures motivate a clean four-phase decomposition:

1. **Monolithic physics ownership.** `pkg/physics` currently bundles 101 files covering room fields, FLIP liquid windows, sparse Pyro gas, SDF brick atlases, point contact barriers, welded rigid-body release, cloth panels, hair guides, film-study reduced models (`spindrift`, `cinder`, `capillary`, `drop_sheet`, `wick`), and `RoomEffects` CPU staging. Adding high-density GPU rigid fracture, Barrier-IPC deformable tearing, tetrahedral soft bodies, and unified MLS-MPM/APIC/FLIP/Pyro continuum solvers directly inside `pkg/physics` would create tangled compile graphs, duplicate collision structures, and prevent downstream repositories from consuming clean, narrow packages.
2. **CPU-staged coupling and opaque checkpoints.** `RoomEffects` coordinates room water, local FLIP, textiles, and Pyro on the CPU by cloning state at tick boundaries, and each solver serializes an independent checkpoint blob without a shared indexed container for random-access inspection, mid-sim resume, or multi-GPU sharding.
3. **Host-boundary migration and cross-repo consumers.** Twelve pinned native files remain until all 107 adapter parity cases (including Apple Metal 33/33 on Apple silicon) pass independent review. Meanwhile, `nakafaai/neneksukahati` already pins `pkg/visibility` via `package.lock` and consumes canonical `caps: []` Pure Blood packages (`pkg/visibility`, `pkg/cloth_xpbd`), so all future Floki refactoring must preserve backward-compatible package boundaries.

## Decision: Permanent Four-Phase Pure Blood Cinema Architecture

Floki adopts a strict four-phase roadmap that preserves the single deterministic timeline (240 Hz simulation clock, exact rational frame rates, 48 kHz stereo audio) and kept host I/O confined to `pkg/cli` and `pkg/desktop` (`pkg/desktop` was subsequently retired in favor of the Layer 5 hosts in [ARCHITECTURE.md](../../ARCHITECTURE.md)).

### Phase 1: Pure Blood Core Completion and Agent/Director DX (Shipped: Agent DX + 100% Pure Blood Source Boundary)

- **Agent-native ergonomics (Shipped in PR #80):** Structured JSON `"fix"` recovery hints across CLI JSON errors and MCP/session error payloads, `floki help [topic]` (`--json` and plain text) for offline reference discovery, canonical `skills/floki/SKILL.md` agent guide, measured `docs/benchmarks.md`, and transparent `docs/limits.md`.
- **Literal Pure Blood source boundary (Shipped):** Completed the 107-case parity sign-off across Vulkan (41), D3D12 (33), and Apple Metal (33) and retired all 12 historical C/Objective-C/HLSL/Slang boundary files so `floki audit-source` reports `only_blood_sources: true` with `native_source_files: []`.

### Phase 2: Multi-Physics Bus (`pkg/sim_core`) and Indexed Cache (`pkg/cache`) (Shipped in PR #81)

- **`pkg/sim_core` (`caps: []`):** Extract the shared 240 Hz coupled multi-physics substrate out of the `pkg/physics` monolith:
  - GPU Brick SDF Atlas (sparse 8x8x8 bricks with halo exchange and double-buffered publication)
  - Swept-CCD BVH (continuous collision detection across sub-tick intervals)
  - Logarithmic Incremental Potential Contact (IPC) barrier primitives (guaranteed non-interpenetrating contact distance and barrier energy/gradient/Hessian helpers)
  - Two-Way Action-Reaction Momentum Exchange Ledger (conservative linear and angular impulse accounting across rigid, deformable, and continuum domains)
  - Explicit `@budget` VRAM and host allocation ceilings enforced before dispatch
- **`pkg/cache` (`caps: []`):** Introduce the `.ftake` content-addressed simulation container backed by BLAKE3 chunk digests and a seekable tick index:
  - Mid-simulation resume from any committed 240 Hz boundary
  - Take branching from any tick with structural sharing of unchanged chunks
  - Zero-solver `inspect()` for instant frame, tick, digest, and metadata queries without loading physics solvers
  - Deterministic GPU hang/TDR recovery via chunked checkpoint boundaries
  - Multi-GPU farm sharding aligned to exact rational frame and tick slices

### Phase 3: High-Density Deformables (`pkg/deformable`) and Fracture Rigids (`pkg/rigid`) (Shipped in PRs #82 and #83)

- **`pkg/deformable` (`caps: []`):**
  - Dual-mode cloth pipeline retaining `pkg/cloth_xpbd` as the deterministic 0-ULP fast path for Nenek Sukahati and real-time playback, paired with a cinema-grade Barrier-IPC anti-interpenetration cloth and tearing solver
  - Tetrahedral volume-preserving muscle and flesh soft bodies (Neo-Hookean / stable FEM constraints coupled to `pkg/rig`)
  - Cosserat rod hair and fur simulation with strand-to-strand contact and wetness coupling
- **`pkg/rigid` (`caps: []`):**
  - GPU/SIMD BVH broadphase with spatial hashing and automatic island sleeping
  - 100K to 1M body bonded stress-tensor fracture, crack propagation, and secondary debris
  - Exact sub-tick contact event emission locked to the 48 kHz audio clock for recorded Foley synchronization

### Phase 4: Unified Sparse Continuum (`pkg/continuum`), Zero-Copy Raytracing, and 10M-Instance Worlds (Shipped)

- **`pkg/continuum` (`caps: []`, workspace member 20):** Unified sparse 8x8x8 brick APIC/FLIP liquid, Hu et al. SIGGRAPH 2018 MLS-MPM elastoplastic solids (snow with 3x3 SVD clamping, wet mud and sand with Drucker-Prager friction yield, Neo-Hookean elastic solids), and sparse Pyro combustion/smoke with two-way `floki_sim_core.CouplingLedger` Newton's 3rd Law exchange, OpenVDB-ready sparse brick iteration, Pure Blood C11/HLSL/Metal shaders, and BLAKE3-verified bit-exact `ContinuumCheckpoint` restore.
- **Zero-Copy in-VRAM Acceleration Structure Refit (`pkg/graph/blas_refit.blood`):** Maps resident VRAM `SimBufferHandle` buffers directly into 48-byte `@repr(C)` `GpuBlasRefitJob` schedules with coalesced dirty vertex spans, hysteresis-guarded `Refit` vs `Rebuild` selection (immediate `Rebuild` on topology mutations such as cloth tearing or rigid fracture), and zero host readback (`host_readback_bytes == 0`).
- **10M-Instance LOD Worlds (`pkg/graph/instancing.blood`):** `GpuInstanceDesc` (64-byte `@repr(C)` ABI), 3-tier chunked hierarchical LOD (`HeroFull`, `MidMesh`, `FarImpostor`) backed by compact `VirtualInstanceTile` descriptors, and Pure Blood HLSL/Metal culling shaders (`floki_instanced_cull_lod`) verified at 10,000,000 procedural instances in bounded resident memory while preserving 100% backward compatibility with `nakafaai/neneksukahati` (`pkg/visibility`, `pkg/cloth_xpbd`, and stable ABI records).

## Implementation Status Summary (20 Workspace Members)

| Phase | Scope | Status | Verification |
| --- | --- | --- | --- |
| Phase 1 | Agent DX (`floki help`, JSON `"fix"` hints, `skills/floki/SKILL.md`, `docs/limits.md`, `docs/benchmarks.md`) | Shipped (PR #80) | Verified offline via CLI and unit tests |
| Phase 1 (Boundary) | Retire 12 native adapter/shader boundary files (`only_blood_sources: true`) | Shipped (0 native files) | 107/107 parity verified (Vulkan 41, D3D12 33, Metal 33); `audit-source` enforces `only_blood_sources: true` |
| Phase 2 | `pkg/sim_core` (240 Hz bus, IPC barrier, CouplingLedger) and `pkg/cache` (`.ftake` BLAKE3 container) | Shipped (PR #81) | `caps: []`, full CPU torture suite + offline shader builds |
| Phase 3 | `pkg/deformable` (Barrier-IPC cloth/tearing, Tet FEM, Cosserat hair) and `pkg/rigid` (islands, joints, fracture, debris) | Shipped (PRs #82, #83) | `caps: []`, full CPU torture suites + offline shader builds |
| Phase 4 | `pkg/continuum` (sparse APIC/FLIP, MLS-MPM, Pyro) + `pkg/graph` (zero-copy BLAS/TLAS refit, 10M-instance LOD) | Shipped | `caps: []`, 20 workspace members, 26 source-audit pins, 0 native files (`only_blood_sources: true`), full CPU torture suites + offline C11/HLSL builds |

## Architecture Diagrams: Before vs After

### Before: Live `f0e66b1` Baseline (15 Packages, 101-File `pkg/physics` Monolith, 12 Native Boundary Files)

```mermaid
flowchart TD
  subgraph base_libs["Library packages (13 members, caps: empty)"]
    b_core["core: 240 Hz clock, seeds, FFI ABI"]
    b_math["math: f64 cameras and transforms"]
    b_vis["visibility: Pass 1 and 2 GPU visibility"]
    b_cloth["cloth_xpbd: 0-ULP GPU cloth XPBD"]
    b_graph["graph: ABI 1 world and ECS"]
    b_phys["physics (101-file monolith): room, FLIP, Pyro, SDF, cloth, hair, release"]
    b_rig["rig: morphology and visemes"]
    b_audio["audio: 48 kHz mix and BS.1770-4"]
    b_gpu["gpu: shader IR + 12 native C/ObjC/shader boundary files"]
    b_cinema["cinema: dual-gate edits and comp"]
    b_render["render: CPU transport, studies, scenes"]
    b_interop["interop: USDA, VDB, GLB, EXR, PNG, MOV"]
    b_verify["verify: framing, provenance, ABBA"]
  end

  subgraph base_hosts["Host entry packages (Fs, Stdio, Env)"]
    b_cli["cli: commands, stdio MCP, audits"]
    b_desk["desktop: Windows D3D11/WASAPI player"]
  end

  b_core --> b_math
  b_core --> b_gpu
  b_vis --> b_gpu
  b_math --> b_graph
  b_cloth --> b_phys
  b_graph --> b_phys
  b_graph --> b_rig
  b_graph --> b_audio
  b_graph --> b_interop
  b_phys --> b_cinema
  b_rig --> b_cinema
  b_cinema --> b_render
  b_gpu --> b_render
  b_render --> b_verify
  b_audio --> b_verify
  b_interop --> b_verify
  b_verify --> b_cli
  b_cli --> b_desk
```

### After: Four-Phase Target Architecture (100% Pure Blood, Coupled 240 Hz Bus, Zero-Copy GPU Pipeline)

```mermaid
flowchart TD
  subgraph foundation["Foundation and Zero-Host-Cap Contracts (caps: empty)"]
    t_core["core: 240 Hz clock, rational frames, 48 kHz audio"]
    t_math["math: f64 cameras, transforms, geometry"]
    t_vis["visibility: canonical GPU visibility (Nenek Sukahati pinned)"]
    t_cloth["cloth_xpbd: 0-ULP realtime cloth (Nenek Sukahati pinned)"]
    t_graph["graph: 10M-instance LOD scene world"]
    t_sim["sim_core: Brick SDF Atlas, Swept-CCD BVH, IPC Barriers, 2-Way Momentum Ledger, VRAM budgets"]
    t_cache["cache: .ftake BLAKE3 indexed container, resume, branch, zero-solver inspect"]
  end

  subgraph solvers["Decoupled Domain Solvers (caps: empty, shared VRAM)"]
    t_deform["deformable: dual-mode XPBD + Barrier-IPC cloth/tearing, Tet FEM soft bodies, Cosserat hair/fur"]
    t_rigid["rigid: GPU/SIMD BVH, sleeping islands, 100K-1M stress-tensor fracture to 48 kHz Foley"]
    t_cont["continuum: unified sparse GPU APIC/FLIP, MLS-MPM sand/snow/mud, Pyro"]
    t_rig["rig: skeletal skinning, muscle anchors, facial visemes"]
  end

  subgraph media["Pure Blood GPU Rendering, Audio, and Verification (caps: empty)"]
    t_gpu["gpu (only_blood_sources: true): Zero-Copy BLAS/TLAS refit on DXR 1.1, Vulkan 1.4, Metal 3"]
    t_cinema["cinema: dual-gate edits and linear resolve"]
    t_render["render: film camera, lighting, baking"]
    t_audio["audio: 48 kHz CC0 Foley and BS.1770-4"]
    t_interop["interop: USDA, VDB, GLB, EXR, PNG, MOV"]
    t_verify["verify: provenance, ABBA, parity checks"]
  end

  subgraph hosts["Host Edge and Downstream Consumers"]
    t_cli["cli: commands, floki help, JSON fix hints, stdio MCP, farm sharding"]
    t_desk["desktop: interactive player (retired; replaced by host/player)"]
    t_neneksukahati["nakafaai/neneksukahati (external via package.lock)"]
  end

  t_core --> t_math
  t_math --> t_graph
  t_core --> t_sim
  t_math --> t_sim
  t_core --> t_cache
  t_sim --> t_cache

  t_sim --> t_deform
  t_cloth --> t_deform
  t_sim --> t_rigid
  t_sim --> t_cont
  t_graph --> t_rig
  t_graph --> t_deform
  t_graph --> t_rigid
  t_graph --> t_cont

  t_deform --> t_gpu
  t_rigid --> t_gpu
  t_cont --> t_gpu
  t_vis --> t_gpu
  t_core --> t_gpu

  t_deform --> t_cinema
  t_rigid --> t_cinema
  t_cont --> t_cinema
  t_rig --> t_cinema
  t_cache --> t_cinema
  t_cinema --> t_render
  t_gpu --> t_render
  t_rigid --> t_audio
  t_graph --> t_audio
  t_graph --> t_interop
  t_cache --> t_interop

  t_render --> t_verify
  t_audio --> t_verify
  t_interop --> t_verify
  t_verify --> t_cli
  t_cli --> t_desk

  t_vis -. "package.lock" .-> t_neneksukahati
  t_cloth -. "package.lock" .-> t_neneksukahati
```

## Considered Options

### Option A: Keep expanding `pkg/physics` as a single package
- **Pros:** No workspace manifest or DAG grant updates during early prototyping.
- **Cons:** Couples unrelated solver compile units, forces downstream consumers to pull every physics subsystem, hides cross-domain momentum contracts inside private helpers, and makes `@budget` VRAM limits harder to audit per domain.
- **Why rejected:** `pkg/physics` is already 101 files; adding 1M-body fracture, Barrier-IPC cloth/FEM, and MLS-MPM/APIC/FLIP/Pyro inside one package would turn every incremental edit into a monolith-wide rebuild and violate deep-module boundaries.

### Option B: Wrap external C++ physics/cache engines (USD/Alembic/PhysX/Bullet/VDB) through FFI
- **Pros:** Immediate feature breadth without writing solvers in Blood.
- **Cons:** Breaks deterministic cross-platform replay, violates Floki's Pure Blood security and capability model (`only_blood_sources: true`, zero hidden native allocations), reintroduces C++ ABI fragility, and prevents unified zero-copy GPU buffer sharing between simulation and DXR/Vulkan/Metal raytracing.
- **Why rejected:** Floki's core guarantee is one deterministic Pure Blood codebase from 240 Hz simulation through 48 kHz audio and GPU rendering, with explicit `@budget` and `caps: []` boundaries verified by `floki audit-source` and `floki check-dag`.

### Option C: Decoupled 4-Phase Pure Blood DAG (`sim_core`, `cache`, `deformable`, `rigid`, `continuum`) (Chosen)
- **Pros:** Strict acyclic dependency order, zero host capabilities across every simulation and cache package, clean separation of fast-path `pkg/cloth_xpbd` from cinema Barrier-IPC cloth, shared GPU SDF/BVH/momentum bus preventing duplicate collision structures, and non-breaking compatibility for `nakafaai/neneksukahati`.
- **Cons:** Requires disciplined ABI versioning on `pkg/sim_core` and `.ftake`, plus staged updates to `workspace.blood`, `pkg/cli/dag.blood`, and `pkg/cli/source_audit.blood` as each phase lands.

## Consequences

- **Strict DAG discipline:** Every new package (`pkg/sim_core`, `pkg/cache`, `pkg/deformable`, `pkg/rigid`, `pkg/continuum`) must declare `caps: []`, register its explicit dependency grants in `pkg/cli/dag.blood`, and pin its `package.blood` blob in `pkg/cli/source_audit.blood`.
- **No shortcuts on native retirement:** Phase 1 records the exact 12-file boundary honestly. Removing any native file requires the complete 107-case parity check (`floki audit-parity`) across Vulkan (41), D3D12 (33), and Apple Metal (33).
- **Backward compatibility with `nakafaai/neneksukahati`:** `pkg/visibility` and `pkg/cloth_xpbd` remain standalone leaf libraries with `caps: []` and zero dependencies on `pkg/sim_core`, `pkg/physics`, or host packages. Downstream repositories pinned via `package.lock` continue to compile and pass bit-exact parity without disruption across Phases 2 through 4.
- **Honest capability reporting:** Until each phase lands and passes hardware and CPU verification, `docs/limits.md` explicitly tracks unimplemented capabilities rather than projecting future phases as shipped features.
