# Patina

Follow a drop of water from the workshop roof to a ship's compass. The camera moves from the needle to the glass. The needle settles while a new drop spreads, ejects smaller beads and comes to rest. A [five-second exposure](../pkg/render/patina.blood) uses metres and seconds. Positive Y points up.

## Art direction

Start with the [standard finishes](../pkg/render/finish_catalog.blood). Change one parameter and compare the same time and sample sequence.

```blood
let catalog = floki_render.FinishCatalog.standard()
catalog.brass.grain_m = 0.0007
let scene = floki_render.patina_scene(2.513, catalog)?
assert scene.finishes.len() == 4 && scene.transmit_sun
```

The [case](../pkg/render/patina_case.blood) has a pressed back, fluted grip, retaining ring, crystal and gasket. [Shared edges](../pkg/render/patina_turn.blood) on the grip carry normal information for the bevel shader. The [dial](../pkg/render/patina_dial.blood) uses a separate ink mask. Editing the brass finish leaves the enamel and its artwork alone.

The [bench](../pkg/render/patina_bench.blood), [shed and jetty](../pkg/render/patina_boathouse.blood) remain in the scene for reflections and shadows. A fixed seed places rain and fibres in world space. The open roof admits water. A window faces the sun.

## Physical checks

Pass display seconds to `patina_scene`. The lens moves in real time. The action slows to one tenth speed for 240 ms on either side of contact, then returns smoothly to the original timeline. [patina_clock](../pkg/render/patina.blood) maps display time to simulation time for the rain, needle and material response. Both clocks agree at the first instant, the glass strike and the last instant.

The main contact occurs at 2.5 seconds, frame 75 at 30 Hz and stereo pair 120,000 at 48 kHz. The [drop model](../pkg/render/patina_rain.blood) uses ballistic flight and a damped surface oscillation. The footprint follows the volume of a spherical cap. The retained drop loses the volume of nine satellites at separation. A small clearance separates the water and glass ray intersections.

[Tests](../pkg/render/patina_tests.blood) check volume at 81 instants, focus, event timing, angular decay and the presence of the crystal, ink, brass and water. Run them alongside the Rainlight regression to cover the [shared mesh builder](../pkg/render/film_mesh.blood).

```sh
blood --frozen test pkg/render/patina_tests.blood pkg/render/rainlight_tests.blood --engine native
```

Inspect the reflection across the curved rim and the droplet boundary during a focus pull. Compare a dry material with its wet counterpart. The cap model does not resolve fluid flow inside a bead or coalescence between separate drops. Physical appearance and sound synchronization require review of the rendered film.
