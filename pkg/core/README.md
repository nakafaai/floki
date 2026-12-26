# Floki core

## Clock boundaries

`RationalRate.new(30000, 1001)` constructs a reduced, positive rate. Call `frame(FrameIndex { value: i })` for the half-open ranges of 240 Hz simulation ticks and 48 kHz audio samples owned by frame `i`. Both ranges start at the floor of the exact frame boundary in the target clock. Five such frames span 8,008 audio samples. Advancing by a rounded frame duration would drift.

Use `project` for a single boundary and `partition` for an interval. `index_at` assigns a discrete position to its owning interval. When adjacent boundaries coincide, the earlier interval is empty. The direct conversion avoids losing sub-tick precision. Reversed intervals, zero rate components and results outside the target integer domain fail.

The [clock implementation](clock.blood) uses wide integer arithmetic on its common path and a big integer fallback for large rate products. The original [integer clocks](core.blood) remain available for existing callers.

## Frame exchange

[Legacy driver records](ffi.blood) retain their version 1 layout. The [v2 wire codec](frame_v2.blood) adds a size, feature mask, optional explicit view and a high frame word. Pass exactly one little-endian record to `decode_frame`. Conversion back to v1 fails if it would drop the view or upper frame word.
