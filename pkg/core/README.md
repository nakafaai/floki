# Floki core

## Clock boundaries

`RationalRate.new(30000, 1001)` constructs a reduced, positive rate. Call `frame(FrameIndex { value: i })` for the half-open ranges of 240 Hz simulation ticks and 48 kHz audio samples owned by frame `i`. Both ranges start at the floor of the exact frame boundary in the target clock. Five such frames span 8,008 audio samples. Advancing by a rounded frame duration would drift.

Use `project` for a single boundary and `partition` for an interval. `index_at` assigns a discrete position to its owning interval. When adjacent boundaries coincide, the earlier interval is empty. The direct conversion avoids losing sub-tick precision. Reversed intervals, zero rate components and results outside the target integer domain fail.

The [clock implementation](clock.blood) uses wide integer arithmetic on its common path and a big integer fallback for large rate products. The original [integer clocks](core.blood) remain available for existing callers.

## Frame exchange

The [core manifest](package.blood) uses the built-in `.Blood` source for `abi`. The [workspace pin](../../workspace.blood) selects its release and the [lock](../../package.lock) fixes the content. The C, Metal and HLSL derives run without host capabilities or native imports. Run `blood --frozen test pkg/core` after fetching dependencies to check layouts and frame conversions on the CPU.

[Legacy driver records](ffi.blood) retain their version 1 layout. The [v2 wire codec](frame_v2.blood) adds a size, feature mask, optional explicit view and a high frame word. Pass exactly one little-endian record to `decode_frame`. Conversion back to v1 fails if it would drop the view or upper frame word.

## Stable identities and replay

Use `StableId.named` with an immutable kind, scope and key. For a fracture, derive each child from its parent, event and canonical ordinal with `StableId.fragment`. Persist the stable ID. A compact index belongs to a single revision. The world and camera random streams are separated.

[Snapshots](identity.blood) sort entries by stable ID and retain a cursor for simultaneous events. A stale base, missing subject, duplicate creation or out-of-order key rejects the complete batch. Use `IdentitySnapshot.decode` and replay the recorded suffix for an exact resume. Editorial `restore` produces a new revision to invalidate prior handles.

The [binary codec](identity_codec.blood) validates version, order, record sizes, canonical timing and the trailing digest. The digest detects inconsistent content. It does not identify the writer. Each domain owns validation of its payload schema and the bytes needed for replay.

## Calibration colors

The original [calibration chart](calibration.blood) supplies eleven achromatic steps from code value 16 to 240 and thirteen labeled color samples. `calibration_srgb` returns packed 8-bit RGB. Use the existing sRGB decoder when shading. The lamp, color filters and signal colors retain distinct channel ordering for material tests. The chart is a deterministic engine fixture and has no physical display calibration claim.
