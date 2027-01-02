# ADR 0003 | Live Companion viewport for native Steam games, Floki VFX and Nenek Sukahati cinema

**Decision date** 30 December 2026
**Status** C2-A integrates the native loopback transports and agent protocol. C2-B verifies a local Windows still, browser presentation and durable spatial feedback. The native title loop, motion and release approval have separate gates.

## Decision

Play a Steam title in its native window. Review a film in Companion. A private browser or phone can observe the native producer and, with an explicit lease, send normalized game actions. A title can ship with the entire preview service absent. A public web edition is a separate product decision.

The first useful film demonstration is an agent edit that changes a real picture, followed by a pin on the exact exposure and a reproducible lossless crop. The game demonstration is a leased action observed in the native loop and reproduced from its input receipt. A digest, UI screenshot or successful socket exchange alone proves neither.

Extend [ADR 0002](0002-unified-game-cinema-companion.md) with one renderer and one authoritative clock per producer. Use Blood 0.0.30 throughout the engine, hub, tooling, transports, access control, codecs and native hosts. Blood emits only the browser bindings required for DOM, input and platform media APIs. No additional application language, external TLS terminator, identity proxy, tunnel, Tailscale service or substitute watcher is part of the design. Adopt the official pre-alpha packages in the private experimental profile. Keep their upstream warnings and release risks visible.

### What changes from the current host

At [the C1 base](https://github.com/nakafaai/floki/tree/9b06a4720c0612476d0921bb6e63015d6821f8b0), [PreviewHost](../../pkg/companion/preview.blood) sets a native-active flag and records a pose and digest. [The loopback server](../../pkg/companion/server/loopback.blood) serves one connection at a time with text responses and a finite event snapshot. [The dashboard](../../pkg/companion/dashboard.blood) builds markup from pass and pin data. [RPC](https://github.com/nakafaai/floki/blob/9b06a4720c0612476d0921bb6e63015d6821f8b0/pkg/companion/rpc.blood) protects pin writes but still permits stepping in read-only sessions. [Hot reload](../../pkg/companion/hot_reload.blood) validates candidate metadata. None of those paths establishes moving pixels, safe remote access or a loaded replacement module.

C1 exposes no new route. It does not fix those old paths in place. C2 must replace unsafe DOM insertion, enforce the same policy on all old and new methods, and isolate slow clients before attaching this viewport.

## Runtime ownership

Arrows are data flows. Package imports follow the reviewed manifest graph.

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

An operator registers known workers through a protected local channel. A producer presents a one-use launch grant, project and session incarnation, engine and project revisions, build ID, lock and asset digests, clocks, views, action list and limits. Reject unrecognized versions or missing authorization before opening the device. A browser cannot register a worker, select a filesystem path, spawn a process or submit code.

The hub and GPU workers have separate failure domains. The producer owns thread-affine native handles, deterministic state, graphics resources and audio. Bounded messages carry data and typed intents. The single [journal writer](../../pkg/cli/session/journal.blood) validates mutations through [AgentSession](../../pkg/cli/session/core.blood). Attached stdio clients talk to that writer. A standalone writer can instead publish immutable checkpoints to a read-only preview consumer.

## Repository map

Names below locate responsibilities. Entries marked `+` are planned after C1. The show repository is `nakafaai/neneksukahati`. Resolve show packages from the workspace at the pinned revision. A title substitutes its own slug and dependency pins.

```text
repos/
  floki/
    workspace.blood  package.lock  blood-lint.json
    docs/adr/0003-live-companion-viewport.md
    pkg/
      core/{clock,identity}.blood
      graph/{game,game_input,game_save}.blood  game/{controller,replay}.blood
      cinema/  audio/  rig/  physics/  ink/  visibility/  vfx/  hud/
      interop/{viewport,viewport_wire,viewport_delta,png,mux,mux_annex,mux_tables,mux_write}.blood
      companion/{control_lease,access_policy,viewport_panel,server,dashboard,preview,rpc,hot_reload}.blood
      + companion/{hub,connections,media,pins}.blood
      cli/{session_cli,session_api,session_journal,mcp_stdio,dag,dag_manifest,source_audit}.blood
      + cli/{preview_worker,preview_film,preview_agent,preview_game}.blood
      desktop/{entry,live,controls,fps_host}.blood  steam/{loader,client_provider}.blood
      + desktop/playtest.blood  + render/viewport_output.blood
      render/{npr_pipeline,tide_view,tide_desktop}.blood
      gpu/{driver,dx_frame_video_encode,dx_encode_packet,apple_stream,apple_stream_write}.blood
      + gpu/{video_receipt,viewport_tap}.blood  + verify/viewport_properties_tests.blood
      mobile_web/{web_host,wasm_entry,exporter}.blood
  neneksukahati/
    workspace.blood  package.lock  shows/sukahati/{assets,references,seasons/s01}/
    engine/{story_contract,directing,stage,casting,locations,prefabs,wardrobe}/
    engine/{character,entities,manifestations,world_props,world_nature}/
    engine/{runner,production,delivery,quality,evidence,eleven}/
    + engine/story_contract/preview_selection.blood
    + engine/directing/preview_camera.blood
    + engine/production/preview.blood
    + engine/evidence/preview_receipt.blood
  <game-slug>/                           + one repository per title
    workspace.blood  package.lock  blood-lint.json  assets/  levels/  replays/  delivery/
    pkg/rules/{package,world,actions}.blood
    pkg/presentation/{package,scene,hud}.blood
    pkg/player/{package,main}.blood
    pkg/playtest/{package,main,companion}.blood
  sukahati/                              independent public consumer
    neneksukahati.sha  workspace.blood  package.lock  neneksukahati/  blood/{parlor,browser}/
    native/  src/scene/  scripts/  tests/  assets/room/
```

The title's player and private playtest compositions share the same pure rules, presentation and native loop. Only the private composition links to the hub. Keep saves isolated and disable achievements, cloud writes and publication during testing. The website consumes an approved pinned subset through its own pipeline. It has no route into the private hub. Standalone HTML records assignments and decisions with reauthorized evidence IDs.

## Package and capability decisions

Use [the release source](https://github.com/anomalyco/blood/tree/c28f09053cb2fdabfd3bd6ee6aa8222ad3614309), the matching standard library and the upstream [style](https://github.com/anomalyco/blood/blob/v0.0.30/docs/style.md) and [invariants](https://github.com/anomalyco/blood/blob/v0.0.30/docs/invariants.md). Capability lists below describe tagged runtime manifests. Adoption dates are integration gates, never a claim that C1 already imports the package.

| Facility | Declared runtime needs or grants | Adoption and reason |
| --- | --- | --- |
| [`pkg/http`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/http/package.blood) | Clock, Fs, Net, Process, Random, Scheduler | C2 derives typed routes and clients with `@derive(http.Api)`. Use `BoundServer.run_tls` for HTTP/1.1, bounded `SseHub.Memory` for persistent metadata and `H2Config.streaming()` for media. TLS entry points also require the `tls.Tls` capability. Use the RFC 6455 handshake and frame helpers for controls. WebSocket handshakes also use unaudited crypto. |
| [`pkg/tls`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/tls/README.md) | Fs and the `tls.Tls` capability for TLS operations | C2 configures TLS 1.3, X.509 chain, subject alternative names, trust roots, validity time and certificate rotation. `tls.Server` values are opened and closed through `tls.Tls`; the CLI preview root supplies the pre-alpha `tls.Unaudited` layer. The tag lacks client certificate authentication, resumption, 0-RTT and OCSP/CRL checking. |
| [`pkg/tls/io`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/tls/io/package.blood) | Fs, Net and `tls.Tls` for handshake and stream operations | C2 owns the linear handshake and stream, buffered ciphertext, deadlines, alerts and shutdown. |
| [`pkg/http/tls`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/http/tls/package.blood) | Clock, Fs, Net, Process, Random, Scheduler and `tls.Tls` | Provide `http.tls.Live` at the HTTP client edge. Server TLS uses `tls.Server` through `tls.Tls`. Keep client and server evidence distinct. |
| [`pkg/html`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/html/package.blood) | Empty | C2 uses sealed `Html`, `Css`, `Js` and `Url`, `html.strict` interpolation, validated attributes and context-specific encoding. Keep executable inputs constant. |
| [`pkg/jsonrpc`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/jsonrpc/package.blood) and [`pkg/mcp`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/mcp/README.md) | Empty for both cores, Stdio for `mcp.stdio` | C2 maps typed params, IDs, structured failures and cancellation into one local agent session. Serve only the modern 2026-07-28 discovery and per-request metadata profile; reject handshake-era initialize requests. Expose only approved methods per transport. |
| [`pkg/jwt`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/jwt/README.md) | Empty package caps and the `crypto.Crypto` capability | C2 uses typed verifying keys and algorithm-pinned EdDSA over Ed25519 or an independently keyed HS256 profile. Signing and verification need `crypto.Crypto`; the Companion grant issuer supplies the `crypto.Unaudited` layer. Validate issuer, audience, type, subject, lifetime, unique ID and session binding before constructing claims. |
| [`pkg/crypto`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/crypto/package.blood) and [`std.crypto`](https://github.com/anomalyco/blood/blob/v0.0.30/std/crypto/secret.blood) | Empty package caps, explicit host entropy for generation | C1 uses `std.crypto.Secret`, constant-time digest comparison and volatile wiping. The grant issuer supplies the `crypto.Unaudited` layer for `crypto.Crypto` explicitly and keeps key material linear. JWT, crypto and every TLS layer are early pre-alpha and unaudited. Upstream advises against production use. |
| [`pkg/ratelimit`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/ratelimit/README.md) | Empty | C2 supplies GCRA `AtomicLimiter.allow` at the lease rate seam and weighted budgets for media, upgrades, retries, pins and keyframes. Limit admission before allocating per-client state. |
| [`pkg/watch`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/watch/package.blood) | Clock, Env, Fs, reviewed FFI for watch and walk | C2 consumes kernel notifications via Windows ReadDirectoryChanges and IOCP, macOS FSEvents or Linux inotify and epoll. Rescan on overflow. A notification invalidates a candidate only. |
| [`pkg/image`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/image/README.md) | Empty | C2 bounds decoded pixels and checks lossless PNG output against [the existing RGBA8 codec](../../pkg/interop/png.blood). Restrict JPEG to labeled thumbnails. |
| [`pkg/schedule`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/schedule/README.md) | Clock | C2 drives bounded retries, reconnect jitter, watch coalescing and heartbeat deadlines. Never retry a mutation under a new ID after an ambiguous commit. |
| [`pkg/verify`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/verify/package.blood) | Empty | Already test-only in [`floki_verify`](../../pkg/verify/package.blood). C1 uses seeded `std.Tape` properties and existing Floki verification helpers. C2 adds official shrinking properties in the authorized verification package. |
| [`pkg/ui/app`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/ui/app/package.blood) | Empty, UI dependency with FFI | C3 evaluates the native HUD and inspector with `ui.app`, `ui.Session` and `ui.WindowHost`. Prove platform support, focus, presentation cost and teardown before claiming native coverage. Keep the title loop authoritative. |
| [`std.SecureMap`](https://github.com/anomalyco/blood/blob/v0.0.30/std/map/secure.blood), `std.Redacted` | Random for fresh SipKeys | C1 accepts independently keyed bounded tables and redacts secret headers. C2 supplies unpredictable per-hub keys. Fixed seeds belong only to tests. Redaction prevents accidental display and does not erase storage. |
| `std.bytes.Bytes`, `Reader`, `std.mem.Arena`, `@budget`, `MemFs`, `blood profile` | No new C1 host grant | Scope metadata scratch to one synchronous write. Return owned records. Enforce zero heap allocations in header test wrappers. Use simulated files and clocks, then profile the measured path before tuning. |

### Dependency boundary

The [workspace](../../workspace.blood), [grant list](../../pkg/cli/dag.blood), [manifest checker](../../pkg/cli/dag_manifest.blood) and [source policy](../../pkg/cli/source_audit.blood) govern imports. The merged C1 base has 36 members, 143 direct workspace grants, the four [locked packages](../../package.lock) and every capability ceiling. [Interop](../../pkg/interop/package.blood) keeps `caps: []` with core, math and graph. [Companion](../../pkg/companion/package.blood) retains core, math, graph, gpu, render and verify. At C1 the runtime ceiling was Fs, Stdio, Env and Net. The host grants below supersede that baseline.

C2-A starts from [#175](https://github.com/nakafaai/floki/pull/175), including #136 and C1. The single new workspace edge `companion -> interop` brings the count to 144. All 30 libraries keep empty caps. [The lock](../../package.lock) pins 19 packages, including the transitive `watch -> walk -> git.config` chain. The workspace grants walk Env, Fs and FFI. Watch and walk declare no C sources or libraries.

**Reviewed host capabilities.** The HTTP and HTTP TLS manifests require Clock, Fs, Net, Process, Random and Scheduler. Only Companion and CLI add those to their host ceilings. Process passes from CLI to Companion and from Companion to those two official HTTP packages only. The daemon never spawns a process. Manifest checks reject other recipients, extra capabilities and duplicates. Source audit pins all manifest bytes and the lock. Only `verify` is test-only. The private experiment carries the full upstream pre-alpha and unaudited cryptography warning.

C3 reviews the private `cli -> desktop` composition, including the desktop host caps and FFI. Desktop remains independent of networking. Neither game logic nor the public website imports Companion. Keep GPU ownership and native FFI in their reviewed hosts.

### C2-A implementation boundary

C2-A adds the [session hub](../../pkg/companion/hub.blood), [HTTP reactor](../../pkg/companion/connections.blood), [media framing](../../pkg/companion/media.blood), [input watcher](../../pkg/companion/hot_reload.blood), [credential issuer](../../pkg/companion/grants.blood) and [agent protocol](../../pkg/cli/preview/agent.blood). All listeners bind to IPv4 loopback. The standalone preview starts with no published exposure. An HTTP 204 and a null displayed revision are the expected results until a native producer supplies verified bytes and acknowledges presentation.

The [operator guide](../../pkg/companion/README.md) lists the optional ports and trust model. The primary server runs native HTTP/1.1 with optional TLS 1.3. On Blood 0.0.30, TLS Upgrade through `BoundServer.run_tls` returns 501 by design. The CLI preview root supplies `tls.Unaudited` for `tls.Tls`. A separately accepted [control socket](../../pkg/companion/websocket.blood) drives `tls.io.Handshake` and `http.Duplex`, preserving unread frames through the 101 response. A separately accepted [media socket](../../pkg/companion/h2_media.blood) requires positive ALPN selection of `h2`. A stalled reader has its own cursor and deadline. Avoid signaling the SSE reactor while holding the hub mutex.

The [viewport index](../../pkg/companion/viewport_index.blood) records the producer incarnation, applied scene digest, last acknowledged frame and bounded evidence and replay references. The [durable pin path](../../pkg/companion/pins.blood) verifies the sidecar before notifying readers. A pin without a framed exposure cannot prove a displayed exposure. Stdio offers the six scoped read methods and `scene.edit`. Both [MCP and JSON-RPC](../../pkg/cli/mcp/protocol.blood) use the existing journal for retry identity and atomic commit. [Generated framing tests](../../pkg/verify/viewport_properties_tests.blood) stay in the pure verifier. [Lease and JWT properties](../../pkg/companion/viewport_properties_tests.blood) live in Companion to avoid introducing a reverse dependency.

All selected packages compile on Windows with the tagged toolchain. The Windows command-line interface reports the following host restriction when asked to run a rewrite.

```json
{"ok":false,"error":"usage","message":"`blood rewrite` requires Linux or macOS on a live filesystem","committed":[]}
```

Run those checks with the checksum-pinned Linux release on the same Git tree. This host restriction does not require replacing a runtime package.

The tests cover native loopback HTTPS, WSS, HTTP/2 streaming across receive windows, SSE replay and gaps, revocation, hostile HTML, kernel changes and exact PNG round trips with synthetic input. C2-B retains the real GPU producer, matching Chrome presentation and crop comparison. Keep remote admission, production rendering, release decisions and human approval separate.

### C2-B implementation boundary

The [Windows review profile](../../pkg/companion/README.md#review-a-production-still-on-windows) opts in to D3D12 under an operator reservation. The [CLI](../../pkg/cli/mcp/cli.blood) verifies the approved executable digest and reviewed lock, owns the device on the entry thread and supplies a single staged picture at a time. The [HTTP reactor](../../pkg/companion/listener.blood) takes ownership of the bound listener and optional TLS identity. Only requests, validated pictures and metadata cross the hub mutex. No capability or package edge changes for this profile.

The source is immutable during a run. Writers serialize whole requests against the journal, including replay before mutation. The [producer](../../pkg/companion/producer.blood) stages the complete world and evaluates the normal production path at the requested absolute frame. It rechecks the input bytes, journal and request epoch before committing. A new review process checks the exact prefix of normalized operation and reply digests. Until its replacement verifies, the previous checkpoint remains authoritative. The operator controls executable replacement across process restarts. No socket can initiate a build, swap a DLL or authorize a worker.

The [private panel](../../pkg/companion/viewer/transport.blood) verifies a still before painting and reports the canvas digest under a per-window ordinal. This is a cooperative presentation acknowledgement. Independent evidence requires comparing the entire browser pixel buffer against the matching [retained readback](../../pkg/companion/viewport_index.blood). [Spatial feedback](../../pkg/companion/pins.blood) binds an earlier acknowledged exposure to its original projection, target and crop even if a newer revision has become current. The historical scope remains usable for its retained evidence and feedback. Mutations still require the active scope.

C2-B covers the lossless still path on Windows, first part, IMAX view, 60 fps scene clock. The D3D12 device backend name includes NVENC, but this path submits no encoder work. The native title loop, motion codecs, Steam, remote admission and visual approval remain separate gates.

### C2-B Windows verification

The [tested source](https://github.com/nakafaai/floki/tree/6b53fa526e5f347074477cee18735cf3fa313615) used Blood 0.0.30, the [calibration room](https://github.com/nakafaai/floki/blob/6b53fa526e5f347074477cee18735cf3fa313615/examples/room.json), D3D12 on a GeForce RTX 4070 Ti and a local Chromium 152 viewport. The development executable had SHA-256 `a614ce13c49441cfae7bc38e91af51683e07c30df45912043dde7e60db16c25d` and the lock had SHA-256 `742ba026997942ba02b0f2faa9db98bd9c9c8334dcd0e04469a2f2c9e95d1637`. Rebuilds and new sessions have their own identities.

1. Follow the [private review procedure](../../pkg/companion/README.md#review-a-production-still-on-windows). Wait for the acknowledged receipt on the picture canvas. Read its full 1032 by 720 RGBA buffer with `getImageData` and compare it byte for byte with the corresponding `<receipt>.rgba` file. All 2,972,160 bytes matched on the opening frame, the edited frame and the recovered pinned frame. This tests browser pixels before display scaling.
2. Seek from wide frame 59 to detail frame 60 and back. The two wide readbacks had distinct receipts and identical pixels. From two connected stdio editors, submit competing 43 mm and 50 mm focal lengths for the wide camera at revision 0. The 43 mm edit committed, the second returned `stale_revision`, and the browser displayed revision 1. An out-of-range 1001 mm edit preserved the viewport index and picture.
3. Select the earlier wide frame at revision 0. The gauge block at source pixel (555, 334) resolved without ambiguity. In a disposable session, an unavailable ledger prevented the save and left no visible pin. Retrying after restoring the destination produced one pin. The [transaction tests](../../pkg/companion/pins_tests.blood) also check the event cursor on failure.
4. Stop the listener, restart with the same journal and a fresh grant, and open the saved pin. The original tick 236 and half-open crop `[523, 588) × [302, 367)` survived. All 16,900 bytes of the decoded crop matched the corresponding source rows before and after restart. A historical `feedback.get` returned the same provenance and crop digest. Following the new incarnation reproduced the edited frame.

| Exposure | SHA-256 of decoded RGBA |
| --- | --- |
| Wide 59, revision 0 | `bf6df24b78fd410f2b049fb5a64f9f2da6b415e8169ca5fbb07bfc03efa65423` |
| Detail 60, revision 0 | `28eb6fefad384954a4938f698b145a55e009681e79d248b21388ba301f210e73` |
| Wide 59, revision 1 | `04c393ff7e7afa0348fe7cac0e1c576b35c19ccf90a2c5c93ef876e73af2e6d9` |
| Gauge block crop, revision 0 | `e90ea04bc2d02af7387e5f6f594226dbd7d9b75a45576f4496f9f1c4c7f8ee68` |

## Session, time and spatial evidence

1. A durable commit and readback advances `acceptedRev`. Validate locks, assets, ABI and schema before staging. Retire affected resources and apply changes at a safe tick or shot boundary. The first successful result advances `appliedRev`. A per-viewer presentation acknowledgement advances `displayedRev`. Keep the last good picture and its original key on failure.
2. [FrameKey](../../pkg/interop/viewport/contract.blood) binds project, session, incarnation, producer build, applied revision, presentation epoch, view, request and frame sequence. Keep the linear epoch guard outside saved state. Seek, rollback, profile change and recovery each consume a fresh epoch. Reject late completions and retire an exhausted stream. A restart gets a new incarnation.
3. [RationalRate.frame](../../pkg/core/clock.blood) partitions absolute exposures into independent half-open tick and 48 kHz sample intervals. At 30 fps frame 120 owns ticks `[960,968)` and stereo pairs `[192000,193600)`. Fractional rates retain phase across cuts. Use `time_at` for camera evaluation. Repeating a picture on a faster display never repeats its samples. Keep story time separate from decode time, presentation timestamps and acknowledgement order.
4. A receipt resolves to retained provenance, camera and projection, near and far planes, seed, shot and part, frame and sample ranges, display and encoded extents, view, layer, color transform, backend, quality, ID generation and original-resolution pixels. Freeze the displayed key on a click. Invert crop, rotation and painted rectangle. Reject bars, sample the top-left integer pixel at its centre and retain the whole mapped footprint. Resolve temporary slots through that generation's StableId table. Preserve surface, reflected subject, instance, world hit, primitive and barycentrics when known. Flag multisample or transparent ambiguity. Refine at lossless 1:1. A missing target stays absent. Return `frame_expired` or reproduce that exact exposure. Never choose the first entity, synthesize IDs or redirect a pin to newer pixels.
5. The versioned pin ledger records the receipt, source crop and digest, severity, author and note under project and revision. Limit count and serialized bytes. Advertise a new pin only after durable readback. A failed write emits no event. Preserve existing sidecars in their original scope. Keep note contents and private frame bytes out of general logs.

Use [the typed protocol](../../pkg/interop/viewport/delta.blood) for small agent responses. `session.describe` carries the three revisions, displayed key, authorized capabilities and cursors. `scene.diff` binds a base revision and cursor to scoped StableId changes, paths, units, removals and digest. `feedback.since` pages short summaries independently. Fetch a specific crop reference with `feedback.get`. `replay.receipt` identifies the input interval and first divergence. `evidence.get` returns a scoped opaque reference. Cap result pages at 4 KiB of compact JSON or 32 changes, whichever comes first. The cursor identifies the last change delivered, including pages within a revision. A gap yields `resync_required`. Describe again and recover a scoped snapshot.

Every durable mutation checks `expectedRev` and `opId` against normalized input bytes under the single writer. A matching retry returns its original receipt even after later edits. Conflicting reuse fails. Failures give code, field, expected, actual and next action. Use one notification per durable pin or resolved result. Recover by cursor after reconnect. Compare before and after at the same camera and time, and record the human decision separately.

## Delivery and backpressure

Preserve the existing 16 KiB HTTP header and 1 MiB request limits, tighten controls further, reject duplicate or conflicting framing and give each peer read, write and idle deadlines. Authorize before lookup. Serve versioned discovery, snapshot, event, media and control routes under `/v1`; `/v1/s/{session}/control` and `/v1/s/{session}/events` carry the control and event flows. Unknown routes return 404. Use bounded queues and separate flows so a full picture cannot block key releases, event recovery or another viewer.

| Native path | Contract and upstream limit |
| --- | --- |
| HTTPS API and SSE | [`BoundServer.run_tls`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/http/server/server.blood) runs HTTP/1.1 over [TLS 1.3](https://www.rfc-editor.org/rfc/rfc8446). Use a real `SseHub.Memory` per reactor. Bound topics, heartbeat and pending events. Resume by `Last-Event-ID` or report a gap. Carry metadata only. |
| Streaming HTTP/2 | [`http.accept_tls`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/http/h1/socket.blood) owns a separately accepted connection. Require negotiated `h2` for `H2Config.streaming()`. Dispatch HTTP/1.1 explicitly when negotiated. Return stream credit only after consumption. An HTTP/1.1 streaming response uses correct chunk framing and no simultaneous Content-Length. |
| WSS control | The tagged [TLS server test](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/http/server_tests.blood#L631) expects **501 on Upgrade**. Keep the [RFC 6455](https://www.rfc-editor.org/rfc/rfc6455) channel on an explicitly owned native TLS stream. Use `tls.io.Handshake`, `http.parse_head`, `http.write_websocket_upgrade`, [`Duplex.from_tls`](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/http/server/duplex.blood) with unread bytes, and [the frame helpers](https://github.com/anomalyco/blood/blob/v0.0.30/pkg/http/websocket.blood). Prove the 101 flush, masking, continuation, ping, close, payload caps, timeout and teardown under TLS. Disable compression extensions. |
| Endpoint ownership | One accept owner per listener. Separate native listeners require an explicit page Origin and target authority pair, matching certificates, restricted CSP and credentials scoped to that endpoint. C1 accepts one exact same-origin pair. Test every additional pair before enabling it. Keep browser access closed on negotiation failure. |

[Wire v1](../../pkg/interop/viewport/wire.blood) starts with `FLVP`, `version:u8`, `kind:u8`, `flags:u16`, `headerBytes:u32` and `payloadBytes:u32` in network order. The 16-byte prefix excludes the following UTF-8 metadata and raw payload. The six kinds in order are Config, Frame, Still, Audio, Discontinuity and End, numbered from one. Frame flag 1 means actual IDR. All other flag bits are reserved and rejected. The metadata includes the exposure key, configuration, codec, color, extent, PTS, DTS, duration and timescale. Encode every 64-bit counter as a canonical unsigned decimal string.

Reject invalid headers before reading metadata and invalid metadata before collecting payload. Limits are 4 KiB metadata, 4 MiB H.264, 64 MiB PNG, 256 KiB stereo PCM, 16,384 on either axis and 16,777,216 decoded pixels. Check actual codec headers too. Reject data before Config, a broken epoch or sequence, partial EOF and trailing records after End. Require fresh Config and IDR after discontinuity. A decoder retains at most one incomplete record and returns one owned record at a time across arbitrary splits.

Start with a lossless GPU still. Motion uses complete H.264 Annex B access units, no reordering, SPS and PPS with actual IDR, and a codec string derived from SPS. Probe [WebCodecs AVC](https://www.w3.org/TR/webcodecs-avc-codec-registration/) support over a secure context. Omit the AVC description for Annex B. Convert timing to safe microseconds once, close displayed frames, bound pending decodes and reset on seek. Use lossless PNG on settle, unsupported video or link pressure. Add a real fragmented MP4 writer only if buffered playback requires MSE. The existing file MOV writer cannot serve as streaming fragments.

For sound, label silent review. Synchronized review uses authorized recorded programme samples, tagged by sample interval and epoch. Begin after user activation, use the audio cursor for playback, expose drift and underruns and flush both queues on seek. The 48 kHz PCM profile is for review. Verify sync, levels, clipping and picture against decoded delivery media for approval.

## Security and control

Default to private loopback. Gate any direct remote bind behind an explicit operator-selected experimental profile with protected key material and trusted device provisioning. Separate browser, producer and local agent channels. Use [JWT best current practices](https://www.rfc-editor.org/rfc/rfc8725), fixed trusted algorithms per key, distinct token purposes and a trusted calendar clock. Bound the verified remaining lifetime again on a monotonic clock. Never let a header choose a verification algorithm, arbitrary key URL or project. Refuse missing trust, wrong issuer or audience, expired credentials and unknown session incarnations.

The [C1 ledger](../../pkg/companion/access_policy.blood) consumes verified claims. C2 supplies the verifier. Check claims, role, current host policy, session policy and live lease on every action and subscription renewal. Authorization covers discovery, health, events, thumbnails, evidence, reads and writes. The server obtains the grant ID from an authenticated channel. A user-provided ID alone proves nothing.

| Role | Maximum authority |
| --- | --- |
| Viewer | Authorized pixels and redacted status. Local pause affects only received media. |
| Reviewer | Viewer rights plus inspection, private seek, approved layers, crops and pins. |
| Playtester | Viewer rights plus an explicit control request and leased sandbox actions. |
| LocalAgent | Scoped inspection, feedback, stepping, journal edits and evidence on trusted local ingress. |
| LocalOperator | Register known workers, revoke grants and reserve devices on trusted local ingress. |

A read-only host blocks every mutation and shared control, including existing stepping methods. No role grants OS commands, execution, export, production approval or publication. Limit the hub to 256 sessions and 4,096 live grants or tombstones. Keep spent exchange IDs and revocations until their signed deadline, capped at 15 minutes. Refuse new admissions under pressure. Use redacted typed headers and wipe linear secrets on success and failure. Log decisions, project, operation ID and reasons without credentials or raw notes.

Follow [browser CSRF guidance](https://cheatsheetseries.owasp.org/cheatsheets/Cross-Site_Request_Forgery_Prevention_Cheat_Sheet.html) and [WebSocket guidance](https://cheatsheetseries.owasp.org/cheatsheets/WebSocket_Security_Cheat_Sheet.html). Preserve separate header occurrences. Check exactly one expected Host, reject missing, duplicate or null Origin for browser controls and upgrades, and require a grant-bound CSRF proof. A read without Origin requires same-origin Fetch Metadata. A browser WebSocket cannot set arbitrary request headers. Mint a short-lived single-use upgrade ticket on a CSRF-protected POST and verify its binding at upgrade. Keep bearer credentials out of URLs. Use Secure, HttpOnly, SameSite cookies with explicit scope, no wildcard CORS, no-store, no-referrer and a [strict CSP](https://developer.mozilla.org/en-US/docs/Web/HTTP/Guides/CSP). The [C1 panel](../../pkg/companion/viewport_panel.blood) has no connections, emits fixed scripts and CSS under hashes or a fresh nonce and keeps user text out of executable and URL contexts. Send the policy as a response header to enforce frame ancestry.

[Playtest control](../../pkg/companion/control/lease.blood) admits one controller for at most five minutes. Bind the ticket to the exact grant, project, session, incarnation and lease epoch. Require the current displayed key and contiguous action sequence. Only a trusted presentation acknowledgement can advance the observed key. The simulation chooses the first eligible tick and records the order, applied tick and first resulting frame. Coalesce only replaceable motion. A missing edge, full queue, rate denial, blur, hidden tab, lost pointer lock, reload, disconnect, timeout, revocation or clock rollback forces neutral state. Drain the priority release independently of the saturated queue. The local owner can take over immediately. Recheck silent controllers on policy changes and heartbeats.

## Exclusive 4K device lease

A running hub conveys no GPU permission. Production rendering, parity and benchmarks hold an exclusive lease shared by all producers and agents on the same adapter.

1. Key admission by adapter identity, process incarnation, owner, job, priority, expiry and heartbeat. A stale heartbeat requires process liveness and fence verification. Never reuse in-flight resources based on time alone. If the authority is unavailable, serve only authorized retained evidence and CPU status.
2. Before granting production, stop preview submissions, neutralize input, drain GPU fences and encoder slots and retire video, staging and surface resources. Suspend background browser GPU work on the same adapter. Report exclusive 4K busy and the age of retained evidence. Unknown ownership quarantines the worker. Release or replace it safely before re-admission.
3. Enforce checked arithmetic for each budget. Measured use plus unaccounted reservations, incremental peak and safety margin must fit the current device limit. Check VRAM or unified memory, CPU staging, encoded buffers, network egress, encoder slots and decode backlog separately. Unknown, stale or failed measurements deny admission. Estimated telemetry cannot authorize a frame.
4. Initially measure one active moving view near 720p30, two in-flight images per worker, one replaceable seek per cursor and one pending still per viewer. Share a rendition only for identical session incarnation, epoch, view, quality, layer and authorization scope. A private seek costs another admitted cursor. Park inactive views. Drop raw frames before encoding. Rejoin a broken compressed chain at an IDR. Throttle keyframe requests and degrade cadence, resolution and then motion before touching production quality.
5. Measure render, fence, encode, send, queue age, decode and presentation acknowledgement separately. Correlate action and acknowledgement on one client clock. A proposed LAN gate is p95 below 100 ms at 30 fps over ten minutes. Report p50, p95, drops, resets, memory and profile for each link. A paint callback is a proxy for physical presentation. Retain review-only mode when the measured play profile fails.

## Implementation and evidence gates

### C1 | Contracts and disconnected controls

Only the six new modules, sibling tests, two package guides and this ADR belong to C1. Use synthetic byte fixtures, deterministic clocks, MemFs, seeded properties and hostile labels. Test arbitrary media splits, bounds, stale epochs, clock partitions, spatial ambiguity, scoped pagination, retry recovery, lease loss, role denials and CSP. Keep the existing server, dashboard, CLI, manifests, locks, GPU and consumer repositories unchanged.

Use Blood 0.0.30, the frozen graph, an isolated store, fresh verdicts, lexicon lint and both complete CPU package suites. Build the CLI and check the complete dependency map, committed source tree and changed guide list using [the development procedure](../../README.md#development). No browser launch, device submission, network deployment or visual sign-off belongs to this gate.

### C2 | Real picture, reviewed packages and durable feedback

C2-A builds on the accepted #136 base. Wire all native packages above, review capabilities and prove real TLS, HTTP/2 streaming, RFC 6455 controls, SSE recovery, JWT denial, CSRF, revocation, per-grant rate bounds and multi-peer isolation. Test the read-only and pin paths too. Keep remote exposure disabled until the separate C4 gate.

Use complete committed inputs and kernel watch invalidation. Stage changes transactionally. For code, an authorized build owner provides a pinned worker executable. Restore a compatible checkpoint and replay into a replacement worker. Validate the first frame before cutover. Report restart gaps and recover the last verified build on failure. Blood's ELF and Mach-O host export guidance provides no Windows DLL swap proof. Manifest checks alone cannot authorize an in-process swap.

With an authorized device slot, render a real world through the production path, change a camera or object, observe the new picture in Chrome and compare decoded lossless pixels with the matching GPU readback. Scrub across a cut and back, issue two concurrent agent edits, pin the older displayed frame and recover its crop and receipt after restart. A failed edit must preserve the correct last picture. A failed save must leave no visible feedback event.

### C3 | Native Steam playtest and motion

The [Companion consumer](../../pkg/companion/README.md#local-motion-from-a-native-host) accepts a completed H.264 slot packet and its corresponding stereo interval on private loopback. The [player](../../pkg/player/playback.blood) supplies the tick and sample span. Its [presentation](../../pkg/player/presentation.blood) precedes HUD composition. The native host must identify the final surface, submit it to the [encoder](../../pkg/gpu/dx_frame_video_encode.blood) and hand off only completed access units. Each FLVP pair carries the same image key. The consumer checks the packet clock and completion value, IDR and parameter sets, visible dimensions and audio coverage. It bounds pending output and rechecks authorization during delivery.

The [CPU socket test](../../pkg/companion/motion_loopback_tests.blood) verifies authenticated delivery across a producer stall with header fixtures and a PCM test vector. This establishes transport through End. It does not measure video decoding, audio playback, client presentation, hardware ownership or safe reuse after a device fault. Keep the existing still reviewer available independently. Connect motion to the title only after its finished image and device lifetime have been verified.

Use the same native title loop with and without Companion. Tap the finished HUD image before presentation through a fenced copy or supported shared surface. Prove adapter, format, synchronization, resize, release and device loss. Never cast a desktop handle into an encoder handle or capture the user's desktop. Preserve packet timing, IDR, slot epoch, completion and retained-work errors in typed receipts. Test Windows NVENC and Apple VideoToolbox independently.

Compare state hashes, action logs, replay, focus, controller routing, takeover, audio, stalled peers, input-to-picture latency and native frame pacing under load. Evaluate `pkg/ui/app` for the native HUD. A real pinned Steam client run must verify [lifecycle](https://partner.steamgames.com/doc/sdk/api), [overlay](https://partner.steamgames.com/doc/features/overlay) and [Steam Input](https://partner.steamgames.com/doc/features/steam_controller). A standalone Tide run cannot approve Steam integration.

### C4 | Independent episode, remote and scale gates

- **Nenek Sukahati** follows accepted [Nenek Sukahati #613](https://github.com/nakafaai/neneksukahati/pull/613) and the Tahap 2C production and 2D entry contracts. Keep EpisodeId, direction, casting, wardrobe and story choices with the show. Pin and test a fresh external consumer. Compare a typed episode across cuts, both authored 43:30 and 9:16 gates, depth, ownership, reflections, safe areas, contacts, cloth and authorized audio. Preserve 0 LSB for structural moves. Investigate every intentional difference, retain SSIM of at least 0.85 and require native 1:1 review. Preserve existing anatomy, planted-defect, platform and show checks.
- **Remote** requires a second device, authenticated direct native TLS, local bypass tests, expired and revoked grants, wrong audience, hostile labels, cross-project evidence denial, read-only stepping, upgrade denial, slow readers and action flooding. Fail closed on loss of trust. Admit viewing first, then personal review and finally leased play on measured links. No production trust claim follows from experimental success.
- **Scale and production protection** require two projects, two agents, a phone and a stalled viewer. Request a 4K job during play. Prove immediate input neutralization, complete device drain, zero preview submissions under exclusivity, identical offline outputs, no dropped frames, timing within the control range and safe resumption.
- **Website and optional web edition** keep independent pins and parity gates. The public site never brokers private sessions. A separately requested web title needs its own pure WASM closure, verified assets, WebGPU device recovery, bounded memory, replay and offline restart. It is independent of native release and episode review.

Record base, head, lock digest, tested tree, evidence IDs, omitted gates and next owner in the existing handoff. Report contract verification, device evidence, release state and human approval independently.
