# Floki Live Companion

## Open an offline plan

Pick a name and use **Isolate** to see a single item without the camera or other geometry. A selected wall remains available with **Shell** off. Switch off **Cut** to see the full height of the object.

[plan_document(plan, cut_m)](plan/panel.blood) returns a single self-contained HTML string with an interactive [drawing](plan/drawing.blood). The [plan guide](../../docs/scene-plan.md) covers the command and typed inputs. Source labels and the measurement record pass through the locked HTML package. The page uses native controls and CSS 3D without scripts, credentials, a session, an HTTP listener or an external resource. It carries the measured geometry and source identifiers. Share it only where those data are intended to go.

Use [Floki CLI](../cli/README.md) to start the [ADR 0003](../../docs/adr/0003-live-companion-viewport.md) Companion on IPv4 loopback. A [hub](hub.blood) owns one session incarnation, a bounded event history, a control lease and a retained exposure. A native producer publishes the image. An unconnected daemon can inspect a world but has no picture to serve.

**Private experimental use only.** Blood 0.0.30 marks its TLS, JWT and cryptography pre-alpha and unaudited. This includes the WebSocket handshake. TLS operations need the `tls.Tls` capability and JWT cryptography needs `crypto.Crypto`. The CLI preview root supplies `tls.Unaudited`, and the grant issuer supplies `crypto.Unaudited` locally. Keep credentials, keys and session files in a private local directory. Do not expose a server on another network or install a test root as system trust.

## Start a session

```sh
./floki daemon --preview builtin:calibration-studio --name lab --port 0 --web-only --read-only
./floki daemon --preview path/to/WORLD.json --name film-lab --port 0 --web-only --read-only
./floki daemon --preview path/to/evaluated-workspace --name game-lab --port 0 --web-only
```

[Pure Blood workspace inspection](workspace.blood) separates descriptor-only metadata inspection from live preview and export. `inspect_workspace_descriptor` detects a Pure Blood `floki film` directory (`workspace.blood` + `show/` or `show/package.blood`) or `floki game` directory (`workspace.blood` + `rules/`/`game/`/`playable/` or `package.blood` + `game.blood`), reads Blood sources via bounded no-follow reads, rejects symbolic links, hashes the workspace deterministically with BLAKE3, and returns an explicit `descriptor_only: true`, `has_authored_geometry: false` summary without fabricating calibration-room geometry. For live Companion preview (`floki daemon --preview`) and offline export (`floki export`), `resolve_world_source` accepts built-in Pure Blood scene specs (`builtin:calibration-studio`, `builtin:block-study`), explicit ABI 1 `WORLD.json` files, or a Pure Blood workspace containing a verified evaluated world artifact (`WORLD.json` or `out/world.json`), and fails closed with `workspace.unevaluated` and a `fix` hint for unevaluated source directories. [InputWatch](hot_reload.blood) watches the workspace Blood sources and evaluated world artifact together so edits trigger clean invalidation.

The readiness line reports the actual port. Every listener binds to `127.0.0.1`. Port zero requests a free port. On the default uncredentialed loopback profile, only `GET /` and `GET /health` use the local path. Session data, events, media, controls and agent reads require a grant, and issuing a grant closes the local path for every route. Grant-protected sessions require authentication for every session route.

To enable TLS, provide a matching PEM chain and key. Use a leaf with a subject alternative name for `127.0.0.1` and provision the corresponding trust anchor in the test client. The daemon creates the specified grant file exclusively. A pre-existing file prevents startup.

```sh
./floki daemon --preview builtin:calibration-studio --name lab --state lab.session --port 4781 --web-only \
  --tls-chain chain.pem --tls-key key.pem --grant-file new-grant.json \
  --grant-role reviewer --grant-profile ed25519 --control-port 4782 --media-port 4783
```

The grant file holds `origin`, `bearer` and `csrf`. Keep all three out of URLs, logs and source control. The TLS inspector accepts it at the exact origin. A native client sends `Authorization: Bearer <token>` and the matching `Origin`. A browser may exchange it at `POST /v1/session` with `X-Floki-CSRF` for a Secure, HttpOnly, SameSite=Strict cookie. Mutations need that same CSRF proof and exactly one expected origin. A browser read without Origin must carry same-origin Fetch Metadata. The hub ignores forwarded identity.

The role defaults to `viewer`. A viewer can read status and pixels. A `reviewer` can also inspect, seek and pin. A `playtester` can request control and submit project-approved game actions. Browser roles never get local editing, arbitrary execution, export or publication. A read-only session refuses all mutations, including stepping, seeking, input and pin writes. Use the [stdio agent](../../docs/agent-session.md#viewport-methods) for journal edits.

The [issuer](grants.blood) signs grants using the operator-selected `ed25519` or `hs256` profile and verifies the algorithm, issuer, audience, type, scope and lifetime before admission. Fresh signing keys are wiped. The [ledger](access_policy.blood) retains a digest of the signed bearer, a separate CSRF digest and the spent exchange ID. Grants expire within 15 minutes. A fresh launch creates a new incarnation. Revoke a grant through the trusted hub API. Four independently keyed tables and per-grant GCRA limits bound admission, control, pins and media.

## Review a production still on Windows

Reserve the D3D12 adapter first. Use a private, local, writable directory for the state and a fresh grant file. From the reviewed repository root, start the exact executable approved by the build owner. Supply its full path and lowercase SHA-256 digest. The executable and the reviewed package lock are checked before the [device worker](../cli/mcp/cli.blood) starts.

```powershell
& $approvedExe daemon --preview builtin:calibration-studio --name lab --port 0 --web-only --state "$private/lab" --grant-file "$private/review.json" --grant-role reviewer --enable-hardware d3d12 --build-sha256 $approvedSha256 --until-grant-removed
```

Open the printed loopback origin in Chrome and choose the new grant file. The [live panel](viewer/transport.blood) authenticates requests in memory, subscribes to metadata with the last event ID and checks both the PNG and the decoded RGBA digest. The private page supports stills for the first part at 1032 by 720 pixels and 60 frames per second. It opens no game input lease. The uncredentialed shell contains no project data.

Use the timeline or step buttons to inspect the cut at frames 59 and 60 in the example. Edit the same state through a [local session](../../docs/agent-session.md#viewport-methods). A/B compares different revisions at the same shot and frame. Select a retained picture or click a pixel to hold the picture while reviewing. **Follow latest** returns to the newest verified result.

The panel suppresses the referrer URL and sends writes only to the same origin. It keeps the browser's exact Origin header on POST so the host can check it alongside the grant and CSRF proof. A null or missing Origin cannot acknowledge a paint or save a pin.

The [picker](picking.blood) resolves an unambiguous authored box using the original camera and packed transforms. Unknown geometry and rounded edge hits cannot establish a target. Coverage and transparency can make a result ambiguous. The browser sends the displayed position and size. The host chooses the target, records its world hit, and computes a lossless crop around the source footprint with a 32-pixel margin. A save is idempotent by author and operation ID. The [feedback ledger](pins.blood) uses the displayed revision for the source and checks the current revision when committing.

### Restart and failure

Keep the original world, lock, journal, `<state>.viewport.json`, `<state>.viewport.json.frames/` and `<state>.review-pins.json` together. The [archive](viewport_index.blood) retains raw readbacks, PNGs, camera and slot data under opaque receipt IDs. Older unpinned stills may expire after 16 entries. The hard limit is 128 pictures. A full history that cannot safely retire an entry holds the last verified picture.

With `--until-grant-removed`, remove the local grant file to end the review. The listener stops accepting work, drains the current submission and closes the device. Wait for the process to exit before releasing the device. Restart from the same world and state using a new grant file. A new process rotates the scope and reports a recovery gap. It reads the previous verified image, checks the exact input prefix and replays the committed journal. The replacement becomes current only after successful readback and index verification. If the candidate executable fails validation, relaunch the last approved executable with its original digest. Never reuse the old bearer or share this state with another project.

A failed candidate leaves the previous picture intact. Repair the journal from the committed bytes or restart with a compatible worker. A changed world source invalidates the running scope. No HTTP request can select an executable, write the world or change the device. Read-only mode accepts no seeks or writes and keeps newly rendered pixels in memory.

## Transport

The [HTTP reactor](connections.blood) admits up to 64 HTTP/1.1 connections. It rejects duplicate or conflicting headers, unrecognized authorities and unsupported request framing. Headers are limited to 16 KiB, JSON requests to 1 MiB and controls to 8 KiB. Use explicit Content-Length with JSON POSTs. A paused reader retains only its own cursor. Unknown routes return 404.

| Method and target | Response or operation |
| --- | --- |
| `GET /` | [Strict HTML dashboard](dashboard.blood) or the live grant chooser in the device profile. |
| `GET /review` | Static [live review page](viewport_panel.blood) in the device profile. |
| `GET /v1/s/{id}/review` | Scoped frame metadata, permissions, revisions and authorized pin summaries. |
| `POST /v1/s/{id}/review` | Acknowledge a paint, resolve a pick or commit a spatial pin. Requires an exact Origin and CSRF proof. |
| `GET /v1/s/{id}/pictures/{receipt}` | Immutable PNG for an authorized retained exposure. |
| `GET /v1/s/{id}/crops/{pin}` | Reproduce and verify the crop from the pinned readback. |
| `GET /health` | Readiness, session and revision. |
| `POST /v1/session` | Exchange a grant bearer and CSRF proof for a session cookie. |
| `GET /v1/sessions` | Authorized scope, revision, cursor, read-only state, `exclusive4k` state and optional stream origins. |
| `GET /v1/s/{session}/snapshot` | Binary PNG, receipt and image digest. Returns 204 before publication. |
| `GET /v1/s/{session}/media` | [Wire v1](../interop/README.md#media-records-v1) Config, Still and End records. HTTP/1.1 uses chunked transfer. |
| `GET /v1/s/{session}/motion` | One grant-bound HTTP/1.1 reader for timed H.264 and stereo PCM using the same FLVP v1 records. Only an embedded native producer can open a stream. |
| `GET /v1/s/{session}/events` | SSE with a decimal `Last-Event-ID` or initial `?cursor=`. A gap emits `reset`. Describe the session again. |
| `POST /v1/s/{session}/control` | Tagged `lease`, `present`, `input`, `release`, `seek`, `pin`, `ticket`, and resident preview (`resident_set`, `resident_scrub`, `resident_status`, `resident_snapshot`, `resident_restore`) operations. |

The optional [stream listeners](stream_ports.blood) each have two workers and separate deadlines. Blood 0.0.30's TLS HTTP/1.1 reactor returns 501 on Upgrade. Use the advertised control origin for WebSocket and the media origin for HTTP/2. Neither optional service binds unless requested.

- [WebSocket](websocket.blood) uses the same control path on `--control-port`. First request `{"op":"ticket"}` by authenticated POST. Offer `floki.v1` and the single-use 15-second ticket as the two subprotocols. Only `floki.v1` is echoed. The server verifies the stream authority and original page origin, declines all extensions, requires client masking and handles continuation, ping, pong and close.
- [HTTP/2](h2_media.blood) requires TLS and negotiated `h2` on `--media-port`. The two bodyless GET routes serve snapshots and media. Each connection supports eight streams. Only send up to available flow credit. A receiver must release the credit after consuming the bytes.
- [Controls](control/lease.blood) bind to the exact observed key and lease epoch. The first input sequence is 1. Gaps, queue and rate denial, loss of focus, revocation, timeout, reload and disconnect release controls. Drain `take_reset` before accepting new actions. A game host supplies its allowed actions. The inspector alone has no game action list.

## Local motion from a native host

Use [serve_hub](listener.blood) with a trusted `PictureSource`, `motion: true`, `role: .Playtester`, a fresh private credential file and `until_grant_removed: true`. Keep still review and the optional side listeners off. The source runs on its owner's thread. Its return shuts down the listener. The CLI still reviewer does not enable this profile.

1. Get `Hub.scope()` and `Hub.motion_grant()` from the shared hub. The latter selects the recipient. The reader must independently authenticate with the actual grant. Stop when the grant disappears. The native host owns adapter admission, HUD composition, fences, capture and encoder retirement.
2. Assign a [FrameKey](../interop/viewport/contract.blood) to the finished picture. The [game frame](../player/presentation.blood) describes draw commands and PCM before composition. A simulation digest cannot identify the finished image. Use a fresh epoch above previous pictures and increment the sequence once per new exposure.
3. Outside the hub mutex, call [MotionSample.stage](motion/sample.blood) with the picture receipt, [DxFrameEncoder.encode_frame](../gpu/dx/video/encode.blood) packet, initialized output prefix, absolute stereo sample range and authorized interleaved PCM16. Use integer rates dividing 240, with encoder frame zero aligned to game tick zero. At 30 fps advance eight ticks per picture. The first span owns stereo pairs `[0, 1600)`. Pass silence as an empty slice only for a complete interval. Skip zero-duration observations and redraws. After an encoder restart resets slot indices to zero, pass an explicit `MotionOrigin` to `MotionSample.stage` so packet frame numbers and completion fences stay unaltered while absolute picture and audio time stay continuous across a fresh IDR epoch. Once a stream establishes a `MotionWatermark`, both `Hub.begin_motion` and `Hub.resume_motion` enforce strictly forward frame, sequence and 48 kHz sample continuity across interruptions unless `Hub.reset_motion_timeline` is explicitly called for an unrelated timeline, and `Hub.resume_motion` returns exact skipped frame, tick and sample accounting in `MotionResumeReceipt`.
4. Call [Hub.begin_motion](playback.blood) with the selected grant, an IDR pair and a queue budget of at most 10 MiB. The reader receives Config, paired Frame and Audio records, then End on a clean drain. The configuration ID encodes the SPS profile, compatibility and level as `avc1-XXXXXX`. Video time uses the slot rate and audio time uses 48 kHz. Both records carry the same frame key.
5. Check `motion_credit(epoch)` before encoding and submit each contiguous pair with `publish_motion`. At most two pairs can be pending. Zero credit pauses admission. Retry the same pair on pressure or release and restart on an IDR with a new epoch. Call `drain_motion` to finish. Bound the wait for `motion_active(epoch)` to clear before returning from the source, or call `release_motion` to abort. Grant withdrawal, disconnection and invalidation stop delivery. HTTP accepting End does not establish client playback.
6. Coordinate single-hub GPU adapter admission through [DeviceLease](motion/device_lease.blood) (`Hub.bind_device`, `Hub.poll_device`, `Hub.admit_preview`, `Hub.request_exclusive`, `Hub.acknowledge_quiescence`, `Hub.release_exclusive`, `Hub.recover_stale_device`, `Hub.quarantine_device` and `Hub.clear_device_quarantine`); cross-producer enforcement across independent processes still requires an external shared authority. A bound hub starts idle and denies preview, motion and control submissions until admitted with a fresh permit and non-estimated, overflow-checked capacity across VRAM, CPU staging, encoded buffers, network egress, encoder slots and decode backlog. An adapter-specific exclusive 4K request immediately neutralizes input (including delivered button presses whose releases were still queued), discards the motion epoch and halts new draws while keeping authorized retained evidence and status readable; `Hub.acknowledge_quiescence` verifies authority reachability, heartbeat freshness, drained `take_reset` releases, completed fences and retired encoder slots, staging, surfaces and browser GPU work before certifying exclusive ownership. Stale or expired exclusive leases cannot be released via `Hub.release_exclusive` and require verified liveness and fence recovery through `Hub.recover_stale_device`, while unverified drains quarantine the adapter until a replacement worker proves cleanup. Re-admitting preview preserves pending journal changes and resumes interrupted still draws on a fresh epoch without clearing non-device faults; `Hub.next_picture`, `Hub.accept_revision`, `Hub.apply_picture` and `Hub.publish` always poll `CompanionClock` freshness before work and update retained still evidence age automatically on publication. Heartbeats are rejected while authority is unavailable so exclusive leases cannot stay fresh across an authority outage.

Check `motion_active(epoch)` even when the queue has no credit. If the reader disconnects, stop producing for that epoch and retire its pending submissions. The grant remains usable for a fresh IDR in a higher epoch. Removing the operator's grant file stops the listener. When the [operator check](producer.blood) observes removal, it revokes the grant and releases the reader and queued pairs together. The producer still owns any work in flight on its device. The [recovery tests](recovery_tests.blood) exercise both a disconnected TCP reader and grant removal while a replacement reader is waiting.

### Play a private stream

Open the loopback origin printed by the motion host in a secure browser context. Choose the local playtester grant and press **Play** to enable Web Audio. Keep the tab visible. The [playback page](viewer/player.blood) is static. Its [controls](viewer/watch.blood) check the grant origin, discover the authorized session and send the bearer only in same-origin request headers. No game controls or durable credential storage are enabled.

The [reader](viewer/stream.blood) accepts the motion producer's Config, contiguous Frame and Audio pairs and a final End followed by EOF. It checks the session, revision, full exposure key, SPS profile, IDR and exact PCM interval. [WebCodecs](https://www.w3.org/TR/webcodecs-avc-codec-registration/) receives Annex B directly. The [playback clock](viewer/sound.blood) schedules stereo PCM after the matching picture decodes, with at most three outstanding decodes. It presents against the audio output cursor, dropping superseded pictures. The display reports the last sequence, pictures shown and skipped, maximum observed scheduling drift and audio queue underruns. Silent PCM still advances the clock. These counters do not measure physical display or speaker latency.

The [motion response](playback.blood) reports the verified remaining lifetime in `X-Floki-Grant-Ms`, rounded down to whole milliseconds. The player starts counting from the request on both the monotonic and audio clocks. It skips any picture whose full PCM interval would extend past the grant, even if the entire stream has already arrived. Missing or invalid lifetimes stop playback. The host independently checks access on each pull.

**Stop**, hiding the tab, an interrupted clock or an invalid stream releases the reader, decoder and audio resources. A clean End releases those resources and keeps the last picture until the grant expires, the selection changes, playback restarts or the tab is hidden. Expiry clears the picture and grant selection and disables **Play**. To reconnect with a valid grant, start a fresh epoch with an IDR and press **Play** again. After expiry, open the new host origin and choose its fresh grant first. If video is unsupported, use a separate [still review](#review-a-production-still-on-windows). The motion profile cannot request a lossless still from the game.

The [loopback test](motion_loopback_tests.blood) exercises the real reactor with [header and PCM fixtures](playback_tests.blood). The [sound tests](sound_tests.blood) use two black AVC pictures and distinct channel impulses at the first and last sample of each 1,600-sample interval. They cut the second interval one byte short at expiry and check a fresh IDR starting at sample 6,400. These tests cover transport, timing and the emitted scheduling checks. Browser playback, physical audio synchronization and finished game capture require separate device evidence.

## Producer and recovery

For a validated world, [build the scene projection](state.blood) and supply the matching session, revision and project digest. Use [MediaFrame.from_rgba](media.blood) for lossless RGBA input. The interop encoder writes PNG and Blood image checks the decoded dimensions and every byte. Publish with `Hub.publish`. Call `Hub.displayed` only after a trusted presentation. Reject late completions and increment the epoch across a seek. The [review panel](viewport_panel.blood) exposes intent events and a strict CSP. The live still profile uses the same component, with same-origin connections enabled. Native game HUD capture and motion belong to C3.

With `--state`, the [pin ledger](pins.blood) writes `<state>.pins.json` atomically and reads it back before publishing a pin. A viewport pin requires an acknowledged frame and records its displayed exposure, full-image crop, digest, camera, author and source tick. A pin without a framed exposure cannot prove a displayed exposure. The bounded [viewport index](viewport_index.blood) stores validated reference metadata in `<state>.viewport.json` (its [index tests](viewport_index_tests.blood) pair `floki_render.validate_capture_request` with pure `floki_verify.capture_frame_snapshot`). It keeps up to 128 evidence and replay records. Neither a reference nor a successful request establishes visual approval.

[InputWatch](hot_reload.blood) watches the source directory through the native Blood watch backend. Overflow, invalidated handles and read failures force a rescan. The fallback uses a scheduled content check. The first watch scan must match the bytes loaded by the CLI. A detected change stops control, blocks writes and emits `invalidated` once. The existing producer remains intact until a replacement is validated. The watcher does not load arbitrary code.

## Resident film viewport bridge

[ResidentViewportBridge](resident/bridge.blood), its [parameter blocks](resident/params.blood), [multipart timeline mapping](resident/timeline.blood), and [staged file watching](resident/watch.blood) wire warm resident preview state directly into a Live Companion `Hub` without expanding [HTTP framing](http/framing.blood) or [loopback transport](server/loopback.blood) or adding a cross-package dependency on `floki_film_host`:

- Call `Hub.attach_resident` to bind warm camera (including explicit `camera.target_x/y/z` and yaw/pitch/eye target synchronization), lighting, exposure, color grade, pose and cache telemetry (`bvh_rebuilds`, `rig_rebuilds`, `world_reloads`) across ALL parts of a multipart `WorldManifest` alongside optional BLAKE3 watched paths (no hardcoded part 0 or silent 60-frame fallbacks).
- Authorized `Reviewer` requests on `POST /v1/s/{session}/control` (`resident_set`, `resident_scrub`, `resident_snapshot`, `resident_restore`, `seek`) and read-only `resident_status` requests synchronize the warm state, update `CompanionState`, and publish incremental `resident_patch`, `resident_scrub`, `resident_restore`, `resident_reload` and `resident_frame` SSE envelopes on `GET /v1/s/{session}/events`.
- Invalid `--set K=V` batches and malformed or unreadable watched files roll back atomically without advancing revision, epoch, or watch stamps and return a structured JSON receipt with a `fix` hint. Read-only sessions and `Viewer` grants stay rejected on all mutating operations.
- `Hub.accept_resident_frame` enforces strict `OutstandingFrameRequest` identity (`session`, `revision`, `epoch`, `frame`, `shot_id`), a valid 64-hex SHA-256 `frame_digest`, valid image dimensions and sample counts, and strictly monotonic `displayed_revision`, rejecting stale, future, mismatched, empty-digest, and backwards replies before clearing dirty state.
- When a `DeviceLease` is bound on the `Hub`, mutating resident controls (`resident_set`, `resident_scrub`, `resident_snapshot`, `resident_restore`), `Hub.accept_resident_frame` and `Hub.poll_resident_watch` poll `CompanionClock` freshness and require preview admission, suspension retires the resident frame epoch without discarding warm state and defers watched-file reloads until re-admission, and read-only `resident_status` stays readable.

Run the resident Companion bridge unit and loopback HTTP/SSE tests ([resident/bridge_tests.blood](resident/bridge_tests.blood) and [resident_loopback_tests.blood](resident_loopback_tests.blood)) with:

```sh
blood --frozen test pkg/companion/resident pkg/companion/resident_loopback_tests.blood --engine native
```

## Verification

Run the following checks after fetching the [locked packages](../../package.lock). The socket tests create local ephemeral listeners, private test identities and a process-local trust root. The [G6 proof](g6_live_preview_proof_tests.blood), [HTTP peers](hub_tests.blood), [grant exchange and stream backpressure](ingress_tests.blood), [TLS](tls_tests.blood), [WSS](websocket_tests.blood), [HTTP/2](h2_media_tests.blood) and [property tests](viewport_properties_tests.blood) use CPU fixtures.

```sh
blood --frozen check
blood --frozen --read-only-store test --release --engine native --skip-tag hardware pkg/companion
```

To exercise the [retained picture controls](expiry_tests.blood), set `FLOKI_COMPANION_TEST_DIR` to an empty local directory for the test run. Open the generated `expiry.html` in a secure browser with WebCodecs. The page runs the player controls with deterministic timers and local stand-ins for the host and decoder. It reports a pass only if expiry clears a completed picture and a stale callback cannot clear its replacement. It uses no listener or audio device.

The [source inventory](../../docs/source-boundary.md) records the package capabilities. The Process grant reaches the upstream HTTP packages only through the reviewed CLI and Companion host edges. The daemon runs no subprocess.

## Module layout

`pkg/companion` organizes its internal modules into acyclic domain folders under `namespace floki_companion`:

- [http/framing.blood](http/framing.blood) owns RFC 9112 HTTP/1.1 incremental framing, wire limits, and loopback Host, Origin, and JSON Content-Type validation.
- [control/lease.blood](control/lease.blood) owns `CompanionClock`, `CompanionScope`, `PlayInput`, `ProjectActions`, `ControlLease`, and per-grant rate budgets.
- [state.blood](state.blood) owns `CompanionState`, scene entity projection, stepping, telemetry budgets, and event snapshots; [websocket.blood](websocket.blood) owns both the RFC 6455 control handshake and nonblocking TLS/Duplex control socket loop.
- [server/loopback.blood](server/loopback.blood) owns loopback dashboard/health routing and deadline-bounded socket listener helpers (`bind_loopback`, `route_request`, `serve_once`, `serve_listener`, `serve_loopback`) above `state.blood`, `preview.blood`, and `dashboard.blood`.
