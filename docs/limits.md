# Floki Limits and Known Gaps

This document states what Floki cannot do today at the Phase 1 baseline (`f0e66b1`, Blood `0.0.25`). For the planned four-phase architecture addressing these gaps, see [ADR 0001](adr/0001-coupled-pure-blood-cinema-architecture.md).

## 1. Native Source Boundary (Not Yet Literal 100% Pure Blood)

- **12 native and shader boundary files remain** in `pkg/gpu/` (`legacy_files == 12`, `only_blood_sources: false` in `floki audit-source`):
  - Windows D3D12/NVENC (3): `pkg/gpu/win/floki_d3d12.c`, `pkg/gpu/win/floki_nvenc_abi.h`, `pkg/gpu/win/floki_shaders.hlsl`
  - Apple Metal (2): `pkg/gpu/mac/floki_metal.h`, `pkg/gpu/mac/floki_metal.m`
  - Vulkan RT/Slang (7): `pkg/gpu/vulkan/floki_npr.slang`, `pkg/gpu/vulkan/floki_vk_abi.h`, `pkg/gpu/vulkan/floki_vk_rt.c`, `pkg/gpu/vulkan/floki_vk_rt.h`, `pkg/gpu/vulkan/vk_device.h`, `pkg/gpu/vulkan/vk_geometry.h`, `pkg/gpu/vulkan/vk_rt_selftest.c`
- **Parity gate still open:** Retiring all 12 files requires completing the full 107-case parity book (`floki audit-parity`) across Vulkan (41 cases), D3D12 (33 cases), and Apple Metal (33 cases) with independent review. Apple Metal 33/33 hardware sign-off on Apple silicon remains open, so `only_blood_sources` stays `false` until full parity lands. See [docs/source-boundary.md](source-boundary.md).

## 2. Physics and Simulation Solvers Not Yet Shipped (Phases 2 through 4)

The current `pkg/physics` package is a 101-file monolith supporting 240 Hz room fields, bounded local FLIP windows, sparse Pyro gas, SDF brick atlases, small welded rigid-body releases, CPU cloth/strand panels, and deterministic 0-ULP GPU cloth XPBD (`pkg/cloth_xpbd`). The following cinema-scale capabilities do **not** exist yet:

- **No coupled GPU multi-physics bus (`pkg/sim_core`, Phase 2):** There is no shared GPU Brick SDF Atlas, Swept-CCD BVH, logarithmic IPC barrier primitive library, or two-way cross-domain momentum exchange ledger yet. Today `RoomEffects` stages room, FLIP, textile, and Pyro coupling on the CPU by cloning state at tick boundaries.
- **No indexed `.ftake` simulation cache container (`pkg/cache`, Phase 2):** There is no BLAKE3 content-addressed tick container supporting mid-sim resume from arbitrary ticks, structural-sharing take branching, zero-solver `inspect()`, or multi-GPU farm sharding. Existing checkpoints are per-solver blobs managed by callers.
- **No 100K to 1M body rigid-body or stress-tensor fracture solver (`pkg/rigid`, Phase 3):** There is no GPU/SIMD BVH rigid broadphase, automatic island sleeping, or large-scale bonded stress-tensor fracture and debris system. `ReleaseSolver` handles small welded assemblies (such as Kestrel's three-body orbital separation).
- **No Barrier-IPC anti-interpenetration cloth tearing (`pkg/deformable`, Phase 3):** `pkg/cloth_xpbd` provides deterministic 0-ULP graph-colored XPBD cloth for real-time and Studio use, and `pkg/physics/textile.blood` provides CPU point-contact panels, neither of which implements full Barrier-IPC guaranteed non-interpenetrating cloth tearing.
- **No tetrahedral soft-body muscle/flesh FEM solver (`pkg/deformable`, Phase 3):** There is no Neo-Hookean or volume-preserving tetrahedral muscle/flesh simulation coupled to skeletal rigs (only simple per-tetrahedron volume constraints in `textile_volume.blood`).
- **No Cosserat rod hair and fur solver (`pkg/deformable`, Phase 3):** Hair simulation today uses guide-strand kinematics (`hair.blood`, `strand_guide.blood`) with interpolated followers that have no independent strand-to-strand collision.
- **No unified sparse GPU APIC/FLIP + MLS-MPM sand/snow/mud + Pyro continuum (`pkg/continuum`, Phase 4):** There is no MLS-MPM granular/elastoplastic solver for sand, snow, or mud, and no shared-VRAM two-way coupling between liquid, granular solids, and combustion.
- **No zero-copy in-VRAM BLAS/TLAS refit (Phase 4):** Current DXR film studies construct and upload scene geometry from the host per shutter stratum rather than refitting in-VRAM simulation buffers directly into raytracing acceleration structures.
- **No 10M-instance LOD world (`pkg/graph`, Phase 4):** World manifests and scene graphs are bounded for small-to-medium scenes (see section 4 below).
- **Film study physics are reduced models:** [Spindrift](spindrift.md) uses a 1D shore-normal transect with one-way spray/bubble sampling and single-scattering air volume; [Cinder](cinder.md) uses a reduced parcel combustion model rather than a full pressure-coupled Navier-Stokes fire solve; [Patina](patina.md) uses analytical capillary drop spreading without internal droplet flow or coalescence.

## 3. Hardware, GPU Backend, and Toolchain Boundaries

- **Explicit hardware opt-in required:** All GPU execution (`device-probe`, `device-query`, `device-compute`, `device-encode`, `direct-compute run`, `study render/print-check/export`, `rainlight render`, `sun-check`, `vk-frame render/stream`, `dx-frame capture`) is disabled by default and requires `--enable-hardware <adapter>` in a fresh disposable process. Unresolved GPU fence retirement (`retained_in_flight` / `WorkerUnproven`) requires exiting the process immediately rather than retrying in-process.
- **Platform-specific GPU availability:**
  - **Windows x64:** Supports D3D12/DXR 1.1 (requires feature level 12.0, `ID3D12Device5`, DXR Tier 1.1+, SM 6.6+), DirectCompute (SM 6.6), discrete Vulkan 1.4 compute/ray queries, NVIDIA NVENC dual-codec MOV export, and the D3D11/WASAPI Tide Tower desktop player.
  - **macOS (Apple silicon, macOS 15+):** Supports Metal 3 and VideoToolbox probes/queries/encoding (with full 33/33 native retirement parity still open). Intel macOS is cross-compile only.
  - **Linux x86-64:** CPU verification, CLI audits, and offline shader planning/auditing only; no native Linux hardware GPU backend is wired in Floki yet.
- **External shader compiler required for hardware runs:** `pkg/cli` has `caps: [.Fs, .Stdio, .Env]` and zero process-spawning capability. Compiling emitted Slang plans to DXIL, SPIR-V, or MSL requires external `slangc` (and `dxv`/`dxc` on Windows for DXIL) installed on the build host, followed by offline `floki shader-audit` / `floki direct-compute audit` / `floki study shaders`.

## 4. Serialized World JSON, Agent Session, and DCC Interchange Limits

- **No Blender drop-in add-on (or Maya/Houdini plugin):** Floki does not ship a Blender, Maya, or Houdini plugin. Exchange with external tools uses explicit files: GLB, the [Floki USDA profile](interop.md) (arbitrary third-party USD stages are outside the profile), OpenVDB, mixed-precision OpenEXR, RGBA8 PNG, 24-bit WAV, and MOV.
- **ABI 1 JSON world bounds:** Serialized world JSON carries ABI 1 fields and cannot express every procedural Blood API binding. World manifests containing `cloth`, `hair`, `contact`, or `fracture` directives exit `1` during `preflight_directives` until bound from Blood code.
- **Agent session and MCP budgets (`docs/agent-session.md`):**
  - 1 MiB limit on source world JSON, canonical JSON, each JSON-RPC line, tool argument object, response payload, and journal request history.
  - Scene bounds: at most 64 sets, 64 parts, 1,024 shots, 24 hours per part, 128 lights per set, 128 actors per shot, and 8,192 combined prop and decal slots.
  - Live editing covers 6 numeric paths (`/exposure`, light intensity, `focal_mm`, `roll_deg`, `/style/gouache`, `/style/paper_contrast`) and a bounded 32 KiB assignment-only Psychoscript subset (no function calls, expressions, loops, comments, or imports).
  - Session caps: 256 changes per edit, 8 immutable snapshots, 512 committed writes, 256 frames per CPU sampling job (2,048 planned frames per session), and 4,096 tool calls per stdio MCP connection.
  - `floki_inspect` uses a CPU bounding-box and room-slab ray proxy (excluding actor meshes, transparency, shading, and pixel color); `floki_clearance` uses bounding spheres.
- **Offline bridges only:** `floki studio` and `floki forge` (Roblox Studio bridge) operate strictly offline without network requests or publishing permissions. `floki steam` assembles and verifies local packages offline without launching executables or establishing Steam licenses.

## 5. Toolchain and Cryptographic Caveats

- **Blood 0.0.25 pre-alpha status:** Blood `0.0.25` makes no backwards-compatibility guarantee before `1.0`. Its `std.crypto` (SHA-256) and `std.hash` (BLAKE3) implementations are unaudited and are not certified for adversarial cryptographic security. Floki receipts and SHA-256/BLAKE3 pins catch accidental drift and corruption; authentication of binaries, operators, devices, and original media remains the host's responsibility.
