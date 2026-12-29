# Tide Tower simulation

Tide Tower is a deterministic simulation for a host application. The player opens a lock, collects a rotor, lowers a drawbridge, crosses a channel and lights the beacon beyond a falling lintel. The library provides simulation, input, recovery and a first-person scene. The [Windows desktop host](../pkg/desktop/README.md) supplies the OS window, event pump, D3D11 presentation and storage. The library remains usable with other hosts.

## Drive the world

Pass a monotonic wall time in nanoseconds since the start of the game. This example advances a quarter of a second and selects a 60 Hz presentation boundary.

```blood
let game = floki_graph.TideGame.new()?
let rate = floki_core.RationalRate.new(60, 1)?
let viewport = floki_render.TideViewport.new(game, rate)?
let key = floki_graph.GameEvent {
    at_ns: 0, input: .Button { control: .W, down: true },
}
let ticks = game.advance(250000000, [key])?
let shot = viewport.capture(game, 15)?
let packet = shot.scene.frame_packet(shot.lens)?
```

The [loop](../pkg/graph/game.blood) consumes ordered batches. Every event must fall between the old and new wall times, including endpoints. An event at a tick boundary affects the interval that follows it. Ties retain submission order. Send transitions once and pass an empty batch when the controls remain unchanged. The returned count includes only completed 60 Hz logic ticks. Each tick contains four 240 Hz physics steps.

Use `game.current()` for an exact snapshot. Use `game.frame()` for interpolation between the previous and current poses. Both are read-only and own their object lists. Wall time continues while focus is lost, the viewport has zero area or a manual pause is active. The active clock and physics stop together. After a reload, offset the new monotonic clock by `game.now_ns()`.

| [Input](../pkg/graph/game_input.blood) | Default behavior |
| --- | --- |
| W, A, S, D or arrows | Move along the world axes. W increases Z and D increases X. |
| E, Space, left mouse, PadA or PadX | Use the nearby mechanism. The prompt describes the next task. |
| R or PadB | Return to the last safe landing. |
| Escape or PadStart | Toggle pause. Releasing a key clears its suppressed latch. |
| `Look` | Relative mouse deltas. Positive Y looks down. |
| `Pad`, `Stick`, `Aim` | Send a connection before controller input. Both axes accept -32768 through 32767. Disconnect clears pad input. |
| `Bind`, `Assist` | Reassign one control or enable automatic interaction within reach. |
| `Resize`, `Focus` | Forward client size and foreground changes. A minimized window should skip presentations. |

## Keep object identity across pages

[Archetype tables](../pkg/graph/game_ecs.blood) store static bodies, mechanisms, sensors and actors separately. The [scheduler](../pkg/graph/game_schedule.blood) separates conflicting readers and writers. Structural commands validate the whole batch and apply in stable ID order. A swapped row repairs its slot immediately. Keep stable IDs in persistent data and use `game.entity(id)` for the live handle. Reacquire handles after loading.

[Quay, mill, span and tower](../pkg/graph/game_scene.blood) start available. Store each `game.cell_bundle(cell)` with its corresponding page. Pass the bytes back to `game.install_cell(cell, bytes, collider_ready)` when streaming. Missing, damaged and unprepared pages stop entry. An occupied cell keeps its last hull until the replacement passes validation. A departing page survives one interpolation interval. Wait for the host's own fences before reusing submitted buffers. The host owns page status events. Reserve them for trusted admission and replay.

## Bind the first-person view

Create a [viewport](../pkg/render/tide_view.blood) once per presentation stream. Frame indices must strictly increase and their rational time must match the game wall time. Rebuild the viewport after loading a save. The scene uses the resident boxes and stable identities from the [interpolated frame](../pkg/graph/game_frame.blood). The bridge rotates about its pin. The eye is 1.55 m above the player's feet. Game +Z maps to camera-space -Z at zero yaw, with +X to the right. Mask 1 selects the environment and mask 2 selects the player hull. The first-person lens sees mask 1.

Use [picking, rasterization or buffer packing](../pkg/render/README.md#scene-v2-reference) on the returned scene. Consecutive captures preserve previous poses by ID. A new page, skipped frame or respawn starts with no inherited motion for affected objects. Count a presentation only when the host confirms completion. Producing a scene or packet alone gives no display or performance evidence.

### Desktop environment

The [desktop viewport](../pkg/render/tide_view.blood) adds [closed harbor structures](../pkg/render/tide_harbor.blood) beyond the traversable envelope. Distant wharves and mechanisms remain visible using [admitted page templates](../pkg/graph/game_distance.blood). The normal snapshots still govern nearby poses, including the rotating bridge and the falling lintel. An unavailable distant page contributes neither a replacement hull nor scenery.

The [surface underfoot](../pkg/graph/game_support.blood) comes from the same floor or locked leaf that supports movement. The [mill planks](../pkg/render/tide_planking.blood) span the pier template. Their top faces meet the existing collision plane at ground level. Use `frame.support` to identify a contact. Heights and horizontal distances are in metres.

| Stable name | Surface | X range | Z range |
| --- | --- | --- | --- |
| `pier/0` | Stone | -6 to 6 | 0 to below 20 |
| `pier/1` | Timber | -6 to 6 | 20 to below 44 |
| `leaf` | Steel, locked only | -1.5 to 1.5 | 44 to below 60 |
| `pier/3` | Stone | -6 to 6 | 60 to below 84 |

These are support bounds. Walls and machinery restrict movement within them. Each ID uses the entity namespace `floki.tide-tower.v1`. The two sides of the channel share no hidden walking surface.

The [drawbridge](../pkg/render/tide_lift.blood) pivots at Z 44 m. Its 16 m steel leaf carries the running plates, cross braces and hauling eyes. Each wire runs from a moving eye to a tangent on the stationary sheave. The raised deck blocks the entrance. Once it locks, the walking surface meets both piers at zero height. The long sides are open. Stepping beyond the deck can still cause a fall.

The [engine hall](../pkg/render/tide_hall.blood) has three glazed roof monitors, recessed sash windows, steam mains and a supported interior shaft. The [loading crane](../pkg/render/tide_gantry.blood) spans the end fences at Z 22 and 32 m. Its four uprights leave the view from the lock to the lift clear. The [western runner](../pkg/render/tide_runner.blood) turns its 24 paddles on the simulation clock, completing one revolution in 36 seconds. The animation uses a fixed rate. Water pressure does not drive the wheel. The [watch house and breakwaters](../pkg/render/tide_masonry.blood) use solid pieces on roof beams and submerged foundations.

At the far landing the [signal house](../pkg/render/tide_terminus.blood) stands behind a cracked lintel. All three [panels](../pkg/render/tide_gallery.blood) fall according to the simulation. The east aisle remains clear. Follow it to the free-standing gauge below the maintenance gallery.

The [sky](../pkg/gpu/desktop/atmosphere.blood) follows viewing direction. [Water shading](../pkg/gpu/desktop/coast.blood) attenuates waves and distant reflections that fit inside one pixel. Near a pier or paddle, the wash pattern follows the distance to the part at the sampled water level. The gauge reads the unfiltered simulation field even when the sea is far away.

The [portable equipment templates](../pkg/render/tide_equipment.blood) identify the rotor and the keeper in the host snapshot. The desktop player binds [machined parts](../pkg/render/tide_hardware.blood) to those IDs. Collecting the wheel removes it and the cradle together. Operating the winch fits the same [hollow brass wheel](../pkg/render/tide_windlass.blood) onto a sloping keyed shaft. Its rotation follows the bridge angle. The [mobile keeper and freight](../pkg/render/tide_bogie.blood) stay inside the moving obstacles. Only the original simulation entities enter the save.

The [east gauge](../pkg/render/tide_signal.blood) has a physical glass face, collar and fasteners. Its markings read in centimetres relative to still water. With the beacon off, the pointer rests below the scale. With power on, it samples the wave field 4.5 m east of the station. The [hardware shader](../pkg/gpu/desktop/shader.blood) uses the displayed shapes for direct shadows and water reflections. The channel uses directional waves with gravity-dependent phase speeds and analytic slopes, following the [GPU Gems water model](https://developer.nvidia.com/gpugems/gpugems/part-i-natural-effects/chapter-1-effective-water-simulation-physical-models). The surface and contact foam are visual approximations. The playable crossing uses the game's original deck support and fall rules. The default player is silent. [Local sound](../pkg/desktop/README.md#enable-local-sound) requires explicit opt-in.

The [water shader](../pkg/gpu/desktop/coast.blood) filters each wave along its direction of travel. Small ripples fade as the viewing angle falls and the pixel covers more water. Foam follows wave height, slope and distance to the nearest solid. The gauge reads the four unfiltered displacement waves. Four additional bands of wind-driven waves perturb only the shading normal. The shader differentiates their interpolation weights and fades each band as its projected width approaches the pixel spacing. The drift and variation are deterministic functions of the simulation clock.

The [rocky headlands](../pkg/gpu/desktop/headlands.blood) flank the far channel. The camera and its [mirror](../pkg/gpu/desktop/mirror.blood) query the same two height fields. Both the rock and the solid geometry in the reflection pass stop at mean water level. A sloping shelf, a cliff face and an upper ridge share one height function. That same function supplies the local sea depth and slope for wash along the shore. A bounded search approximates the first surface crossing, so narrow ridges can disappear at a grazing angle. The offshore terrain sits outside the playable area.

At 113 seconds the player looks along the lowered bridge. A pixel near the far landing can span several steel treads. The shader integrates the visible fraction of each groove over the projected pixel. For a closer look, compare the plate seams and angled edge markings in the foreground with the far end of the same span.

The [surface shader](../pkg/gpu/desktop/materials.blood) evaluates masonry courses, timber, seams and fittings in each body's local coordinates. Its rounded edge normals affect highlights while the admitted boxes still define silhouettes, collisions and shadow rays. The lamp emits through the lantern housing only after the beacon is active. The [windowless inspection](../pkg/desktop/README.md#inspect-the-renderer-without-a-window) uses the same materials on a hardware texture. Its saved views support inspection of individual cuts. Presentation and motion still need a separate interactive run.

On the beacon's front plate, the [dial](../pkg/gpu/desktop/dial.blood) reads from -20 to +20 cm. Zero points straight up. Each short division represents 1 cm of displacement at the sample point. Once powered, the needle follows the water and the scale lights up. The shader models the curved glass and the sloped brass rim on the plate. The housing retains its original collision shape.

## Listen to the harbor

Prepare the [recordings](tide-recordings.md) for [optional Windows playback](../pkg/desktop/README.md#enable-local-sound) or the [audio-only CPU replay](../pkg/cli/README.md#export-recorded-sound). The [mixer](../pkg/audio/README.md#load-the-tide-tower-recordings) follows the actual surface underfoot, the moving lock and bridge, the rotor pickup and the falling lintel. Wind and water continue through the crossing. Holding a direction against a wall produces no footsteps. A fall triggers one splash as the feet cross the mean water plane.

## Replay and restore

Set `let events = floki_graph.tide_route()` and call `game.advance(180000000000, events.view_of())?` on a fresh game to exercise the [reference route](../pkg/graph/game_route.blood). It contains normal control events, including two recoveries and a return trip through the lock. Expect 10,800 logic ticks, 43,200 physics steps, two respawns and one completion. At the final cut the feet are at (3, 0, 80) metres.

[Input tapes](../pkg/graph/game_replay.blood) accept up to 524,288 transitions and one hour of wall time. Use `TideGame.replay(game.input_bytes())?` to rebuild from inputs. Compare `state_bytes()` at equal cuts. It excludes presentation counts and transient handle values.

Use [save version 2](../pkg/graph/game_save.blood) for new checkpoints. It stores a stable identity snapshot with the event tape, state, time and schema. Version 1 stores a tape and the state digest. `TideGame.load(bytes)?` returns a new world only after validation and replay. For migration, keep the old bytes, load them, save version 2 and compare state and tape after reopening the new slot. Keep an independent rollback slot until the replacement is durable. A digest detects corruption and does not authenticate a remote player.

## Reconcile a cooperative session

Create a [TideAuthority](../pkg/graph/game_authority.blood) with a fresh nonzero epoch and a new or restored world. Give each [TideReplica](../pkg/graph/game_replica.blood) a seat and the initial bytes from `host.cut()`. The pilot owns movement and controller connections. The lookout owns aiming and interaction. Reserve focus, resizing, assistance and page changes for local host policy. Neither peer can submit them. Before starting a session, restore any controls that let the pilot interact directly or the lookout move, reset or pause. Both endpoints check the effective bindings at the start of the epoch. Unbound controls are allowed.

1. `client.send(event)?` predicts the transition and returns a packet. Advance the prediction with `client.predict(time)?`. Keep sending `client.outbox()` until the commands are acknowledged.
2. Authenticate the two input channels outside this library. Call `host.advance(time, pilot, lookout)?` with the packets from the corresponding channels. A batch accepts up to 256 packets per seat. Sequence gaps hold subsequent packets. An identical retry is harmless. Conflicting retries, unauthorized input and stale epochs reject the update before either channel commits.
3. On equal timestamps the pilot goes first. A late transition applies at the last committed cut. It cannot change published history. For a temporary disconnection, keep the same host, retain unacknowledged packets and resume at the next cut. If holding a key while disconnected is unsafe, pause the host clock until the connection returns.
4. Send a cut over a trusted channel. `client.reconcile(bytes)?` verifies the prior prefix, reconstructs the confirmed state, checks local acknowledgements and reapplies outstanding input. It returns the number of newly accepted local commands. Capture a new viewport after a correction. A new client can join the last confirmed cut when its seat has no pending commands. If a peer loses its outbox with commands in flight or the host changes, load a durable save and allocate a new epoch. Unconfirmed input from the old session must stay behind.

A cut contains a complete version 2 checkpoint. It is intended for recovery and periodic reconciliation. Loading replays the event prefix. [Two-client tests](../pkg/graph/game_replica_tests.blood) exercise ordered and reversed delivery, time gaps, duplicate commands, recovery, capacity and migration in memory. Socket transport, authentication and measured network latency belong to the host.

## Check the CPU contracts

```sh
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store test pkg/graph pkg/render/tide_view_tests.blood
```

[Cadence tests](../pkg/graph/game_cadence_tests.blood) compare 30000/1001 Hz, irregular 144 Hz and a batched route. Other tests cover [collision and recovery](../pkg/graph/game_recovery_tests.blood), [save migration and corruption](../pkg/graph/game_save_tests.blood), [moving obstacles](../pkg/graph/game_scene_tests.blood) and [presentation packets](../pkg/render/tide_view_tests.blood). Window focus, controller behavior, pacing and packaging on a physical client require a separate run.
