# Floki Live Companion

`floki_companion` implements the Phase G1 Agent-First Live Companion host from [ADR 0002](../../docs/adr/0002-unified-game-cinema-companion.md) in 100% Pure Blood 0.0.26 with strictly minimal host capabilities (`[.Fs, .Stdio, .Env, .Net]` and zero `.Process` capability).

The [scene projection](companion.blood) uses [`floki_graph.world.build_room`](../graph/README.md#build-a-room) to enumerate the surfaces and props for each set. The identifiers in the scene tree still derive from the session, set and object IDs.

## Live viewport contracts

The [control lease](control_lease.blood) admits a single controller per session incarnation. The host supplies the project action list and the last presented key. C2 instantiates `ControlLease<K>` with the [interop frame key](../interop/viewport.blood) after the direct package grant. Only an authenticated presentation acknowledgement advances the observed key. The server orders press and release edges by ticket epoch and sequence, reserves queue space and supplies the rate decision at the sampled monotonic time.

Poll deadlines even during silence. The ticket expires at the deadline, with a five-minute ceiling per grant. Stop on focus loss, hidden tab, lost pointer lock, reload, disconnect or revocation. Queue saturation, sequence gaps and rate refusal also force neutral input. Drain `take_reset` through the priority path, release all listed buttons and centre axes before acquiring another ticket. The local owner can take over immediately and must explicitly enable remote control again.

Run `blood --frozen test pkg/companion/control_lease_tests.blood --engine native` to exercise simulated monotonic time and seeded input traces.

## Loopback Server and Routes

`server.blood` implements a restricted definite-length HTTP/1.1 loopback RPC transport bound strictly to `127.0.0.1` via Blood `std.sys.Net`. It accepts only bodyless or explicit `Content-Length` requests (closing every connection with `Connection: close`) and fails closed on any non-loopback bind address (`0.0.0.0`, `::`, LAN IPs), missing/duplicate/non-loopback HTTP/1.1 `Host` headers (`127.0.0.1[:port]`, `localhost[:port]`, or `[::1][:port]`), whitespace before `:` in header names, conflicting/duplicate `Content-Length` (`400` + close), malformed `Transfer-Encoding`, duplicate `chunked` coding, or any `Transfer-Encoding` whose final coding is not `chunked` (`400` + close per RFC 9112 section 6.3), valid `chunked`-terminated `Transfer-Encoding` declined by this definite-length transport without a section 7.1 chunk decoder (`501` + close), missing `Content-Length` on `POST /rpc` (`411`), non-JSON `Content-Type` on `POST /rpc` (`415`), cross-origin browser `Origin` headers on `POST /rpc` (`403`), or mismatched `CompanionServerConfig.read_only != CompanionState.read_only` at startup.

`HttpFrameReader` shares one strict incremental RFC 9112 parser across single-buffer and live socket paths, enforces independent header (`16,384` bytes before `\r\n\r\n`) and body (`1,048,576` bytes) ceilings with `O(N)` delimiter scanning, applies bounded read/write deadlines via `std.sys.Poll` and monotonic `CompanionClock`, and isolates per-connection I/O failures so one disconnected or slow client never terminates `serve_listener`.

| Route | Method | Content-Type | Behavior |
| --- | --- | --- | --- |
| `/` | `GET` | `text/html; charset=utf-8` | Self-contained dark-mode responsive (`440px` friendly) Live Inspector Dashboard (`dashboard.blood`) with inline CSS and vanilla JavaScript, zero external CDN links, and zero JS build step. |
| `/rpc` | `POST` | `application/json; charset=utf-8` | Bevy-BRP-inspired JSON-RPC 2.0 companion protocol (`rpc.blood`). |
| `/events` | `GET` | `text/event-stream; charset=utf-8` | Server-Sent Events stream emitting `revision`, `stepping`, `telemetry`, and `pin` updates. |
| `/health` | `GET` | `application/json; charset=utf-8` | Deterministic companion readiness and state summary JSON. |

### Upstream Blood 0.0.26 `pkg/http` Capability Note

Official Blood `0.0.26` `pkg/http` (`anomalyco/blood@v0.0.26`) currently declares `.Process` in its package-level `caps` (referenced only by its internal `reactor_tests.blood`). Because Floki enforces a strict zero-`.Process` policy across all workspace packages via `floki check-dag`, `pkg/companion` serves its loopback HTTP/1.1 + SSE + JSON-RPC transport directly over Blood `std.sys.Net` without pulling `.Process` or unaudited TLS code into the workspace. Once upstream `pkg/http` narrows `.Process` to `test_caps`, `server.blood` can adopt it cleanly without relaxing Floki's capability ceiling.

## Live JSON-RPC 2.0 Methods

- **Stepping:** `stepping.status`, `stepping.enable`, `stepping.disable`, `stepping.step_frame`, `stepping.continue_frame`
- **Scene and ECS Inspection:** `scene.summary`, `scene.entities`, `scene.query`
- **Frame Budget Telemetry:** `telemetry.frame_budget` (per-pass GPU/CPU ms timings, FPS, GPU backend label, and `floki_gpu.Budget` VRAM headroom)
- **1-Click Spatial Pin Feedback:** `feedback.pin`, `feedback.list` (captures `camera_pose`, canonical 32-hex `StableId`, 240 Hz `tick`, `severity`, and `note`, persisting atomically to `<state>.pins.json` with SHA-256 integrity verification; rejected in `--read-only` mode)
- **Hot-Reload and Preview Status:** `reload.status`, `preview.status`, `companion.methods`

## Hot-Reload and Preview Contracts

- `hot_reload.blood` provides a content-addressed BLAKE3 `FileWatcher` and a fail-closed `HotReloadController` governing Blood `--export-rt` / `--emit dylib` module swaps (`ReloadManifest`, `ReloadSwapPlan`, symbol version validation, and deterministic rollback on ABI or state-schema mismatch).
- `preview.blood` bridges `PreviewMode` (`NativeAndWeb`, `WebOnly`, `HeadlessTest`) onto `floki_gpu.DesktopMode` and `floki_render.Renderer` so automated tests execute deterministically without opening OS GUI windows.

## Phase G6 Live Preview Proof

[`g6_live_preview_proof_tests.blood`](g6_live_preview_proof_tests.blood) verifies the complete loopback `127.0.0.1:0` HTTP/1.1 + SSE + JSON-RPC 2.0 companion workflow (`GET /` 440px dark-mode zero-CDN dashboard, `GET /health`, `POST /rpc` stepping, scene summary, telemetry frame budget, spatial pin persistence and listing, `GET /events` SSE stream, RFC 9112 section 6.3 `400` vs `501` with `Connection: close`, and BLAKE3 `FileWatcher` plus fail-closed hot-reload ABI mismatch rollback).

## Running Tests

```sh
blood --frozen --read-only-store test pkg/companion --engine native
blood --frozen --read-only-store test --release --engine native pkg/companion/g6_live_preview_proof_tests.blood
```
