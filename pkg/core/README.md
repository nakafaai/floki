# Floki core

## Clock boundaries

`RationalRate.new(30000, 1001)` constructs a reduced, positive rate. Call `frame(FrameIndex { value: i })` for the half-open ranges of 240 Hz simulation ticks and 48 kHz audio samples owned by frame `i`. Both ranges start at the floor of the exact frame boundary in the target clock. Five such frames span 8,008 audio samples. Advancing by a rounded frame duration would drift.

Use `project` for a single boundary and `partition` for an interval. `index_at` assigns a discrete position to its owning interval. When adjacent boundaries coincide, the earlier interval is empty. The direct conversion avoids losing sub-tick precision. Reversed intervals, zero rate components and results outside the target integer domain fail.

The [integer clocks](types.blood) and [rational clocks](clock.blood) use the same checked `timeline.Timebase` conversion for nanoseconds. A negative timestamp or a result outside the destination range fails. Direct clock-to-clock projection uses wide integers and falls back to big integers for large rate products. Converting through nanoseconds first can lose an audio sample at a simulation cut. `TimeNs` and `FrameIndex` carry no JSON derives; `floki_title` and `floki_player` depend only on `floki_core` error, clock and identity primitives without reaching JSON codecs.

## Reproducible seeds

`Seed.next()` advances the serialized 64-bit state with wrapping addition and the standard SplitMix64 mixer. `Seed.unit()` uses its upper 53 bits to produce a value in `[0, 1)`. The [seed tests](types_tests.blood) check fixed values and wraparound.

## Frame exchange

The [core manifest](package.blood) uses the built-in `.Blood` source for `abi` and `timeline`. The [workspace pin](../../workspace.blood) selects their release and the [lock](../../package.lock) fixes the content. When updating a Git dependency on `floki_core` or `floki_math`, refresh the consuming workspace's lock to include both packages. The C, Metal and HLSL derives run without host capabilities or native imports. Run `blood --frozen test pkg/core` after fetching dependencies to check layouts and frame conversions on the CPU.

[Driver records](ffi.blood) retain their version 1 layout for the native v1 driver. The [frame codec](frame_packet.blood) accepts only the current 48-byte little-endian v2 record with a size, feature mask, optional explicit view and high frame word. `decode_frame` rejects a 32-byte v1 capture and every other version without conversion; `FrameRecord.encode` writes the canonical 48-byte record.

[Binary little-endian codecs](binary_le.blood) provide shared scalar word splitting (`split_u64`, `join_u64`), IEEE-754 float writers (`push_f32_le`, `push_f64_le`), and truncation-safe `std.bytes.Reader` decoders (`read_u32_le`, `read_f32_le`, `read_u64_le`, `read_f64_le`) used by downstream ABI and checkpoint modules.

## Stable identities and replay

Use `StableId.named` with an immutable kind, scope and key. For a fracture, derive each child from its parent, event and canonical ordinal with `StableId.fragment`. Persist the stable ID. A compact index belongs to a single revision. The world and camera random streams are separated.

[Snapshots](identity.blood) sort entries by stable ID and retain a cursor for simultaneous events. A stale base, missing subject, duplicate creation or out-of-order key rejects the complete batch. Use `IdentitySnapshot.decode` and replay the recorded suffix for an exact resume. Editorial `restore` produces a new revision to invalidate prior handles.

The [binary codec](identity_codec.blood) validates version, order, record sizes, canonical timing and the trailing digest. The digest detects inconsistent content. It does not identify the writer. Each domain owns validation of its payload schema and the bytes needed for replay.

## Calibration colors

The original [calibration chart](calibration.blood) supplies eleven achromatic steps from code value 16 to 240 and thirteen labeled color samples. `calibration_srgb` returns packed 8-bit RGB. Use the existing sRGB decoder when shading. The lamp, color filters and signal colors retain distinct channel ordering for material tests. The chart is a deterministic engine fixture and has no physical display calibration claim.

The [built-in style presets](presets.blood) expose `gray_steps()`, returning the neutral four-band `StylePreset` used by Pure Blood study and calibration worlds without reading JSON from disk.
