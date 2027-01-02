# Agent sessions

Use the [Blood APIs](../README.md#author-a-shot-in-blood) to author a scene. A CLI or MCP session holds one validated ABI 1 world in memory and exposes a bounded set of edits. Give each project its own name and, for restart recovery, its own journal. The launcher selects the world and journal. Tool arguments can address only the loaded scene. Commands never run a script interpreter, launch a process, open a network socket or allocate a graphics device.

Use the [Floki CLI](../pkg/cli/README.md) built with Blood 0.0.30. Startup checks every shot with the [physics preflight](../pkg/physics/README.md) before opening the journal or taking its lock. An unbound directive in a later part rejects the whole session, including read-only requests. The diagnostic identifies the shot and directive on stderr.

## Try a reversible edit

Run these commands from the workspace root with a built Floki CLI. The example uses a new journal in the current directory. Each invocation reads the original world and replays the journal. Keep the source unchanged.

```sh
./floki session --api focal_mm
./floki session builtin:calibration-studio --name lab --state lab.session
./floki session builtin:calibration-studio --name lab --state lab.session --rev 0 --op-id mark --snapshot before
./floki session builtin:calibration-studio --name lab --state lab.session --rev 0 --op-id lens --set /parts/0/shots/0/camera/focal_mm=50 --set /exposure=1
./floki session builtin:calibration-studio --name lab --state lab.session --rev 1 --query /parts/0/shots/0/camera/focal_mm
./floki session builtin:calibration-studio --name lab --state lab.session --rev 1 --op-id undo --restore before
./floki session builtin:calibration-studio --name lab --state lab.session --rev 2 --query /parts/0/shots/0/camera/focal_mm
```

The two queries return 50 mm and 35 mm. Saving preserves revision 0. The batch advances it to 1. Restoring advances it to 2 with the original content digest. An edit without `--state` lasts for the current process only. Neither mode rewrites the world file.

`--call TOOL JSON` and MCP expose the native session operations and the [viewport methods](#viewport-methods). Pass the JSON as one argument. Use `--read-only` to deny all writes, including checkpoints and job transitions. A read-only process given a journal requires it to exist and reads one consistent snapshot at startup.

```sh
./floki session builtin:calibration-studio --name lab --state lab.session --call session.describe '{}'
./floki session builtin:calibration-studio --name lab --state lab.session --call floki_catalog '{"session":"lab","expectedRev":2}'
./floki session builtin:calibration-studio --name lab --state lab.session --call floki_inspect '{"session":"lab","expectedRev":2,"part":0,"timeNs":375000000,"view":"imax","x":1935,"y":1350}'
./floki session builtin:calibration-studio --name lab --state lab.session --call floki_measure '{"session":"lab","expectedRev":2}'
```

Every native session tool returns `ok`, `code`, `session`, `revision`, `digest` and a `data` object; when `ok` is `false`, the reply also includes an actionable `fix` string naming the concrete recovery step. Exit status 0 indicates success, 1 indicates an execution or QA failure and 2 indicates incorrect CLI usage. Invalid startup inputs and I/O errors go to stderr. Standalone `session --api SEARCH` prints the registry directly and needs no world, and `floki help session --json` / `floki help daemon --json` provide compact offline references.

## Keep a session warm

Launch one process per project. The following command serves newline-delimited JSON-RPC on standard input and output. It does not print a startup banner.

```sh
./floki daemon --stdio builtin:calibration-studio --name lab --state warm.session
```

The 2026-07-28 profile supports [discovery](https://modelcontextprotocol.io/specification/2026-07-28/server/discover), [per-request metadata](https://modelcontextprotocol.io/specification/2026-07-28/basic/index), [tools](https://modelcontextprotocol.io/specification/2026-07-28/server/tools) and [cache hints](https://modelcontextprotocol.io/specification/2026-07-28/server/utilities/caching). Each request carries its version and client capabilities, even when discovery was skipped. For example, send each of the following lines separately.

```jsonl
{"jsonrpc":"2.0","id":1,"method":"server/discover","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{}}}}
{"jsonrpc":"2.0","id":2,"method":"tools/list","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{}}}}
{"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{}},"name":"floki_session","arguments":{}}}
```

Floki serves only the modern 2026-07-28 profile. Every request must carry the `_meta` fields shown above. `server/discover` advertises only `protocolVersion` `2026-07-28`. Handshake-era `initialize` requests are rejected: an unsupported `protocolVersion` returns `-32022` with `data.supported: ["2026-07-28"]`, and any other `initialize` request returns `-32601`. Other requests without per-request metadata return `-32602` with a fix hint. Notifications produce no reply and perform no mutation.

The following example starts at revision 0.

```jsonl
{"jsonrpc":"2.0","id":"edit","method":"tools/call","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{}},"name":"floki_edit","arguments":{"session":"lab","expectedRev":0,"opId":"light","changes":[{"path":"/exposure","value":1,"unit":"EV"}]}}}
{"jsonrpc":"2.0","id":"read","method":"tools/call","params":{"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28","io.modelcontextprotocol/clientCapabilities":{}},"name":"floki_query","arguments":{"session":"lab","expectedRev":1,"path":"/exposure"}}}
```

Use a string or integer request ID. Each [stdio](https://modelcontextprotocol.io/specification/2026-07-28/basic/transports/stdio) message must be one UTF-8 object terminated by LF. CRLF also works. A partial final line is rejected. Notifications produce no reply. A malformed envelope or unknown method returns a [JSON-RPC error](https://www.jsonrpc.org/specification) carrying a recovery hint in `error.data.fix`. A rejected tool operation returns `isError: true` with the same `SessionReply` (including `fix`) in `structuredContent` and serialized text.

A connection processes one request at a time. Closing stdin ends it. The daemon reads the world once. Inside `pkg/cli`, the package-private `serve_session` helper can run another connection against the same in-memory `AgentSession`. Callers outside `floki_cli` cannot call it; they start the daemon or call the public `session_command` entry point. A fresh process needs the original world plus `--state` to resume. The name identifies a project within the host. Anyone with access to the pipe has the host's granted permissions. Use a private working directory and trusted launcher.

## Viewport methods

The [Windows live reviewer](../pkg/companion/README.md#review-a-production-still-on-windows) keeps an immutable picture receipt and replay for each retained exposure. Keep its original scope. After a restart, a fresh `session.describe` gives the new scope for edits and scene deltas. For `feedback.since`, `feedback.get`, `replay.receipt` and `evidence.get`, the local agent can also address an earlier scope that this project and session still retain. The host verifies the ordered journal prefix for those pictures, including operations that left the scene unchanged. Each scope has its own feedback cursor. A note on an older frame retains that frame revision even when saved after a newer edit.

The trusted local daemon accepts direct JSON-RPC requests and MCP tools with the same names. The [Blood MCP catalog](../pkg/cli/preview/catalog.blood) publishes the input and output schemas. Request IDs identify transport messages. Operation IDs identify durable edits. A notification never performs a mutation.

```jsonl
{"jsonrpc":"2.0","id":1,"method":"session.describe","params":{}}
```

Copy the returned `scope` object into subsequent requests. It contains the base project digest, session and incarnation. Without a producer the scope identifies the local journal and the applied and displayed revisions are null. A producer supplies a fresh incarnation through the [viewport index](../pkg/companion/viewport_index.blood). A changed scope requires a new description. The host derives the index and pin sidecar paths from `--state`. No request accepts an evidence path.

| Method | Parameters and result |
| --- | --- |
| `session.describe` | Send an empty object or the exact scope. Read capabilities, revision clocks, displayed frame and both cursors. |
| `scene.diff` | Send `scope`, `baseRev` and `cursor`. Each item carries a stable ID, path, field, units and normalized value. |
| `feedback.since` | Send `scope` and the independent feedback cursor. Only scoped viewport pins have exposure summaries. |
| `feedback.get` | Send `scope` and the pin `id` to resolve its receipt, crop digest, camera and provenance. |
| `replay.receipt` | Send `scope` and a replay `id` for the recorded input interval and any first divergence. |
| `evidence.get` | Send `scope` and an evidence `id` for its receipt, digest and byte count. Missing proof returns `frame_expired`. |
| `scene.edit` | Send `scope`, `expectedRev`, `opId` and the same changes as `floki_edit`. Read-only sessions omit it from discovery and reject direct attempts. |

Viewport counters are unsigned decimal **strings**. For the first scene page use `"baseRev":"0"` and `"cursor":"0"`. Both page methods accept optional integer `limit` and `maxBytes`. A compact page contains at most 32 entries and 4096 bytes including the continuation. Advance to the returned `cursor` and use the returned `rev` as `baseRev` even within a revision. Stop when `more` is false. A restore invalidates the incremental base. On `resync_required` describe again and use the scene catalog and queries to rebuild a current snapshot.

A matching retry returns its original revision and digest after later edits or journal replay. Reusing an operation ID with different normalized content fails. The [agent integration tests](../pkg/cli/preview/agent_tests.blood) cover both transports and the explicit distinction between accepted edits, applied scenes and displayed evidence.

## Commit safely

Ask `floki_session` for the project name, base digest, current revision, limits, snapshots and latest job. The counters `operations`, `plannedFrames` and `requestBytes` include completed work and cancellations. `floki_api` accepts a case-sensitive `search` string. An empty string lists all permitted operations, schemas and field ranges.

Each `floki_` tool's `inputSchema.examples[0]` contains a sample argument object for the bundled room at revision zero. Substitute your session and current revision before sending it. The restore example assumes you saved `before`. The job examples refer to a job started with the example ID `floki_job_start`. Choose a fresh `opId` for each new action.

Every `floki_` tool except `floki_session` and `floki_api` requires `session` and `expectedRev`. Changes to session state also require an `opId`. Use 1 to 64 ASCII letters, digits, underscores or hyphens for names and operation IDs.

- `floki_plan` validates a `changes` array without modifying the session. `floki_edit` commits the complete batch or leaves all fields untouched. Each path may occur once. Indices start at zero. Unknown keys, wrong units, invalid cameras and out-of-range numbers fail.
- Retry an uncertain write with the original `opId`, revision and equivalent normalized operation, using a new JSON-RPC ID. The original receipt is returned even if the scene has since advanced. Reusing the key for different content returns `op_id_conflict`.
- A fresh request against an old revision returns `conflict`, the base world digest, the expected and current revisions, and up to 16 affected paths. `/` denotes a full restore. Read the current state before retrying. There is no automatic merge.
- `floki_snapshot_save` and `floki_snapshot_restore` take a `name`. Snapshots are immutable. A successful edit or restore always advances the revision and returns the displaced handle in `invalidatedJob`, or null if none existed. Jobs and snapshot saves leave the scene revision unchanged.

A writable stdio connection takes the journal's exclusive sibling lock for one complete message. It releases the lock before writing stdout or waiting for the next message. Two editors can stay connected. If both submit different edits at the same revision, one commits and the other sees the new revision and must rebase. Short-lived CLI writers still return `journal.busy` when the lock is held. Leave the lock file in place, even after the OS releases the lock. Use a private, trusted directory with separate names for the world, journal, planner checkpoint and locks. Final-component links are refused on input. Parent directories must stay under host control.

The writer checks the previous journal bytes before publishing or confirming a retry. A warm connection replays another writer’s commits from the original validated project before each request. A missing journal, a rollback, a divergent history or a change during publication stops the writer. It stages the new journal with private permissions, flushes it, renames it atomically, requests a directory flush and reads the result back. A `persistence` receipt means publication failed before the rename. If the connection ends without a receipt, reopen the same world and journal and retry the original operation. A directory flush or readback failure can occur after publication.

Reopening checks the project name, canonical world digest, journal length and SHA-256 checksum. Replay must reproduce the scene digest and the digest chain of every request and receipt, including operation IDs, job transitions and snapshot saves. Keep the same Floki build when resuming. These checks detect accidental damage. A trusted host must prevent hostile writes and rollback to an older, internally consistent journal.

## Live fields and Psychoscript

| Path | Unit | Inclusive range |
| --- | --- | --- |
| `/exposure` | `EV` | -12 to 12 |
| `/sets/{set}/lights/{light}/intensity` | `linear` | 0 to 1,000,000 |
| `/parts/{part}/shots/{shot}/camera/focal_mm` | `mm` | 1 to 1,000 |
| `/parts/{part}/shots/{shot}/camera/roll_deg` | `deg` | -360 to 360 |
| `/style/gouache` | `ratio` | 0 to 1 |
| `/style/paper_contrast` | `ratio` | 0 to 4 |

The ABI 1 manifest has no exposure field. The session keeps an absolute EV offset and multiplies authored light intensities by `2^EV` when materializing the world. Exposure needs at least one light. `floki_query` reads authored values. `floki_inspect` returns the effective lights. Setting exposure back to zero restores the authored intensities. This is a linear lighting adjustment, distinct from a display transform. The allowed edits do not change shader structure or simulation inputs. The receipt reports normalized values, dirty domains, `needsCompile` and `needsSimulation`.

The following alternatives are equivalent on fresh, independent sessions.

```sh
./floki session builtin:calibration-studio --name lab --rev 0 --op-id ev --set /exposure=1
./floki session builtin:calibration-studio --name lab --rev 0 --op-id ev --json '[{"path":"/exposure","value":1,"unit":"EV"}]'
./floki session builtin:calibration-studio --name lab --rev 0 --op-id ev --psychoscript 'C.scene.view_settings.exposure = 1;'
```

The [Psychoscript](https://github.com/anomalyco/baku/blob/96647733b5438ff77f45c22152ed730d3c9187bf/.opencode/skills/baku/SKILL.md) subset accepts assignments separated by semicolons and a single JSON number on each right-hand side. An optional final semicolon is allowed. Only these targets are recognized.

| Assignment | Mapping |
| --- | --- |
| `C.scene.view_settings.exposure = 1;` | Session EV offset |
| `C.scene.camera.data.lens = 50;` | Lens in part 0, shot 0, in millimetres |
| `D.lights["key-panel"].energy = 3;` | Authored linear intensity of the uniquely named light |

Light names use double-quoted JSON strings without literal `;` or `=`. The mapping does not perform photometric conversion. Calls, imports, loops, comments and other properties are rejected. Use `floki_script` with a `code` string for the same parser over MCP.

## Embed the Blood API

Within the CLI package, pass a validated `floki_graph.WorldManifest` into the session. A caller that owns the returned materialized world may pass it to the existing scene APIs.

```blood
namespace floki_cli

priv fn example_edit(world: floki_graph.WorldManifest) -> SessionReply fails { floki_core.FlokiError } {
    let session = AgentSession.new("lab", world)?
    let request = SessionRequest {
        session: "lab", expected_rev: 0, op_id: "ev",
        action: .Edit { changes: [SessionChange { path: "/exposure", value: 1.0, unit: "EV" }] },
    }
    session.apply(request)
}
```

`session.call(tool, json)` uses the same schemas as `--call`. `session.query(path)` returns a typed value. `session.world()` returns an owned manifest, so changing it cannot mutate the live session. `session.revision()` and `session.digest()` expose the current pin. Pass `true` as the third argument to `AgentSession.new` for read-only access.

## Inspect, measure and cancel work

`floki_catalog` uses the existing scene inventory. `floki_inspect` accepts `part`, `timeNs`, `view` (`imax` or `vertical`) and zero-based pixel coordinates `x` and `y` from the top left. It samples the actual camera pair and traces a pixel-center ray against room slabs and oriented prop bounds, including generated props. A hit includes the object ID, manifest source path, material, texture and world point. `distance_m` measures distance along the ray. `depth_m` measures distance along the camera axis. Generated props point back to the room's `clutter` recipe. A miss is null. The proxy excludes actor meshes, transparency, surface shading and pixel color.

`floki_clearance` takes `part`, `fromNs`, `untilNs`, `prop` and `radiusM`. It finds the closest approach of the camera to the prop's bounding sphere over one half-open shot interval, including times between frames. `worst_ns` gives the witness time and `worst_tick` gives its 240 Hz tick. A negative signed distance flags a possible overlap. A sphere may overestimate a prop's occupied space. Split requests at cuts.

`floki_measure` reports room detail, cue counts per part, timeline validity, camera motion issues, scene and sample digests, replay agreement and camera-target safety in both views. It samples the start, midpoint and last included nanosecond of each shot, skipping duplicate times. `floki_qa` turns a failed measurement into `qa_failed`. The session uses the current timeline policy with no tension-cue minimum. The bundled room has one tension cue. Check `failed_rooms`, `motion_issues` and `first_unsafe_ns` for additional findings. The framing test projects the evaluated camera target. It does not resolve a named actor's pose or certify rendered media, actor contact, audio or every instant of motion.

Use the following job operations with the usual session and revision arguments. Each write needs a distinct `opId`.

| Operation | Additional arguments | Effect |
| --- | --- | --- |
| `floki_job_start` | `part`, `first`, `end` | Reserve a half-open range of 30 Hz scene samples. The operation ID becomes the job ID. |
| `floki_job_step` | `job`, `cursor` | Evaluate at most eight samples and extend the digest. Use the returned cursor for the next step. |
| `floki_job_status` | `job` | Read status, cursor, 240 Hz tick bounds and 48 kHz sample bounds. |
| `floki_job_cancel` | `job` | Stop a ready job between steps. Late steps cannot advance it. |

One job can be ready at a time. A new job replaces the previous terminal handle. A scene edit or restore invalidates the handle. Job sampling performs no simulation, rendering or audio mixing. MCP `notifications/cancelled` refers only to an in-flight RPC. Calls run serially, so a notification processed after completion cannot undo a write or cancel a session job. Use the job operation for cooperative cancellation.

## Coordinate work from Blood

The [planner](../pkg/cli/planner/core.blood) helpers and session jobs use the same [rational clock](../pkg/core/clock.blood). They project absolute frame boundaries separately into 240 Hz ticks and 48 kHz samples. For 300 frames at 30 Hz split into five equal shards, shard index 2 owns frames `[120,180)`, ticks `[960,1440)` and samples `[192000,288000)`. Pre-roll belongs to the worker's input only. Coordinator operations stay in the host and are unavailable over MCP.

The coordinator helpers in the [planner lease module](../pkg/cli/planner/leases.blood) and [planner checkpoint module](../pkg/cli/planner/checkpoint.blood) are package-private functions in `floki_cli`, available to in-package code and tests. They are not exported as public methods to external Blood hosts. Inside the package:

1. Choose a fresh positive job ID and revision. Pin the input manifest, seed, reduced frame rate and resource limits in a `PlannerSpec`. Use 1 to 4,096 nonempty shards and 1 to 240 fps. For serial work, each shard consumes its predecessor's verified end state.
2. Call `planner_create(path, spec)` once. Open the [checkpoint](../pkg/cli/planner/checkpoint.blood) with `planner_open(path, spec, min_generation)` using the same spec and a trusted minimum generation, or use `planner_new(spec)` and `planner_restore(spec, bytes, min_generation)` in memory. Supply a monotonic time and an authenticated, nonzero worker ID to `planner_next_claim(plan, now_ns, worker, bytes)`; it returns an optional event. Submit that event with `planner_transact(path, spec, event)` before dispatching its ticket.
3. Use `planner_lease_verify_input(ticket, input)` before execution. Verify the result and end-state blobs, construct a `PlannerProof` with `planner_proof_from_bytes(lease, output, next_state)`, build a commit event with `planner_event(plan, now_ns, worker, .Commit { ticket, proof })`, and submit it with `planner_transact` (or apply it in memory with `planner_apply(mut plan, event)`) against the current generation. A fresh attempt spends frames again. A duplicate receipt costs nothing. A conflicting proof quarantines publication.
4. After an ambiguous write, reopen with `planner_open(path, spec, min_generation)` and inspect `planner_slot(plan, index)` before retrying. On coordinator restart, build a recovery event with `planner_event(plan, now_ns, 0, .Recover)` and pass it to `planner_transact` as worker zero before admitting new work on a live plan. Keep the generation floor and clock continuity outside the checkpoint. A cancelled plan is terminal.
5. Read `planner_outputs(plan)` in timeline order. Use `planner_proof_verify_bytes(proof, output, next_state)` on stored blobs and `planner_verify_join(plan, proofs)` on the proposed assembly. The host owns authentication, storage and media checks. Checkpoint integrity alone cannot establish that the frames are correct.

## Limits

The source file and its canonical JSON must each fit in 1 MiB when opening the session. Each input line and tool argument object has the same limit. One session admits up to 64 sets, 64 parts, 1,024 shots, 24 hours per part, 128 lights per set, 128 actors per shot and 8,192 combined prop and decal slots. Scripts are limited to 32 KiB and a transaction to 256 changes. The session retains up to eight snapshots, 512 successful writes and 1 MiB of normalized requests. Start a new session when the journal is full. A job spans at most 256 frames, with 2,048 planned frames per session. Each connection accepts up to 4,096 tool calls.
