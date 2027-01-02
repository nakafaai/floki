# Deterministic multiplayer netcode

`floki_netcode` is a Pure Blood multiplayer simulation and wire-protocol library covering authoritative snapshot replication, bit-packed delta codecs, client prediction and lag compensation, fighting-game rollback, RTS lockstep, and 20 ms voice jitter buffering.

- **Capabilities (`package.blood`):** `caps: []` (zero sockets, zero FFI, zero `std.Unsafe`). Callers supply clocks, inputs, encoded voice payloads, and datagram transport.
- **Dependencies:** `floki_core`, `floki_math`, `floki_graph`, `floki_game`.

## Module map

| Area | Modules | Purpose |
| --- | --- | --- |
| Authority and replication | [`authority/dedicated.blood`](authority/dedicated.blood), [`authority/replication.blood`](authority/replication.blood), [`authority/kinematics.blood`](authority/kinematics.blood), [`authority/prediction.blood`](authority/prediction.blood), [`authority/lag_comp.blood`](authority/lag_comp.blood) | `DedicatedServerLoop`, `DedicatedSnapshotPeer`, `InterestManager`, `PredictiveClient`, `AuthoritativeServer`, `RewindHistory`, `evaluate_hit_rewound` |
| Bit packing and framing | [`bitpack/stream.blood`](bitpack/stream.blood), [`bitpack/snapshot.blood`](bitpack/snapshot.blood), [`bitpack/sequence.blood`](bitpack/sequence.blood), [`bitpack/framing.blood`](bitpack/framing.blood) | 1..64-bit streams, varints/ZigZag, smallest-three quat `DeltaSnapshotCodec`, 64-bit selective `SequenceAckTracker`, BLAKE3 envelopes/fragments |
| Rollback and lockstep | [`rollback/session.blood`](rollback/session.blood), [`rollback/fighter.blood`](rollback/fighter.blood), [`rollback/lockstep.blood`](rollback/lockstep.blood) | `RollbackSession` with generation resyncs, 2-player fighter arena, fixed-point `LockstepSession` RTS |
| Voice and test transport | [`transport.blood`](transport.blood) | 20 ms / 48 kHz `VoiceJitterBuffer` (opaque payloads, no Opus/PCM), `TransportAddress`, deterministic `SimulatedNetwork` |

## Dedicated snapshot delivery and bit packing

- **Server/peer loop (`authority/dedicated.blood`, `authority/replication.blood`):** Share one entity ID namespace across players and world objects. Each `step_tick()` emits one bounded datagram per peer (`min(max_bytes_per_tick, 1200 B MTU)`, budget must exceed 28 B envelope + 26 B fragment header). Feed wire bytes to `DedicatedSnapshotPeer.receive_snapshot(wire, now_ms)` and return receipts to `server.receive_snapshot_ack(client_id, wire)`. Failed ticks preserve prior simulation, queued inputs, history, and sessions.
- **Channels and fragmentation:** Channel `0` carries full snapshots until first receipt, then deltas against the acknowledged tick (`SNAPSHOT_HISTORY` retained); channel `1` carries `(client_id, tick)` receipts; channel `2` cycles one fragment per tick for oversized replacements (dedicated fragments carry a 64-bit tick and separate MAC domain from standalone `fragment_payload`). `InterestManager` prioritizes entities by weight and Chebyshev distance within `MAX_SNAPSHOT_ENTITIES`.
- **Codec and sequence tracking (`bitpack/`):** `DeltaSnapshotCodec` encodes spawns/despawns/updates with 6 dirty bits; compare quantized smallest-three rotations with `quat_angle_error_rad`. `SequenceAckTracker` tracks 16-bit wrapping sequences with a 64-bit ACK mask, RTT/jitter/loss, and rejects half-range-ambiguous sequences as stale. Envelopes/fragments carry 64-bit BLAKE3 tags (unkeyed mode verifies integrity only).

## Prediction, lag compensation, rollback, and lockstep

- **Prediction and rewind (`authority/prediction.blood`, `authority/lag_comp.blood`):** Run identical movement config and obstacles on `PredictiveClient` and `AuthoritativeServer`; `reconcile` accepts increasing ticks and replays unacknowledged inputs on mismatch. `RewindHistory` interpolates centers linearly and rotations via SLERP between ticks; `evaluate_hit_rewound` tests OBBs, clamps excessive rewinds, and rejects future queries.
- **Rollback (`rollback/session.blood`, `rollback/fighter.blood`):** Call `submit_local_input` (including explicit neutral inputs) before every `advance_frame`, or receive `rollback.missing_local_input` without consuming the frame. An unreplayable late input returns `OutOfRange` and sets `requires_resync()`; restart every peer via `RollbackSession.from_checkpoint(previous, frame, state)` to increment `generation()` (carry generation in `PlayerFrameInput` on the wire so stale traffic is dropped). Advancement stalls if remote lag reaches `rollback_window + 2`.
- **RTS lockstep (`rollback/lockstep.blood`):** `LockstepSession` stalls on missing command batches, orders by player/sequence, accepts turns up to `CHECKSUM_HISTORY` ahead, and matches peers on v2 state digests (dedicated v2 includes movement config, obstacles, processed sequence, and poses; RTS v2 includes speed, damage, and range).

## Voice jitter buffer and offline transport

[`transport.blood`](transport.blood) gates and frames opaque 20 ms voice packets (960 samples/slot at 48 kHz; one `VoiceJitterBuffer` per speaker; sequence `+1` and sample timestamp `+960` per slot, wrapping independently). Call `pop_playout()` every 20 ms (playout and PLC each advance one slot; consecutive misses pause into `Buffering` without advancing the clock). Forward jumps beyond the 256-frame window require two consecutive packets on the same speaker timeline (`DroppedOverflow` on the first, queue replacement on the second). `SimulatedNetwork` models seeded latency, jitter, loss, duplication, reordering, and bandwidth offline.

## Verification

Run the native CPU suite from the workspace root with `BLOOD_NO_VERDICT_CACHE=1`:

```sh
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store test --release --engine native pkg/netcode
```
