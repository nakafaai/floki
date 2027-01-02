# ADR 0003 | Live Companion viewport for native Steam games, Floki VFX and Nenek Sukahati cinema

**Decision date:** 30 December 2026
**Status:** C1, C2-A (native loopback transports and agent protocol), and C2-B (Windows D3D12 still review, browser presentation, and durable spatial feedback) are implemented. C3 native title loop motion and C4 remote/scale/release approval remain separate gates. See [ARCHITECTURE.md](../../ARCHITECTURE.md) for live workspace topology and capability ceilings.

## Decision

Play a Steam title in its native window and review films in Companion. A private browser or phone can observe the native producer and, with an explicit lease, send normalized game actions. A title can ship with the preview service absent; a public web edition is a separate product decision.

The first useful film demonstration is an agent edit that changes a real picture, followed by a pin on that exact exposure and a reproducible lossless crop. The game demonstration is a leased action observed in the native loop and reproduced from its input receipt. A digest, UI screenshot, or socket exchange alone proves neither.

Extend [ADR 0002](0002-unified-game-cinema-companion.md) with one renderer and one authoritative clock per producer. Use Blood 0.0.30 throughout the engine, hub, tooling, transports, access control, codecs, and native hosts; Blood emits only the browser bindings required for DOM, input, and platform media APIs. No additional application language, external TLS terminator, identity proxy, tunnel, or substitute watcher is part of the design. Official pre-alpha packages run in a private experimental profile with upstream warnings kept visible.

At C1, [PreviewHost](../../pkg/companion/preview.blood), [loopback routing](../../pkg/companion/server/loopback.blood), [dashboard](../../pkg/companion/dashboard.blood), and [hot reload](../../pkg/companion/hot_reload.blood) served single-connection snapshots without uniform read-only enforcement, safe HTML escaping, or slow-client isolation. C2 replaced them with strict typed HTML, uniform grant/read-only checks, bounded per-peer queues, and native TLS/HTTP2/WSS transports.

## Runtime ownership

Arrows show data flows; package imports follow [ARCHITECTURE.md](../../ARCHITECTURE.md).

```mermaid
flowchart TB
  subgraph Producers["One authoritative producer per independent cursor"]
    Title["Private title playtest root"] --> Game["Native title loop and Steam adapter"]
    Show["Nenek Sukahati typed episode"] --> Film["Episode production worker"]
    World["Floki world or VFX study"] --> Shot["Floki shot worker"]
    Game --> Render["Producer-owned simulation and GPU rendering"]
    Film --> Render
    Shot --> Render
    Render --> Present["Native presentation, HUD and audio"]
    Render --> Tap["Fenced output, ownership tables and frame receipt"]
  end
  Device["Shared adapter lease authority"] -->|admit or suspend| Render
  Device -->|exclusive| Offline["4K production, parity and benchmarks"]
  subgraph Private["Private Blood services"]
    Writer["Single durable session writer"] -->|accepted revision| Render
    Render -->|applied revision| Writer
    Tap -->|PNG, H.264 or PCM| Hub["Companion subscriptions and media budget"]
    Hub -->|leased actions| Game
    Hub -->|private seek| Shot
    Hub -->|private seek| Film
    Auth["TLS 1.3, JWT, policy and quotas"] --> Hub
    Hub --> Pins["Scoped pin and evidence ledger"]
  end
  Native["Local player"] -->|native input| Game
  Present --> Native
  Hub -->|pixels and status| Review["Local or authorized remote browser"]
  Review -->|presentation, pick or action| Auth
  Agent["Local agent via MCP and JSON-RPC"] -->|expectedRev and opId| Writer
  Writer -->|bounded scene changes| Agent
  Pins -->|feedback cursor and receipt| Agent
  Hub -->|redacted status only| Tracking["Tracking HTML"]
  Show -.->|approved pinned subset| Site["Public sukahati site"]
  Title -.->|separately approved export| Web["Optional WASM and WebGPU title"]
```

Operators register workers on a protected local channel using a one-use launch grant, incarnation, revisions, build ID, lock/asset digests, clocks, views, action list, and limits; missing or unrecognized authorization is rejected before opening the device. A browser cannot register workers, select paths, spawn processes, or submit code.

The hub and GPU workers have separate failure domains. Producers own thread-affine native handles, state, GPU resources, and audio. The single [journal writer](../../pkg/cli/session/journal.blood) validates mutations via [AgentSession](../../pkg/cli/session/core.blood). Consumer repos (`nakafaai/neneksukahati` and title repos) keep rules, show direction, and native player loops independent of Companion; only private playtest compositions link the hub, and public sites never broker private sessions. See [pkg/companion/README.md](../../pkg/companion/README.md) for current module layout.

## Package and capability decisions

Pin [Blood 0.0.30](https://github.com/anomalyco/blood/tree/c28f09053cb2fdabfd3bd6ee6aa8222ad3614309) and follow upstream [style](https://github.com/anomalyco/blood/blob/v0.0.30/docs/style.md) and [invariants](https://github.com/anomalyco/blood/blob/v0.0.30/docs/invariants.md).

| Facility | Runtime needs / grants | Role and constraints |
| --- | --- | --- |
| [`pkg/http`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/http/package.blood) | Clock, Fs, Net, Process, Random, Scheduler | `@derive(http.Api)` routes, `BoundServer.run_tls`, `SseHub.Memory`, `H2Config.streaming()`, RFC 6455 helpers. TLS needs `tls.Tls`. |
| [`pkg/tls`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/tls/README.md) | Fs, `tls.Tls` | TLS 1.3, X.509 chain, SANs, rotation via `tls.Unaudited` at CLI root. No client certs, resumption, 0-RTT, or OCSP/CRL. |
| [`pkg/tls/io`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/tls/io/package.blood) | Fs, Net, `tls.Tls` | Linear handshake/stream ownership, buffered ciphertext, deadlines, alerts, shutdown. |
| [`pkg/http/tls`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/http/tls/package.blood) | Clock, Fs, Net, Process, Random, Scheduler, `tls.Tls` | `http.tls.Live` for clients; server TLS uses `tls.Server` via `tls.Tls`. |
| [`pkg/html`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/html/package.blood) | Empty | Sealed `Html`, `Css`, `Js`, `Url` and `html.strict`; executable inputs stay constant. |
| [`pkg/jsonrpc`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/jsonrpc/package.blood), [`pkg/mcp`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/mcp/README.md) | Empty cores; Stdio (`mcp.stdio`) | Typed RPC and `2026-07-28` per-request metadata profile (`initialize` rejected). |
| [`pkg/jwt`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/jwt/README.md) | Empty caps + `crypto.Crypto` | Algorithm-pinned Ed25519 or HS256 grants via `crypto.Unaudited`; validates iss/aud/type/sub/exp/jti/scope. |
| [`pkg/crypto`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/crypto/package.blood), [`std.crypto`](https://github.com/anomalyco/blood/blob/v0.0.30/std/crypto/secret.blood) | Empty caps, explicit entropy | `std.crypto.Secret`, constant-time comparisons, wiping. Pre-alpha/unaudited; private experimental use only. |
| [`pkg/ratelimit`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/ratelimit/README.md) | Empty | GCRA `AtomicLimiter.allow` for leases, media, upgrades, retries, pins, and keyframes before allocation. |
| [`pkg/watch`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/watch/package.blood) | Clock, Env, Fs, reviewed FFI | OS file watches (IOCP, FSEvents, inotify) with overflow rescan; invalidates candidates only. |
| [`pkg/image`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/image/README.md) | Empty | Bounded pixel decode and PNG verification against [png.blood](../../pkg/interop/png.blood). |
| [`pkg/schedule`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/schedule/README.md) | Clock | Bounded retries, jitter, watch coalescing, and heartbeat deadlines. |
| [`pkg/verify`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/verify/package.blood) | Empty (test-only) | Property tests in `floki_verify` alongside seeded `std.Tape` checks. |
| [`pkg/ui/app`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/ui/app/package.blood) | Empty, UI FFI | Evaluated at C3 for native HUD/inspector; title loop stays authoritative. |
| [`std.SecureMap`](https://github.com/anomalyco/blood/blob/v0.0.30/std/map/secure.blood), `std.Redacted` | Random (fresh SipKeys) | Independently keyed bounded tables and redacted secret headers. |

### Capability amendment and implementation boundaries

Integrating `pkg/http` and `pkg/http/tls` amended [ADR 0002](0002-unified-game-cinema-companion.md) so `.Process` is permitted strictly on `floki_companion` and `floki_cli` (passing only to those official HTTP packages and trusted CLI builds, enforced by `floki check-dag` and `floki check-arch`; the daemon spawns zero processes). All 40 Layer 0-4 libraries keep `caps: []`.

- **C2-A (loopback transports and agent protocol):** Implemented in [hub.blood](../../pkg/companion/hub.blood), [connections.blood](../../pkg/companion/connections.blood), [media.blood](../../pkg/companion/media.blood), [grants.blood](../../pkg/companion/grants.blood), [websocket.blood](../../pkg/companion/websocket.blood), [h2_media.blood](../../pkg/companion/h2_media.blood), [viewport_index.blood](../../pkg/companion/viewport_index.blood), [pins.blood](../../pkg/companion/pins.blood), and [agent.blood](../../pkg/cli/preview/agent.blood). Because Blood 0.0.30 `BoundServer.run_tls` returns 501 on TLS Upgrade by design, WebSocket controls (`--control-port`) and ALPN `h2` media (`--media-port`) run on separately accepted native TLS listeners.
- **C2-B (Windows still review):** Opts in to D3D12 under an operator reservation in [pkg/cli/mcp/cli.blood](../../pkg/cli/mcp/cli.blood), verifying executable and lock digests before starting the device worker. Verified locally on Windows RTX 4070 Ti + Chromium against raw readbacks, cut seeks, competing agent edits (`stale_revision`), spatial picking, and restart crop recovery; see [pkg/companion/README.md#review-a-production-still-on-windows](../../pkg/companion/README.md#review-a-production-still-on-windows).

## Protocol invariants

Route tables, wire byte limits, CSRF headers, and method schemas live in [pkg/companion/README.md](../../pkg/companion/README.md) and [docs/agent-session.md](../agent-session.md#viewport-methods). The architectural invariants locked here are:

1. **Three distinct revision clocks:** `acceptedRev` advances on durable journal commit, `appliedRev` on first rendered result, and `displayedRev` on presentation acknowledgement. Failures retain the last good picture and its original [FrameKey](../../pkg/interop/viewport/contract.blood).
2. **Exact rational time and immutable pins:** [RationalRate.frame](../../pkg/core/clock.blood) partitions exposures into exact 240 Hz tick and 48 kHz sample spans. Spatial pins freeze the displayed key, invert crop/transform to source pixels, resolve `StableId` via that frame's generation table, flag ambiguity, and never redirect to newer pixels.
3. **Bounded incremental agent protocol:** [Typed viewport delta](../../pkg/interop/viewport/delta.blood) (`session.describe`, `scene.diff`, `feedback.since`, `feedback.get`, `replay.receipt`, `evidence.get`, `scene.edit`) caps pages at 4 KiB / 32 items with stringified `u64` cursors, `expectedRev` + `opId` idempotency, and `resync_required` on cursor gaps.
4. **Separated transport flows and framing:** Endpoints live under `/v1` (`/v1/s/{session}/control`, `/events`, `/snapshot`, `/media`, `/motion`) with 16 KiB header / 1 MiB body limits, per-peer deadlines, and separate queues so frames never stall key releases or event recovery. Binary [Wire v1 (`FLVP`)](../../pkg/interop/viewport/wire.blood) carries Config, Frame (H.264 Annex B with SPS/PPS on IDR), Still (lossless PNG), Audio (48 kHz PCM), Discontinuity, and End records; WebCodecs decodes Annex B directly over a secure context.

| Native path | Transport invariant |
| --- | --- |
| HTTPS API / SSE | `BoundServer.run_tls` over [TLS 1.3](https://www.rfc-editor.org/rfc/rfc8446) + bounded `SseHub.Memory` with `Last-Event-ID` resume or gap `reset`. |
| Streaming HTTP/2 | Separate `http.accept_tls` requiring ALPN `h2` (`H2Config.streaming()`) with consumption-gated flow credit. |
| WSS control | Separate [RFC 6455](https://www.rfc-editor.org/rfc/rfc6455) over `tls.io.Handshake` + `http.Duplex`, single-use CSRF-minted upgrade ticket, no extensions. |

## Security, roles and exclusive 4K lease

Default to private IPv4 loopback; gate remote binds behind an explicit experimental profile. Validate [JWTs](https://www.rfc-editor.org/rfc/rfc8725) with fixed per-key algorithms, calendar + monotonic lifetime bounds, and revocation tombstones in [access_policy.blood](../../pkg/companion/access_policy.blood). Enforce [OWASP CSRF](https://cheatsheetseries.owasp.org/cheatsheets/Cross-Site_Request_Forgery_Prevention_Cheat_Sheet.html), [WebSocket security](https://cheatsheetseries.owasp.org/cheatsheets/WebSocket_Security_Cheat_Sheet.html), exact `Host`/`Origin` + Fetch Metadata, `Secure`/`HttpOnly`/`SameSite` cookies, and a [strict CSP](https://developer.mozilla.org/en-US/docs/Web/HTTP/Guides/CSP) header.

| Role | Maximum authority |
| --- | --- |
| Viewer | Authorized pixels and redacted status; local pause affects only received media. |
| Reviewer | Viewer rights plus inspection, private seek, approved layers, crops, and pins. |
| Playtester | Viewer rights plus explicit control requests and leased sandbox actions. |
| LocalAgent | Scoped inspection, feedback, stepping, journal edits, and evidence on trusted local ingress. |
| LocalOperator | Register known workers, revoke grants, and reserve devices on trusted local ingress. |

Read-only hosts block all mutations, stepping, seeks, and controls; no role grants OS commands, builds, export, or publication. [Playtest control](../../pkg/companion/control/lease.blood) admits one controller for at most 5 minutes bound to grant, scope, epoch, and displayed key; gaps, timeouts, focus loss, disconnect, or local takeover force neutral state immediately.

### Exclusive 4K device lease

A running hub conveys no GPU permission; production rendering, parity, and benchmarks hold an exclusive adapter lease:

1. Key admission by adapter identity, incarnation, owner, job, priority, expiry, and heartbeat; stale heartbeats require liveness and fence checks.
2. Before granting production, neutralize input, stop preview draws, drain GPU fences and encoder slots, retire staging/surfaces, and suspend background browser GPU work while keeping retained evidence readable.
3. Enforce overflow-checked budgets across VRAM, CPU staging, encoded buffers, egress, encoder slots, and decode backlog; unknown or stale telemetry denies admission.
4. Target ~720p30 with two in-flight images initially, dropping raw frames before encode and degrading cadence/resolution before production quality (proposed LAN play gate: p95 < 100 ms at 30 fps over 10 minutes; fall back to review-only if unmet).

## Implementation and evidence gates

- **C1 | Contracts and disconnected controls (Shipped):** CPU contracts, synthetic fixtures, MemFs, seeded properties, and hostile inputs covering framing splits, bounds, stale epochs, clock partitions, spatial ambiguity, pagination, retry idempotency, lease loss, role denials, and CSP.
- **C2 | Real picture, reviewed packages and durable feedback (Shipped):** C2-A proves native loopback HTTPS, WSS, HTTP/2, SSE replay/gaps, JWT/CSRF/revocation/GCRA limits, multi-peer isolation, read-only guards, and atomic pins; C2-B proves Windows D3D12 still capture byte-for-byte in Chrome against GPU readback across cut seeks, concurrent edits, spatial picking, and restart crop recovery.
- **C3 | Native Steam playtest and motion (In progress):** [Companion motion](../../pkg/companion/README.md#local-motion-from-a-native-host) accepts completed H.264 Annex B packets from [DxFrameEncoder](../../pkg/gpu/dx/video/encode.blood) paired with exact [player](../../pkg/player/playback.blood) 48 kHz stereo spans over loopback FLVP (CPU transport proven through End in `motion_loopback_tests.blood`). Remaining proof: fenced pre-present HUD surface tap (no desktop capture), independent NVENC and VideoToolbox runs, pacing/latency under load, `pkg/ui/app` evaluation, and pinned Steam [lifecycle](https://partner.steamgames.com/doc/sdk/api), [overlay](https://partner.steamgames.com/doc/features/overlay), and [Steam Input](https://partner.steamgames.com/doc/features/steam_controller).
- **C4 | Independent episode, remote and scale gates (Open):** Pinned `nakafaai/neneksukahati` typed episode parity (0 LSB structural moves, SSIM >= 0.85 where intentional, 1:1 review); second-device direct native TLS hostile/expiry tests; live 4K exclusivity under multi-client load; and strict isolation of public web and optional WASM/WebGPU editions.
