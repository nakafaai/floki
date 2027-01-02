# Deterministic multiplayer netcode

`floki_netcode` is a Pure Blood library with `caps: []`. It uses `floki_core`, `floki_math`, `floki_graph` and `floki_game`. Callers supply time, input, encoded voice payloads and datagram delivery. The library opens no sockets and uses no FFI or `std.Unsafe`.

## Dedicated snapshot delivery

[Authority](authority/dedicated.blood) advances the simulation (with kinematics, prediction, and lag compensation in [`kinematics.blood`](authority/kinematics.blood), [`prediction.blood`](authority/prediction.blood), and [`lag_comp.blood`](authority/lag_comp.blood)). [Replication](authority/replication.blood) turns each tick into one bounded datagram per client. The [delivery tests](authority/replication_tests.blood) exercise both ends with packet loss, reordered receipts, failed ticks and a constrained byte budget.

1. Create a `DedicatedServerLoop`, connect each client and set world entities. Player and world entity IDs share one namespace. Pass movement commands to `submit_client_input`.
2. Create a `DedicatedSnapshotPeer.new(client_id, mac_key, fragment_timeout_ms)` for each connection using the server's key setting. Route each `DedicatedOutboundPacket.wire_bytes` from `step_tick()` to its designated peer. Bind both directions to the same authenticated session in the host transport.
3. Call `peer.receive_snapshot(wire, now_ms)` with a monotonic millisecond clock. Read the latest complete world through `peer.snapshot()`. An incomplete fragment set or an older snapshot yields no receipt. A decoding error preserves the last applied world.
4. Send every returned receipt back to `server.receive_snapshot_ack(client_id, wire)`. Only a receipt for a retained, newer snapshot advances the baseline. The receipt includes both the client ID and the full tick to distinguish wrapped sequence numbers. Repeated and expired receipts return `false`. Movement acknowledgements in `acked_states` serve the separate prediction API below.

The server and peer each retain up to `SNAPSHOT_HISTORY` logical snapshots. Channel 0 carries a full snapshot until the first receipt, then deltas against the acknowledged tick. Losing an intermediate datagram leaves later deltas decodable from that tick. The peer keeps the latest complete payload and receipt separately. An exact repeat returns that receipt even after its baseline expires. Older ticks are ignored, and a different payload at the latest tick is rejected. If a peer has lost its baseline, withhold receipts until the sender's history expires that baseline and sends a full snapshot. Channel 1 carries receipts.

`InterestManager` ranks entities by accumulated weight and Chebyshev cell distance. Its standalone selection uses the configured cost estimate. The dedicated loop measures encoded data and includes the envelope and integrity tag in the smaller of `max_bytes_per_tick` and the 1200-byte MTU default. Every world ID must be unique and each rotation valid, including culled actors. The `MAX_SNAPSHOT_ENTITIES` limit applies to each replica after interest filtering. Deferred visible entities keep their last transmitted fields. Removal or spatial culling during a frozen transfer invalidates the old row for future snapshots. If the ID returns, it needs a fresh sample. Only refreshed entities spend their priority. A failed tick preserves the previous simulation, queued inputs, history and sessions.

A dedicated budget must exceed the combined 28-byte envelope and 26-byte fragment headers. When a full replacement cannot fit, channel 2 carries one fragment per tick. The server cycles the frozen replacement until receipt. The peer publishes it atomically, then subsequent deltas can catch up. Choose a fragment timeout longer than the expected gap between deliveries. A logical message must fit the codec's entity limit and the fragment format's 16-bit count. Recovery requires eventual delivery in both directions.

Dedicated fragments carry the full 64-bit logical tick in the first eight header bytes and use a separate integrity tag domain. Sender and receiver must upgrade together. The standalone `fragment_payload` and `FragmentAssembler.push_fragment` wire format keeps its original magic and 32-bit message ID.

## Bit packing and sequence numbers

[The codec](bitpack/stream.blood) (paired with [snapshot delta coding](bitpack/snapshot.blood), [sequence tracking](bitpack/sequence.blood), and [packet framing](bitpack/framing.blood)) supports 1 to 64 bit fields, bounded integers, canonical varints, ZigZag coding, quantized floats and large-world millimetre offsets. `DeltaSnapshotCodec` encodes spawns, despawns and updates with six dirty bits. Unchanged fields take no update bytes. Integer fields round-trip exactly. Rotations use a quantized smallest-three quaternion, so compare orientations with `quat_angle_error_rad`. The [codec tests](bitpack/bitpack_tests.blood) use prequantized rotations for exact snapshot equality and measure compression on a specific low-motion fixture.

`SequenceAckTracker` uses a 64-bit selective ACK mask and an explicit `has_ack` flag. Sequence numbers wrap from 65535 to 0. Values exactly half a range apart are unordered. The receiver rejects them as stale without advancing its window. The tracker exposes smoothed round-trip time, interarrival jitter and sliding-window loss. Envelopes and fragments carry a 64-bit BLAKE3 tag. Unkeyed mode checks integrity only.

## Prediction and hit detection

`PredictiveClient.predict_input` stamps each movement command and retains the prediction. `AuthoritativeServer` integrates yaw-aligned movement, friction, gravity, jumping, knockback and swept axis-aligned collisions. Use the same configuration and obstacles on both sides. `PredictiveClient.reconcile` accepts increasing server ticks and nondecreasing processed sequences, compares the full pose at that sequence and replays newer commands when the authority differs.

`RewindHistory` returns the recorded poses at exact ticks. Between ticks it interpolates shared centers and extents linearly and orientations with quaternion SLERP. A departing pose stays until the next sample. An arriving entity first appears at its recorded spawn tick. `evaluate_hit_rewound` tests oriented boxes, clamps excessive rewinds and rejects future requests.

## Rollback and RTS lockstep

[Peer simulation](rollback/session.blood) includes a serialized two-player [fighter arena](rollback/fighter.blood) and a fixed-point [RTS lockstep world](rollback/lockstep.blood). `RollbackSession` predicts missing inputs by repeating the most recent confirmed sample or using neutral input. Late corrections replay from a retained state.

Call `submit_local_input` before each `advance_frame`, including during the initial delay. Submit neutral input explicitly for idle frames. A missing submission returns `rollback.missing_local_input` without consuming the frame. Supply the sample and retry.

An input that changes an unreplayable frame returns `OutOfRange` and sets `requires_resync()`. Restart every peer with `RollbackSession.from_checkpoint(previous, frame, initial_state)` from its preceding session at the agreed frame and state. Each restart increments `generation()` and restarts the delay with neutral inputs. Carry the entire `PlayerFrameInput` on the wire, including its generation. Other generations are rejected before any input is recorded. Use `RollbackSession.new` only for a new connection with no traffic from previous sessions. When a remote gap reaches the rollback window plus two frames, advancement stalls before overwriting history. Matching late inputs can still close the gap.

The prediction lookback is the rollback window plus input delay plus `MAX_INPUT_DELAY_FRAMES`. Inputs are kept for one rollback window beyond that lookback. Remote inputs can lead by at most the rollback window plus delay. Both sessions retain the last `CHECKSUM_HISTORY` digests. Expired checksums return `OutOfRange` on verification. Lockstep accepts command delays and future turns up to `CHECKSUM_HISTORY` turns ahead.

`LockstepSession` stalls for missing batches and orders commands by player and sequence. RTS commands address half-open ID ranges even in shuffled or sparse storage. The v2 dedicated digest includes movement configuration, ordered obstacle bounds, the last processed sequence and each player's complete pose, including collision extents. Queued inputs and packet delivery order stay outside the committed world. The v2 RTS digest includes movement speed, damage and attack range. Peers must use the same digest version.

## Voice and transport simulation

[Voice and transport](transport.blood) provides transmission gating, spatial attenuation and framing for opaque 20 ms voice packets at 48 kHz. The package performs no Opus or PCM processing.

Use one `VoiceJitterBuffer` per speaker. Advance the 16-bit sequence by one and the 32-bit sample timestamp by 960 for each 20 ms slot, including skipped slots. Both counters wrap independently. The receiver derives packet distance from the sample clock and checks that the sequence agrees modulo 65,536. Only initial buffering allows an earlier arrival to move the start of playback back within the 256-frame reorder window.

Call `pop_playout()` every 20 ms. Playback and packet loss concealment each advance one slot. Concealment is a signal to the caller. After a target delay of consecutive misses with an empty queue, playout pauses to refill. A `Buffering` decision leaves the clock in place.

During initial buffering, playback or refill, a forward jump beyond 256 frames requires two consecutive packets. The first returns `DroppedOverflow` and leaves the queue intact. The second must match the next slot on the same speaker's timeline. It replaces the queue before duplicate detection and starts a fresh delay, even when its sequence matches a queued packet from an earlier cycle. The confirmation still counts if playout moved the window forward between arrivals. A packet whose slot already played or received concealment stays late. Use a fresh buffer for a different speaker, a reset clock or a jump of half the 32-bit sample range or more. The [voice regressions](transport_tests.blood) exercise recovery, reordering and loss across both counter wraps.

`TransportKind` and `TransportAddress` describe endpoints. `SimulatedNetwork` uses a deterministic seed for latency, jitter, loss, duplication, reordering and bandwidth pacing. These are offline tests without a live transport backend.

## Verification

Run the native CPU suite from the workspace root with `BLOOD_NO_VERDICT_CACHE=1` for fresh verdicts.

```sh
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store test --release --engine native pkg/netcode
```
