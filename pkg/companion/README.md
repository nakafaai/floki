# Floki Live Companion

`floki_companion` implements the Phase G1 Agent-First Live Companion host from [ADR 0002](../../docs/adr/0002-unified-game-cinema-companion.md) in 100% Pure Blood 0.0.26 with strictly minimal host capabilities (`[.Fs, .Stdio, .Env, .Net]` and zero `.Process` capability).

The [scene projection](companion.blood) uses [`floki_graph.world.build_room`](../graph/README.md#build-a-room) to enumerate the surfaces and props for each set. The identifiers in the scene tree still derive from the session, set and object IDs.

## Live viewport contracts

[ADR 0003](../../docs/adr/0003-live-companion-viewport.md) separates the disconnected C1 components from C2 transport integration and later device gates.

The [control lease](control_lease.blood) admits a single controller per session incarnation. The host supplies the project action list and the last presented key. C2 instantiates `ControlLease<K>` with the [interop frame key](../interop/viewport.blood) after the direct package grant. Only an authenticated presentation acknowledgement advances the observed key. The server orders press and release edges by ticket epoch and sequence, reserves queue space and supplies the rate decision at the sampled monotonic time.

Poll deadlines even during silence. The ticket expires at the deadline, with a five-minute ceiling per grant. Stop on focus loss, hidden tab, lost pointer lock, reload, disconnect or revocation. Queue saturation, sequence gaps and rate refusal also force neutral input. Drain `take_reset` through the priority path, release all listed buttons and centre axes before acquiring another ticket. The local owner can take over immediately and must explicitly enable remote control again.

### Access policy

The [authorization ledger](access_policy.blood) checks role, verified grant, host, session and active lease on each operation. Only trusted local ingress can use agent and operator grants. A read-only host blocks stepping, input, pins and other mutations. Recheck a silent controller with `refresh_control` on heartbeats and policy changes. A revoked or expired controller loses held input.

The trusted host supplies four independent random SipKeys for the bounded session, token, spent-exchange and revocation tables. Only tests use fixed keys. A verified exchange carries a short monotonic deadline of at most 15 minutes. Keep spent IDs and revocations until expiry. The ledger takes ownership of the supplied CSRF bytes, stores a digest and wipes the key. Pin the exact configured HTTPS authority. Mutations and upgrades require matching Origin and CSRF proof. A read without Origin needs an explicit same-origin Fetch Metadata signal.

These are disconnected contracts. The current loopback routes below do not enforce this policy. C2 must supply verified claims and time from native Blood JWT, crypto and TLS, apply the policy to every route and bind action admission to the official rate limiter.

### Disconnected review panel

[`ViewportPanel.render`](viewport_panel.blood) returns a document and its required Content-Security-Policy header. Use `.Hashes` for constant inline resources or supply a fresh per-response 128-bit nonce. The component has no route, external resources or network connection. Its exclusive 4K state disables controls before media setup.

The browser bindings consume trusted `floki:picture`, `floki:hit` and `floki:reset` events. They emit `floki:request` intents for seek, lossless still, paint, pick and pin. The future adapter must bind them to authenticated frame receipts, matching camera and time, and verified target IDs. A canvas paint does not certify physical presentation. WebCodecs accepts complete H.264 Annex B units, with PNG for stills, A/B and 1:1 inspection. C2 moves the document onto sealed `html.strict` contexts and tests it in Chrome.

Run `blood --frozen test pkg/companion/control_lease_tests.blood pkg/companion/access_policy_tests.blood pkg/companion/viewport_panel_tests.blood --engine native` to check the contracts, generated markup and CSP on the CPU.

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

The [Blood 0.0.26 HTTP manifest](https://github.com/anomalyco/blood/blob/v0.0.26/pkg/http/package.blood) declares `.Clock`, `.Fs`, `.Net`, `.Process`, `.Random` and `.Scheduler`. Both `server_tests.blood` and `reactor_tests.blood` reference Process. Floki currently permits only Fs, Stdio, Env and Net in this host. C2 requires a reviewed capability and lock change, including the HTTP TLS provider and watcher dependencies. Moving Process alone would still leave Clock, Random and Scheduler to handle. Upstream marks its TLS and cryptography pre-alpha and unaudited. Keep the product private and experimental.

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
