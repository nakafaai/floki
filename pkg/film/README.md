# Floki film contract

`floki_film` is the zero-host-capability (`caps: []`) Pure Blood library for the generic Floki film pipeline. It defines the show-neutral film specification, validation rules, frame schedule, and plan digest that host commands and consumer film binaries share. Film content stays in Blood packages; JSON is only a generated plan and receipt encoding, never the authoring source.

## Scope in this milestone

This first slice contains the stable contract foundation:

- **FilmSpec, ShotSpec, DeliverySpec (`spec.blood`):** schema version, film identity, delivery raster and rational frame rate, audio channel count, and ordered half-open shot ranges with shutter settings.
- **Validation (`FilmSpec.validate`):** returns typed `FilmIssue` records for schema, identity, rate, extent, channel count, shot order, duplicate shot IDs, overflow, and shutter limits. No file, device, or host access.
- **Plan digest (`FilmSpec.plan_digest`):** canonical SHA-256 hex digest of the JSON encoding so every later stage can pin the exact film contract.
- **Schedule (`schedule.blood`):** exact frame to 240 Hz tick and 48 kHz sample partitions through `floki_core.RationalRate`, plus shot lookup and checked frame access.

Host commands (`floki film new/check/build/preview/render/deliver`), rendering, and long-form reels are separate layers that consume this package. This package deliberately does not import GPU, render, verify, show, or file-system packages.

## Example

```blood
let film = floki_film.FilmSpec {
    id: "kopi-malam",
    title: "Kopi Malam",
    delivery: floki_film.DeliverySpec { width: 1920, height: 1080, fps_num: 24 },
    shots: [
        floki_film.ShotSpec { id: "SC01", first_frame: 0, frames: 48 },
    ],
}
assert film.validate().is_empty()
let digest = film.plan_digest()
```

## Limits

- The delivery extents must be positive, even, and no larger than 8192 pixels per side.
- Shutter angles are 1 through 360000 millidegrees and shutter samples are 1 through 16.
- Shots must be nonempty, uniquely named, ordered, contiguous from frame zero, and free of u64 overflow.
- Schedules are pure functions of the film rate and frame index; they never read wall-clock time or a device.
