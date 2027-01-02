# Building a shot in Floki

Follow a shot from its scene description to a finished frame. Start with the [installation and first test](../README.md#get-started).

Build the [CLI](../pkg/cli/README.md) once to run offline audits and inspect scenes on the CPU (on Windows, pass `-o floki.exe` and invoke `.\floki.exe`):

```sh
blood --frozen --read-only-store build floki_cli.main --dev -o floki
./floki station-audit
./floki rain-audit
./floki probe builtin:calibration-studio
./floki catalog builtin:calibration-studio
./floki scout builtin:calibration-studio 0 wide
./floki help
./floki help session --json
```

For offline GLB, USDA, OpenVDB, mixed-precision EXR, PNG, and 24-bit WAV output on the CPU, run `./floki helio out-helio` (see [Helio](../docs/helio.md)).

## Author a shot in Blood

In [Kestrel](../docs/station.md), a wide survey camera and a close joint camera cut at four seconds. Both cameras and both contact pickups must agree on the separation instant. Here is the complete [first shot test](../pkg/cli/first_shot_tests.blood):

```blood
namespace floki_cli

test "two wings break on the first sample of the cut" {
    let take = StationTake.solve(StationConfig { branch: .Release, seed: 4197 })?
    let cut = take.exposure(120)?
    assert cut.tick == 960 && cut.audio.first_sample == 192000
    assert cut.lens(.Survey).time == cut.lens(.Joint).time

    let hits = take.contacts()?
    assert hits.len() == 2
    for hit in hits {
        assert hit.event.sample_idx == cut.audio.first_sample
    }
}
```

At 30 fps, frame 120 starts at simulation tick 960 and stereo sample 192,000. Change `.Release` to `.Hold` and the expected contact count to `0`, then re-run `blood --frozen test pkg/cli/first_shot_tests.blood --engine native` to keep the cut while dropping the metal contacts to zero.

For a procedural shot from geometry through OpenEXR compositing, see the [light plate test](../pkg/cli/light_plate_tests.blood). JSON worlds are an interchange format for [supported scene fields](../pkg/cli/README.md).

## Examples

### Five-second DXR film studies

Three five-second shots share the [DXR film camera and DirectCompute development pipeline](../docs/film-studies.md) (150 frames at 30 fps, 240,000 stereo pairs at 48 kHz) and mix 14 verified CC0 [field recordings](../docs/field-recordings.md) across 15 SHA-256 pinned cuts to 24-bit WAV and -14 LUFS masters.

| Study | Subject and physics | Event frame | Stereo pair |
| --- | --- | ---: | ---: |
| [Spindrift](../docs/spindrift.md) | Shallow-water wave over a rock sill, breaking lip, ballistic spray, foam transport, and refracted sunlight on sand. | 60 | 96,000 |
| [Cinder](../docs/cinder.md) | Pressurized wood split in a brick firebox, buoyant reactive gas plume, cooling carbon sparks, and glowing clinker. | 66 | 105,600 |
| [Patina](../docs/patina.md) | Roof drop striking a brass ship's compass with slow-motion rim spreading, ejected beads, and editable finish parameters. | 75 | 120,000 |

Planning, audio mixing, and receipt verification run offline on any host; frame rendering requires an authorized Windows x64 DXR adapter.

```sh
./floki study spindrift plan
./floki study patina plan 1280 64
./floki study cinder sound TAKES OUT_DIR
```

### Interactive world and CPU audits

| Example | Scope | How to run |
| --- | --- | --- |
| [Game title pipeline](../pkg/cli/README.md#plan-run-replay-and-package-a-game-scaffold) | Blood rules, frozen native build, [interactive text and Windows viewer player](../pkg/player/README.md), per-tick session replay, asset cook and import, executable-bound offline packaging, SteamPipe preview, Deck audit, frame comparison, and bounded jobs. | Run `floki game new starter`, then `blood pkg lock` and `blood pkg fetch` inside `starter`. From that directory run `floki game check .` and `floki game play .`. |
| [Blood film pipeline](../pkg/cli/README.md#scaffold-check-and-build-a-blood-film-project) | Capability-free Blood `show` package, [one-binary film runtime](../pkg/film_host/README.md), offline `--lint`/`--params`/`--dump-layout`, Windows DXR capture with `--cache`/`--resume`, Windows NVENC MOV delivery, offline `--verify`, and fast-start MP4 `floki film remux`. | Run `floki film new starter`, then `blood pkg lock` and `blood pkg fetch` inside `starter`. Run `floki film check .`, `floki film build .`, and `out/film.exe --lint`. |
| [Tide Tower](../docs/tide-tower.md) | Deterministic 60 Hz drawbridge simulation (240 Hz physics, save v2, cooperative reconciliation), 12 CC0 [harbor recordings](../docs/tide-recordings.md), [Windows D3D11/WASAPI player](../pkg/desktop/README.md), and [offline Steam checks](../docs/steam.md). | `blood --frozen --read-only-store test pkg/graph pkg/render/tide_view_tests.blood` |
| [Kestrel](../docs/station.md) | Eight-second two-camera orbital fracture with 1,440 visibility samples across 240 frames, momentum conservation checks, and procedural stereo Foley. | `./floki station-audit` |
| [After Rain](../docs/after-rain.md) | Ten-second dusk clearing take across 43:30 and 9:16 gates sharing 2,400 simulation ticks, 480,000 stereo pairs, and paired light checks. | `./floki rain-audit` |
| [Helio](../docs/helio.md) | Offline CPU regression exporting GLB snapshots, USDA/OpenVDB volume, mixed-precision EXR plates, composited PNGs, 24-bit WAV, and a SHA-256 manifest. | `./floki helio out-helio` |
| [Calibration studio](../pkg/graph/graph.blood) | Built-in Pure Blood two-shot world (`builtin:calibration-studio`) for [CPU inspection](../pkg/cli/README.md#inspect-a-scene-without-a-gpu) and agent sessions; fails the current framing gate by design. Tracked in [provenance](../docs/provenance.md). | `./floki probe builtin:calibration-studio` |

## Agent workflow

Floki exposes scenes to coding agents through one-shot commands (`floki session`), a warm stdio MCP server (`floki daemon --stdio`), and a loopback `127.0.0.1` Live Companion server (`floki daemon --preview`). The stdio path runs in-process on a validated world with no subprocesses, network sockets, or GPU allocation, and serves only the tested [2026-07-28](https://modelcontextprotocol.io/specification/2026-07-28/server/discover) profile (`server/discover`, `tools/list`, `tools/call`) with per-request metadata. Handshake-era `initialize` requests and requests without that metadata are rejected.

```sh
./floki daemon --stdio builtin:calibration-studio --name lab --read-only
./floki daemon --stdio builtin:calibration-studio --name lab --state lab.session
./floki daemon --preview builtin:calibration-studio --name lab --port 4781 --web-only
```

[Companion](../pkg/companion/README.md) serves HTTP/1.1, persistent SSE, PNG and framed media with optional native TLS 1.3, WSS and HTTP/2 listeners. The [agent protocol](../docs/agent-session.md#viewport-methods) distinguishes accepted revisions, applied scenes and displayed evidence. Blood 0.0.30 cryptography is pre-alpha and unaudited. TLS needs the `tls.Tls` capability and JWT cryptography needs `crypto.Crypto`; the CLI preview root supplies `tls.Unaudited` and the grant issuer supplies `crypto.Unaudited`. Keep this profile on private loopback. See [ADR 0003](../docs/adr/0003-live-companion-viewport.md) for the separate GPU and Chrome gates.

Write tools (`floki_edit`, `floki_script`, `floki_snapshot_save`, `floki_snapshot_restore`) require `expectedRev` and a unique `opId` for optimistic concurrency and idempotent retries, accepting structured field paths or a bounded Psychoscript subset. Structured JSON errors (`SessionReply`, MCP JSON-RPC `error.data`, and CLI JSON failures) include a deterministic `"fix"` recovery hint, and `floki help [topic] [--json]` serves offline parameter and command references. The [seven-message MCP replay](../docs/helio.md#replay-the-agent-edit) saves snapshot `base` at revision 0, changes `/parts/0/shots/0/camera/focal_mm` from 35 mm to 50 mm at revision 1, and restores `base` at revision 2 back to 35 mm; reopening with `--read-only` rejects mutations while leaving the built-in calibration studio untouched. See the official [Floki agent skill](../skills/floki/SKILL.md) and [agent sessions](../docs/agent-session.md) for the full tool catalog and the package-private planner helpers for in-package tests.

## GPU backends

Shader generation, reflection auditing, scene packing, and CPU tests run offline. Hardware execution requires explicit opt-in (`--enable-hardware`) on a supported adapter.

| Backend | Platform | Guides |
| --- | --- | --- |
| Direct3D 12, DXR, DirectCompute, and NVENC | Windows x64 | [DXR ray queries](../docs/dxr-query.md), [film camera and development](../docs/film-studies.md), [resident DirectCompute chains](../docs/direct-compute.md) (FLIP, Pyro, skinning, baking), [DXGI/NVENC probes](../docs/windows-probe.md), [paired NVENC encoding](../docs/nvenc.md), [D3D11 desktop player](../pkg/desktop/README.md). |
| Vulkan 1.4 compute and ray queries | Windows x64 | [Offline Slang-to-SPIR-V plans](../pkg/cli/README.md#prepare-and-audit-an-offline-compute-program), [resident Vulkan compute](../docs/vulkan-compute.md), [inline ray queries](../docs/vulkan-query.md), [Vulkan v1 frame prep](../docs/vulkan-frame.md), [loader probe](../docs/vulkan-probe.md), [Pure Blood Vulkan frame guide](../pkg/gpu/vulkan/README.md). |
| Apple Metal 3 and VideoToolbox | macOS on Apple silicon | [Metal and VideoToolbox probe](../docs/apple-probe.md), [Metal ray queries](../docs/metal-query.md), [paired VideoToolbox encoding](../docs/videotoolbox.md), [Pure Blood Metal v1 renderer](../pkg/gpu/README.md#render-a-v1-scene-on-apple-silicon). |

See the [device guide](../pkg/cli/README.md#render-on-a-supported-device) for single-frame renders, storyboards, and benchmarks, plus [MOV muxing](../docs/mux.md), [two-camera sharding](../docs/shards.md), [ABBA review](../docs/benchmark.md), and the offline [Roblox Studio bridge](../docs/roblox-bridge.md).

## Architecture

### End-to-end production pipeline

```mermaid
flowchart LR
  subgraph author["Authoring and control"]
    blood["Blood scene API"]
    mcp["CLI and stdio MCP"]
  end

  subgraph core["Deterministic core (CPU)"]
    clock["240 Hz simulation and rational clock"]
    audit["Offline CPU audit and provenance"]
  end

  subgraph gpu["Native GPU backends (opt-in)"]
    d3d["Direct3D 12, DXR, DirectCompute, NVENC"]
    vk["Vulkan 1.4 compute and ray queries"]
    mtl["Apple Metal 3 and VideoToolbox"]
  end

  subgraph finish["Resolve and sound"]
    resolve["Linear film resolve (4-pass compute)"]
    sound["48 kHz CC0 recorded audio and Foley"]
  end

  out["Verified output (PNG, EXR, WAV, MOV, MP4, GLB, USDA)"]

  blood --> clock
  mcp --> clock
  clock --> audit
  clock --> d3d
  clock --> vk
  clock --> mtl
  clock --> sound
  d3d --> resolve
  vk --> resolve
  mtl --> resolve
  resolve --> out
  sound --> out
  audit --> out
```

### Compose a vector shot

Choose the delivery gate with `floki_math.LensPair`. The two gates share one camera and focus plane. Pass the font bytes to [FontFace.parse](../pkg/engine2d/font/sfnt.blood) and record outlines on a [Canvas2D](../pkg/ink/canvas/canvas.blood). Use `StaticRunStyle` to describe a retained group. The encoder keeps the clip, mask and surface bindings with the recorded paths.

For sound, supply the impulse responses to `floki_audio.RoomIrBank`. A host can encode a stereo buffer with [encode_aac_delivery_track](../pkg/interop/container/aac.blood) or split an `AacPlan` into disjoint packet ranges. Put each range in its original slot before calling `finish`. The host controls file access and task scheduling.

### Keep contact stable when the camera moves

Project the same metre-space geometry through [ArtSpace](../pkg/graph/camera/projection.blood) for each lens. Clip a light through the [physical opening](../pkg/graph/camera/opening.blood) before painting its footprint. Keep the pigment and flicker in [LightNode](../pkg/ink/shading/light.blood).

A [scalp guide](../pkg/rig/scalp/groom.blood) joins a root to a knot in skull coordinates. A [cloth track](../pkg/deformable/drape/strip.blood) samples two moving grips at 240 Hz and replays its own checkpoints when a cut seeks backward. Adjacent panels use [the same seam interval](../pkg/cloth_xpbd/seam.blood), even when their material rows run in opposite directions. A camera never advances the simulation.

### Workspace dependency graph

The [workspace](../workspace.blood) orders 50 Blood packages with 213 direct grants and [23 pinned Blood 0.0.30 dependencies](../package.lock). Forty packages have empty host capabilities. The film host and verifier declare only file and terminal access for their input, reports and delivery checks. Player, Desktop, Host, Steam, mobile web and XR have Fs, Stdio and Env. Companion and CLI also have Net, Clock, Random, Scheduler and Process to cover the [private HTTP stack](../docs/source-boundary.md). Only the CLI launches trusted film and game projects. The daemon has no process execution route.

```mermaid
flowchart TD
  subgraph libs["Library packages (zero host caps)"]
    pkg_core["core: seeds, rational clocks, FFI"]
    pkg_math["math: cameras, lens pairs and contact geometry"]
    pkg_visibility["visibility: 3D visibility ABI and GPU shaders"]
    pkg_ink["ink: retained paths, groups, clips and surface bindings"]
    pkg_cloth_xpbd["cloth_xpbd: 0-ULP graph-colored GPU cloth XPBD"]
    pkg_sim_core["sim_core: 240 Hz coupled multi-physics bus and IPC barrier"]
    pkg_cache["cache: .ftake simulation and .fpak streaming asset containers"]
    pkg_assets["assets: quantized meshlets (<5 bpv), KTX2/Basis ABI, procedural SDF/PBR"]
    pkg_deformable["deformable: Barrier-IPC cloth/tearing, Neo-Hookean soft body, Cosserat hair"]
    pkg_rigid["rigid: sleeping islands, SI/XPBD joints, stress-tensor fracture, debris"]
    pkg_continuum["continuum: sparse APIC/FLIP liquid, MLS-MPM snow/mud/sand, Pyro"]
    pkg_gpu["gpu: shader IR, DXR, Vulkan, Metal"]
    pkg_graph["graph: solids, stages, ECS world, BLAS refit, 10M-instance LOD"]
    pkg_physics["physics: 240 Hz fluid, fire, cloth, fracture"]
    pkg_rig["rig: morphology, facial actions, visemes"]
    pkg_audio["audio: 48 kHz mix, impulse responses, BS.1770-4"]
    pkg_interop["interop: USDA, VDB, GLB, EXR, PNG, MOV, AAC and MP4"]
    pkg_title["title: game plans, tick schedule, actions, replay traces and bundle verification"]
    pkg_game["game: FPS/TPS controller, raycast interact, Area3D, stealth AI, replay"]
    pkg_narrative["narrative: Ink/Yarn dialogue VM, i18n ICU plurals, RTL/LTR"]
    pkg_hud["hud: DPI layout, GPU draw lists, MSDF text, CVD accessibility, diegetic UI"]
    pkg_engine2d["engine2d: SFNT shaping, physics, tilemaps, sprites and 2D Radiance Cascades"]
    pkg_ai_nav["ai_nav: Recast/Detour NavMesh, HPA*, RVO2/ORCA crowd, RTS Flow Fields, BT/GOAP/HTN/Utility AI"]
    pkg_terrain["terrain: CDLOD heightfield, Surface Nets voxel caves, erosion/splines, foliage/wind, 2D FFT ocean, Hillaire sky/clouds"]
    pkg_vehicle["vehicle: Pacejka MF5.2 tires, multi-wheel suspension/drivetrain, aircraft aerodynamics, Archimedes marine buoyancy"]
    pkg_vfx["vfx: GPU compute particles, 3D curl noise, bitonic sort, ribbons/beams, projected decals"]
    pkg_netcode["netcode: bit-packed delta snapshots, authoritative prediction/rewind, GGPO rollback, 10k RTS lockstep, 20 ms voice packet framing and playout"]
    pkg_scripting["scripting: sandboxed deterministic bytecode VM, script DSL compiler, capability-gated host ABI, atomic hot-reload"]
    pkg_cinema["cinema: dual-gate edits and compositing"]
    pkg_film["film: physical scenes, materials, schedule, plan and delivery rules"]
    pkg_pass["pass: backend-neutral GPU pass contracts and options"]
    pkg_mtl["internal/mtl: private Metal selector and framework bindings"]
    pkg_metal["metal: typed Metal compute and ray-query executor"]
    pkg_film_pass["film_pass: shared film ink/visibility pass validation and camera feeds"]
    pkg_film_metal["film_metal: Apple silicon Metal film takes and readback"]
    pkg_film_gpu["film_gpu: generic film GPU session, CompiledScene executor, visibility 3D dispatch"]
    pkg_film_show["film_show: direction, shutter clocks and look parameters"]
    pkg_film_host["film_host: one-binary film runtime, exact shutter clocks, FilmShow seam, DXR painter, cache and verification"]
    pkg_color["color: linear RGB/XYZ, AgX/ACES views, HDR transfer, gamut compression and LUT bake"]
    pkg_denoise["denoise: AOV-guided temporal and spatial CPU denoise reference and history keys"]
    pkg_render["render: CPU transport, baking, scenes"]
    pkg_verify["verify: framing, motion, provenance, ABBA"]
  end

  subgraph hosts["Host entry packages (network access only for companion and cli)"]
    pkg_player["player: title rules, terminal input, action logs and per-tick state traces"]
    pkg_desktop["desktop: Windows D3D11 and WASAPI player"]
    pkg_host["host: generic title runtime, DesktopHost/DesktopScene, HUD packet, audio ring, settings and pak loader"]
    pkg_companion["companion: loopback 127.0.0.1 HTTP/RPC/SSE inspector and preview host"]
    pkg_steam["steam: Pure Blood @indirect Steamworks Flat C API and SteamPipe .vdf"]
    pkg_mobile_web["mobile_web: iOS Metal, Android Vulkan, Web WASM/WebGPU, Console HAL"]
    pkg_xr["xr: OpenXR 1.1 @indirect host, stereo Reversed-Z, VRS foveation, 26-joint hand tracking"]
    pkg_cli["cli: commands, MCP and preview daemon, export, workspace audits"]
  end

  pkg_core --> pkg_math
  pkg_core --> pkg_gpu
  pkg_visibility --> pkg_gpu
  pkg_visibility --> pkg_ink
  pkg_core --> pkg_ink
  pkg_core --> pkg_film
  pkg_core --> pkg_pass
  pkg_pass --> pkg_mtl
  pkg_core --> pkg_metal
  pkg_pass --> pkg_metal
  pkg_mtl --> pkg_metal
  pkg_ink --> pkg_film_pass
  pkg_visibility --> pkg_film_pass
  pkg_pass --> pkg_film_metal
  pkg_metal --> pkg_film_metal
  pkg_film_pass --> pkg_film_metal
  pkg_ink --> pkg_film_metal
  pkg_visibility --> pkg_film_metal
  pkg_mtl --> pkg_film_metal
  pkg_film --> pkg_gpu
  pkg_pass --> pkg_gpu
  pkg_mtl --> pkg_gpu
  pkg_film --> pkg_render
  pkg_gpu --> pkg_film_gpu
  pkg_ink --> pkg_film_gpu
  pkg_visibility --> pkg_film_gpu
  pkg_film_pass --> pkg_film_gpu
  pkg_pass --> pkg_film_gpu
  pkg_metal --> pkg_film_gpu
  pkg_film_metal --> pkg_film_gpu
  pkg_core --> pkg_film_show
  pkg_film --> pkg_film_show
  pkg_color --> pkg_film_show
  pkg_audio --> pkg_film_show
  pkg_film_show --> pkg_film_host
  pkg_core --> pkg_film_host
  pkg_film --> pkg_film_host
  pkg_gpu --> pkg_film_host
  pkg_render --> pkg_film_host
  pkg_color --> pkg_film_host
  pkg_denoise --> pkg_film_host
  pkg_audio --> pkg_film_host
  pkg_interop --> pkg_film_host
  pkg_verify --> pkg_film_host
  pkg_core --> pkg_color
  pkg_core --> pkg_denoise
  pkg_math --> pkg_denoise
  pkg_math --> pkg_sim_core
  pkg_sim_core --> pkg_cache
  pkg_cache --> pkg_assets
  pkg_sim_core --> pkg_deformable
  pkg_cloth_xpbd --> pkg_deformable
  pkg_sim_core --> pkg_rigid
  pkg_sim_core --> pkg_continuum
  pkg_math --> pkg_graph
  pkg_cloth_xpbd --> pkg_physics
  pkg_graph --> pkg_physics
  pkg_graph --> pkg_rig
  pkg_graph --> pkg_audio
  pkg_graph --> pkg_interop
  pkg_core --> pkg_title
  pkg_core --> pkg_player
  pkg_title --> pkg_player
  pkg_title --> pkg_cli
  pkg_audio --> pkg_game
  pkg_core --> pkg_narrative
  pkg_math --> pkg_hud
  pkg_math --> pkg_engine2d
  pkg_ink --> pkg_graph
  pkg_ink --> pkg_rig
  pkg_ink --> pkg_engine2d
  pkg_graph --> pkg_ai_nav
  pkg_graph --> pkg_terrain
  pkg_rigid --> pkg_vehicle
  pkg_graph --> pkg_vehicle
  pkg_sim_core --> pkg_vfx
  pkg_graph --> pkg_vfx
  pkg_gpu --> pkg_vfx
  pkg_game --> pkg_netcode
  pkg_game --> pkg_scripting
  pkg_narrative --> pkg_scripting
  pkg_physics --> pkg_cinema
  pkg_rig --> pkg_cinema
  pkg_cinema --> pkg_render
  pkg_assets --> pkg_render
  pkg_gpu --> pkg_render
  pkg_render --> pkg_verify
  pkg_audio --> pkg_verify
  pkg_interop --> pkg_verify
  pkg_verify --> pkg_desktop
  pkg_title --> pkg_host
  pkg_host --> pkg_cli
  pkg_verify --> pkg_companion
  pkg_interop --> pkg_companion
  pkg_verify --> pkg_steam
  pkg_verify --> pkg_mobile_web
  pkg_verify --> pkg_xr
  pkg_color --> pkg_cli
  pkg_companion --> pkg_cli
  pkg_steam --> pkg_cli
  pkg_mobile_web --> pkg_cli
```

Package guides include [core](../pkg/core/README.md), [math](../pkg/math/README.md), [visibility](../pkg/visibility/README.md), [ink](../pkg/ink/README.md), [cloth_xpbd](../pkg/cloth_xpbd/README.md), [sim_core](../pkg/sim_core/README.md), [cache](../pkg/cache/README.md), [assets](../pkg/assets/README.md), [deformable](../pkg/deformable/README.md), [rigid](../pkg/rigid/README.md), [continuum](../pkg/continuum/README.md), [graph](../pkg/graph/README.md), [physics](../pkg/physics/README.md) ([fluid](../docs/fluid.md), [volumes](../docs/volumes.md)), [rig](../pkg/rig/README.md), [cinema](../pkg/cinema/README.md) ([compositing](../docs/compositing.md)), [film](../pkg/film/README.md), [film_pass](../pkg/film_pass/README.md), [film_metal](../pkg/film_metal/README.md), [film_gpu](../pkg/film_gpu/README.md), [film_show](../pkg/film_show/README.md), [film_host](../pkg/film_host/README.md), [color](../pkg/color/README.md), [denoise](../pkg/denoise/README.md), [audio](../pkg/audio/README.md), [pass](../pkg/pass/README.md), [internal Metal](../pkg/internal/mtl/README.md), [metal](../pkg/metal/README.md), [gpu](../pkg/gpu/README.md), [render](../pkg/render/README.md) ([indirect light](../docs/indirect.md)), [interop](../pkg/interop/README.md) ([profiles](../docs/interop.md)), [title](../pkg/title/README.md), [player](../pkg/player/README.md), [game](../pkg/game/README.md), [narrative](../pkg/narrative/README.md), [hud](../pkg/hud/README.md), [engine2d](../pkg/engine2d/README.md), [ai_nav](../pkg/ai_nav/README.md), [terrain](../pkg/terrain/README.md), [vehicle](../pkg/vehicle/README.md), [vfx](../pkg/vfx/README.md), [netcode](../pkg/netcode/README.md), [scripting](../pkg/scripting/README.md), [verify](../pkg/verify/README.md), [desktop](../pkg/desktop/README.md), [host](../pkg/host/README.md), [companion](../pkg/companion/README.md), [steam](../pkg/steam/README.md), [mobile_web](../pkg/mobile_web/README.md), [xr](../pkg/xr/README.md), and [cli](../pkg/cli/README.md). Every package manifest, artwork pin, and build script is verified by Git blob in [source_audit.blood](../pkg/cli/source_audit.blood) (`only_blood_sources: true`, zero native source files) and documented at the [device boundary](../docs/source-boundary.md).

Roadmap and honest operational baselines: [ADR 0001 (Coupled Pure Blood Cinema Architecture)](../docs/adr/0001-coupled-pure-blood-cinema-architecture.md), [ADR 0002 (Unified Game, Cinema, and Live Companion Architecture)](../docs/adr/0002-unified-game-cinema-companion.md), [measured benchmarks](../docs/benchmarks.md), and [current limits](../docs/limits.md).

## Development

Read [AGENTS.md](../AGENTS.md) before changing code or guides. Run `blood --frozen check` after any edit to sync the store, then pass `--read-only-store` on subsequent commands. [blood-lint.json](../blood-lint.json) enables the Blood lexicon, and [clock property tests](../pkg/verify/clock_properties_tests.blood) check clock boundaries with test-only `verify`.

```sh
blood --frozen check
blood --frozen --read-only-store build floki_cli.main --dev -o floki
blood --frozen --read-only-store map --deps --limit 100000 --json > map.json
./floki check-dag map.json
git ls-tree -r --full-tree HEAD > tree.txt
./floki audit-source tree.txt
./floki check-standards tree.txt
blood --frozen --read-only-store lint
blood --frozen --read-only-store test pkg/core
```

Check the size limits in a clean checkout. For a change review, save the [previous ceilings](../pkg/cli/standards/limits.blood) with `git show BASE:pkg/cli/standards/limits.blood > previous.blood`, replacing `BASE` with the review base. Run `./floki check-standards tree.txt previous.blood` to reject raised ceilings as well as overgrown modules and folders.

Set `BLOOD_NO_VERDICT_CACHE=1` for fresh verdicts. Full `blood --frozen --read-only-store test` on Windows or macOS selects hardware tests, so target individual packages on hosts without a reserved GPU.

[Linux CI](../.github/workflows/ci.yml) verifies the Blood archive checksum, store vintage, source conventions (`drop-batches`, `attribute-syntax`, `leading-dot`, `bare-match-variant`, `namespace-semicolon`, `explicit-visibility`, `callable-type`), standalone shader builder, [DAG](../pkg/cli/dag.blood), [source audit](../pkg/cli/source_audit.blood), [guide coverage](../pkg/cli/README.md#keep-guides-aligned-with-code), lint (`schema_version` 1), and the full CPU suite with `blood --frozen --read-only-store test --release --engine native --slowest 12`. The optimized runner executes the complete 1,200-tick recovery tests, including the 41,000-node mesh. Keep matching guides updated in the same pull request, and keep generated reports outside Git.

See the [code of conduct](../CODE_OF_CONDUCT.md) and [security policy](../.github/SECURITY.md).
