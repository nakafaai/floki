# Deterministic multiplayer netcode, lag compensation, GGPO rollback, RTS lockstep, and VoIP

`floki_netcode` is a Layer 4 zero-capability (`caps: []`) 100% Pure Blood library package built on `floki_core`, `floki_math`, `floki_graph`, and `floki_game`. It implements deterministic multiplayer replication, authoritative client prediction and reconciliation, server-side lag-compensated hitscan rewind, Large World Coordinate (`floki_graph.CellCoord`) spatial interest management, GGPO rollback, 10k-unit fixed-point RTS lockstep, Opus VoIP jitter buffering, and a PRNG-driven network simulator with zero host sockets, zero FFI, and zero `std.Unsafe`.

## Bit-stream codec, delta snapshots, ACK tracking, and MTU framing

[bitpack.blood](bitpack.blood) provides wire-level bit packing and integrity framing:

- **Exact bit-stream codec (`BitWriter`, `BitReader`):** arbitrary `1..=64`-bit fields, booleans, full-domain bounded `i64` ranges using exact `ceil(log2(span + 1))` bits, canonical LEB128 varints, bijective ZigZag `i64` coding, bounded quantized floats, smallest-three 48-bit unit quaternion packing (`pack_quat_48_bits` / `unpack_quat_48_bits` with sign-hemisphere canonicalization, parity bit, and guaranteed `<= 1.5e-4` rad orientation error), and overflow-safe Large World Coordinate `i64` mm delta coding (`write_lwc_delta_mm` / `read_lwc_delta_mm`).
- **Delta-compressed entity snapshots (`WorldSnapshot`, `EntityNetState`, `DeltaSnapshotCodec`):** baseline-indexed spawn/despawn/update encoding with per-entity 6-bit dirty masks so stationary entities and unchanged fields take zero bytes, achieving `>= 5x` wire compression on low-motion deltas with exact round-trip decoding and trailing-byte rejection.
- **Wraparound-safe ACK tracking and packet framing (`SequenceAckTracker`, `NetPacketEnvelope`, `fragment_payload`, `FragmentAssembler`):** RFC 1982 16-bit sequence comparison across `65535 -> 0`, 64-bit sliding ACK bitmask with handshake `has_ack` protection against phantom `seq 0` acknowledgements, duplicate and stale rejection, RTT EWMA, RFC 3550 interarrival jitter, sliding-window loss ratio, keyed/unkeyed BLAKE3 64-bit MAC verification rejecting any 1-bit wire tamper, and bounded out-of-order MTU (`<= 1200` B) fragment reassembly with stale eviction.

## Authoritative prediction, lag compensation, interest management, and headless server

[authority.blood](authority.blood) implements client-server authority and spatial bandwidth budgeting:

- **Authoritative prediction and reconciliation (`step_player_kinematics`, `AuthoritativeServer`, `PredictiveClient`):** deterministic 60 Hz / 240 Hz kinematics with yaw-aligned movement, friction, jump/gravity, swept axis-separated solid AABB collision clamping, `floki_game.ControllerInput` conversion, unacknowledged input buffering, and zero-drift rewind-and-replay reconciliation after server knockbacks or bumps.
- **Lag-compensated hitbox history rewind (`RewindHistory`, `HitboxSnapshot`, `evaluate_hit_rewound`):** circular server-side pose ring buffer with `Vec3.lerp` position/extent interpolation, `floki_math.Quat.slerp` orientation interpolation, local-frame ray-vs-OBB intersection, and anti-cheat `max_rewind_ticks` window clamping plus future-tick rejection.
- **Spatial interest management and dedicated server (`InterestManager`, `DedicatedServerLoop`):** classifies entities via `floki_graph.cell_of_point` and `CellCoord.chebyshev_distance` into `FullRate`, `HalfRate`, `QuarterRate`, and `Culled` tiers, accumulates priority (`tier_weight * distance_factor`) under a strict per-tick byte budget without permanent starvation, and runs a zero-GPU headless tick loop emitting BLAKE3 authoritative world digests.

The predictor accepts only increasing server ticks and nondecreasing input sequences. It compares every pose field at the acknowledged sequence before replaying newer commands. Rewind uses the recorded membership at exact ticks. Between ticks it interpolates shared entities and holds a departing pose until the next sample. New entities first appear at their recorded spawn tick.

## GGPO deterministic rollback and 10k-unit RTS lockstep

[rollback_lockstep.blood](rollback_lockstep.blood) provides peer-to-peer and lockstep determinism:

- **GGPO rollback (`RollbackSession`, `FighterArena`, `step_fighter_arena_bytes`):** configurable player count, input delay, and max rollback window backed by a circular serialized state + BLAKE3 digest ring buffer, remote input prediction, out-of-order/late misprediction rollback and deterministic replay, and live confirmed-frame `DesyncReport` detection.
- **10k-unit fixed-point RTS lockstep (`LockstepSession`, `RtsWorld`, `RtsCommand`, `RtsUnit`):** integer `i64` mm unit movement and simultaneous combat using exact `std.u64.isqrt` distance math, canonical `(player_id, command_seq)` turn sorting independent of network arrival order, clean stalling on missing peer batches, ownership enforcement, and per-turn BLAKE3 consensus hashes verified on 10,000 units.

An input that changes an unreplayable frame returns `OutOfRange` and sets `requires_resync()`. Restart all peers with `RollbackSession.from_checkpoint` at the agreed frame and state. The configured delay starts with neutral inputs again. When a gap reaches the rollback window plus two frames, advancement stalls before overwriting history. Matching late inputs can still close the gap.

The prediction lookback is the rollback window plus input delay plus `MAX_INPUT_DELAY_FRAMES`. Inputs are kept for one rollback window beyond that lookback. Remote inputs can lead by at most the rollback window plus delay. Both sessions retain the last `CHECKSUM_HISTORY` digests. Expired checksums return `OutOfRange` on verification. Lockstep accepts command delays and future turns up to `CHECKSUM_HISTORY` turns ahead.

RTS commands address half-open ID ranges even in shuffled or sparse storage. The v2 consensus digests include player collision extents in the dedicated world and movement speed, damage and attack range in the RTS world. Peers must use the same digest version.

## Opus VoIP jitter buffer, transport descriptors, and network simulator

[transport.blood](transport.blood) provides voice framing and deterministic network stress testing:

- **Opus VoIP and spatial audio (`VoiceFrame`, `VoiceJitterBuffer`, `SpatialVoiceConfig`):** 20 ms 48 kHz (`960`-sample) packet codec, VAD/PTT/OpenMic gating, smooth-cutoff 3D spatial voice attenuation (both metre and `floki_graph.PointMm` LWC coordinates), and an adaptive 16-bit wraparound-safe jitter buffer with late/duplicate/far-future rejection and missing-frame `PacketLossConcealment` signaling.
- **Transport abstraction and simulator (`TransportKind`, `TransportAddress`, `NetLinkProfile`, `SimulatedNetwork`):** descriptors for `Udp`, `Quic`, `SteamGameNetworkingSockets`, `WebRtcDataChannel`, and `Loopback`, plus a deterministic `floki_core.Seed`-driven network simulator modeling latency, jitter, packet loss, duplication, reordering, and per-peer bandwidth pacing.

Sequence numbers separated by exactly half the 16-bit range are unordered. The receiver rejects these as stale without advancing its ACK window. After a target delay of consecutive misses with an empty voice queue, playout pauses to refill. Already concealed frames remain late. Payloads are opaque encoded bytes. The buffer signals concealment to the caller and performs no Opus or PCM processing.

## Verification

Run the netcode native verification suite after syncing the workspace with `blood --frozen check`:

```sh
blood --frozen --read-only-store test --release --engine native pkg/netcode
```
