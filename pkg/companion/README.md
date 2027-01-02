# Floki Live Companion

`floki_companion` implements the IPv4 loopback (`127.0.0.1`) inspector, viewport hub, offline plan viewer, and resident preview bridge ([ADR 0003](../../docs/adr/0003-live-companion-viewport.md)). Its [manifest](package.blood) grants host capabilities for loopback listeners and file watches; `.Process` passes only to upstream Blood HTTP packages (zero daemon subprocesses; [source-boundary.md](../../docs/source-boundary.md)). **Private experimental use only:** Blood 0.0.30 TLS, JWT, and cryptography are pre-alpha and unaudited (`tls.Unaudited` at CLI root, `crypto.Unaudited` at grant issuer); keep credentials and state private on loopback.

Canonical docs: [ADR 0003](../../docs/adr/0003-live-companion-viewport.md) (roles, JWT/CSRF, exclusive 4K lease, gates), [agent-session.md](../../docs/agent-session.md#viewport-methods) (MCP viewport methods, journal recovery), [scene-plan.md](../../docs/scene-plan.md) (`floki plan`), [pkg/cli/README.md](../cli/README.md) (`floki daemon --preview`).

## Open an offline plan

[`plan_document(plan, cut_m)`](plan/panel.blood) emits a self-contained HTML CSS 3D [drawing](plan/drawing.blood) (**Shell**, **Cut**, **Isolate**; zero scripts, sessions, listeners, or external assets). Source labels and coordinates pass through the locked HTML package; see [scene-plan.md](../../docs/scene-plan.md) for `floki plan` and `RenderScene.plan()`.

## Workspace sources and runtime artifacts

[`workspace.blood`](workspace.blood) separates read-only descriptor inspection (`inspect_workspace_descriptor`: no-follow reads, BLAKE3 digest, `descriptor_only: true`) from live preview (`resolve_world_source`: built-ins, ABI 1 `WORLD.json`, or evaluated `WORLD.json` / `out/world.json`; unevaluated workspaces fail closed with `workspace.unevaluated` + `fix` hint). [`InputWatch`](hot_reload.blood) watches Blood sources and evaluated worlds together.

| Artifact | Owner | Role |
| --- | --- | --- |
| `WORLD.json` / `out/world.json` | [`workspace.blood`](workspace.blood) | Evaluated ABI 1 world loaded by `floki daemon --preview` and watched by `InputWatch` |
| `<state>.viewport.json` (+ `.frames/`) | [`viewport_index.blood`](viewport_index.blood) | Bounded archive (`<= 128`; unpinned retire after 16) of readbacks, PNGs, cameras, receipts |
| `<state>.review-pins.json` | [`pins.blood`](pins.blood) | Spatial feedback pins and lossless crops from Windows live still review |
| `<state>.pins.json` | [`pins.blood`](pins.blood) | Atomic readback-verified pin ledger binding exposures, crops, digests, ticks |

## Review a production still on Windows

Reserve D3D12, keep state and a fresh grant private, and run the reviewed binary from the repo root with `--enable-hardware d3d12 --build-sha256 <hex> --web-only --state <dir> --grant-file <new.json> --grant-role reviewer --until-grant-removed` (verified with `package.lock` before starting the [device worker](../cli/mcp/cli.blood); [pkg/cli/README.md](../cli/README.md)).

Open the printed origin in Chrome and pick the grant file. The [live panel](viewer/transport.blood) checks PNG/RGBA digests (`1032x720`, 60 fps stills, no input lease), supports A/B compare, hold, and **Follow latest**, and requires exact `Origin` + CSRF on writes. [`picking.blood`](picking.blood) resolves unambiguous boxes into 32 px margin lossless crops; [`pins.blood`](pins.blood) saves idempotent author/`opId` pins against the displayed revision. Keep world, lock, journal, `<state>.viewport.json`, `.frames/`, and `<state>.review-pins.json` together; removing the grant closes the device, and restarting rotates scope, verifies the journal prefix, and keeps the last verified picture on failure ([agent-session.md](../../docs/agent-session.md#viewport-methods)).

## Transport

The [HTTP reactor](connections.blood) binds `127.0.0.1` (`<= 64` HTTP/1.1 connections, 16 KiB headers, 1 MiB JSON, 8 KiB control). Uncredentialed loopback serves only `/` and `/health`; issuing a grant ([`grants.blood`](grants.blood), [`access_policy.blood`](access_policy.blood), `ed25519`/`hs256`, 15 min TTL) protects all session routes ([ADR 0003](../../docs/adr/0003-live-companion-viewport.md)).

| Method and target | Response or operation |
| --- | --- |
| `GET /`, `/health`, `/review` | [Dashboard](dashboard.blood)/grant chooser, readiness, static [live review page](viewport_panel.blood) |
| `GET` / `POST /v1/s/{id}/review` | Scoped metadata/pins; POST acknowledges paint, resolves pick, or commits pin (`Origin` + CSRF) |
| `GET /v1/s/{id}/pictures/{receipt}`, `.../crops/{pin}` | Immutable PNG for retained exposure; verified lossless crop from pinned readback |
| `POST /v1/session`, `GET /v1/sessions` | Bearer + `X-Floki-CSRF` cookie exchange; scope, rev, cursor, read-only, `exclusive4k`, stream origins |
| `GET /v1/s/{session}/snapshot`, `/media`, `/motion` | PNG (`204` before publish); chunked FLVP [Wire media](../interop/README.md#media-records-v1) stills; H.264 + 48 kHz PCM stream |
| `GET /v1/s/{session}/events` | SSE with `Last-Event-ID` or `?cursor=` (gaps emit `reset`) |
| `POST /v1/s/{session}/control` | Tagged `lease`, `present`, `input`, `release`, `seek`, `pin`, `ticket`, and `resident_*` ops |

Because Blood 0.0.30 TLS HTTP/1.1 returns `501` on Upgrade, optional [stream listeners](stream_ports.blood) bind separate loopback ports: [WebSocket](websocket.blood) on `--control-port` (`floki.v1` + 15 s ticket) and ALPN `h2` [HTTP/2](h2_media.blood) on `--media-port` (8 streams/conn, consumption-gated credit).

## Local motion from a native host

Run [`serve_hub`](listener.blood) with a trusted `PictureSource`, `motion: true`, `role: .Playtester`, a fresh grant, and `until_grant_removed: true`:

- Assign a fresh [`FrameKey`](../interop/viewport/contract.blood) per composition (separate from [game frame](../player/presentation.blood)) and stage via [`MotionSample.stage`](motion/sample.blood) with [DxFrameEncoder](../gpu/dx/video/encode.blood) Annex B + 48 kHz PCM16 (`MotionOrigin` keeps `MotionWatermark` continuous across `begin_motion`/`resume_motion` unless `reset_motion_timeline` is called).
- Deliver via [`Hub.begin_motion`](playback.blood) (`<= 10 MiB`, `avc1-XXXXXX`, max 2 pending pairs via `motion_credit`/`motion_active`), `publish_motion`, `drain_motion`/`release_motion`, gating GPU admission with [`DeviceLease`](motion/device_lease.blood) and `CompanionClock` freshness ([ADR 0003](../../docs/adr/0003-live-companion-viewport.md#exclusive-4k-device-lease)).
- The static [player](viewer/player.blood) ([stream](viewer/stream.blood), [sound](viewer/sound.blood)) drives WebCodecs + Web Audio and enforces `X-Floki-Grant-Ms` expiry; use [still review](#review-a-production-still-on-windows) for lossless stills.

## Resident film viewport bridge

[`resident/bridge.blood`](resident/bridge.blood), `params.blood`, `timeline.blood`, and `watch.blood` wire warm preview state into `Hub` without touching HTTP framing, loopback transport, or depending on `floki_film_host`:

- `Hub.attach_resident` binds camera (`target_x/y/z`, yaw/pitch/eye), lighting, exposure, grade, pose, and cache telemetry (`bvh_rebuilds`, `rig_rebuilds`, `world_reloads`) across all parts of a multipart `WorldManifest` plus BLAKE3 watched paths. `state_digest` hashes the canonical unversioned `"companion.resident|"` domain seed.
- Authorized `Reviewer` `POST /v1/s/{session}/control` ops (`resident_set`, `resident_scrub`, `resident_snapshot`, `resident_restore`, `seek`) and `resident_status` emit `resident_patch`/`scrub`/`restore`/`reload`/`frame` SSE events; invalid batches or watched files roll back atomically with a `fix` hint.
- `Hub.accept_resident_frame` enforces `OutstandingFrameRequest` identity, 64-hex SHA-256 `frame_digest`, extents/samples, and monotonic `displayed_revision`. Under `DeviceLease`, mutating ops, frame acceptance, and watch polling require preview admission; suspension retires the epoch without discarding warm state.

## Interactive Pure Blood Studio

[`studio/`](studio/document.blood) implements Floki's 100% Pure Blood interactive Game and Asset Authoring Studio inside `floki_companion`'s existing 7-grant boundary with zero JSON authoring:

- **Canonical Studio Document, Validation & Presets ([`document.blood`](studio/document.blood), [`validate.blood`](studio/validate.blood), [`presets.blood`](studio/presets.blood)):** Holds scene hierarchy (3D quaternion transforms, parent links, visibility, tags, colliders, NavMesh zones, gizmo selection), Quilez SDF and Half-Edge recipes (bake resolution, LSCM Auto-UV, Geodesic Auto-Skin targets), OpenPBR/SSS materials (`GpuLookBin`), Lagarde porous wetness (`GpuWetnessParams`), Beer-Lambert fluid optical presets (`FluidOpticalPreset` + Narrow-Range SSFR), `GpuRetroOptics` (`scene_extent`, vertex snap, affine UV, Bayer RGB555, upscale mode), lighting/DDGI/Froxel fog, and 240 Hz skeletal/2-bone IK scrubbers with deterministic validation (`fix` hints) and canonical BLAKE3 digests.
- **Atomic Revision Journal & Hot-Path Sync ([`session.blood`](studio/session.blood)):** Enforces optimistic concurrency (`expected_rev`), bounded undo/redo stacks, atomic rollback on validation failure, lossless RGBA8-to-PNG viewport publishing, and zero-heap-allocation `StudioSession.sync_preview_uniforms` (`@budget(max_heap_allocs: 0)`).
- **Authenticated Loopback Panel & Pure Blood Exporter ([`panel.blood`](studio/panel.blood), [`server.blood`](studio/server.blood), [`export_blood.blood`](studio/export_blood.blood)):** Serves a strict SHA-256 CSP HTML/CSS/Canvas workspace on `127.0.0.1` (`GET /studio`, `GET /v1/studio/{session}/state`, `/viewport.png`, `/export.blood`, `POST /v1/studio/{session}/op`) protected by `AccessLedger` Ed25519/HS256 grants, `Host` anti-rebinding, `Origin`, and `X-Floki-CSRF`, and deterministically emits compilable Blood 0.0.30 source reproducing the authored scene with zero JSON.

## Module layout

`pkg/companion` organizes `namespace floki_companion` into acyclic domain folders:

- [`http/framing.blood`](http/framing.blood) (RFC 9112 framing, wire limits, `Host`/`Origin`/JSON), [`control/lease.blood`](control/lease.blood) (`CompanionClock`, `CompanionScope`, `ControlLease`, budgets), [`state.blood`](state.blood) (session state and stepping), [`websocket.blood`](websocket.blood) (RFC 6455 loop), and [`server/loopback.blood`](server/loopback.blood) (loopback routing/socket loop).
- Subfolders [`studio/`](studio/document.blood), [`resident/`](resident/bridge.blood), [`motion/`](motion/device_lease.blood), [`plan/`](plan/panel.blood), [`timeline/`](timeline/session.blood), [`viewer/`](viewer/player.blood), alongside root hub/media/producer modules ([`hub.blood`](hub.blood), [`media.blood`](media.blood), [`producer.blood`](producer.blood), [`preview.blood`](preview.blood)).

## Verification

Run after fetching [package.lock](../../package.lock) (CPU fixtures cover TLS, WSS, HTTP/2, motion, recovery, resident loopback, [`g6_live_preview_proof_tests.blood`](g6_live_preview_proof_tests.blood), and [`viewport_index_tests.blood`](viewport_index_tests.blood) pairing `floki_render.validate_capture_request` with `floki_verify.capture_frame_snapshot`):

```sh
blood --frozen check
blood --frozen --read-only-store test --release --engine native --skip-tag hardware pkg/companion
blood --frozen test pkg/companion/resident pkg/companion/resident_loopback_tests.blood --engine native
```

Set `FLOKI_COMPANION_TEST_DIR` to an empty folder to emit `expiry.html` from [`expiry_tests.blood`](expiry_tests.blood) for WebCodecs expiry checks.
