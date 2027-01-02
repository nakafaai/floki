# Patina

Follow a drop of water from the workshop roof to a ship's compass. The camera moves from the needle to the glass. The needle settles while a new drop spreads, ejects smaller beads and comes to rest. A [five-second exposure](../pkg/render/studies/patina/scene.blood) uses metres and seconds. Positive Y points up.

## Art direction

Start with the [standard finishes](../pkg/render/finish_catalog.blood). Change one parameter and compare the same time and sample sequence.

```blood
let catalog = floki_render.FinishCatalog.standard()
catalog.brass.grain_m = 0.0007
let scene = floki_render.patina_scene(2.513, catalog)?
assert scene.finishes.len() == 4 && scene.transmit_sun
```

The [case](../pkg/render/studies/patina/case.blood) has a pressed back, fluted grip, retaining ring, crystal and gasket. [Shared edges](../pkg/render/studies/patina/turn.blood) on the grip carry normal information for the bevel shader. The [dial](../pkg/render/studies/patina/dial.blood) uses a separate ink mask. Editing the brass finish leaves the enamel and its artwork alone.

The [bench](../pkg/render/studies/patina/bench.blood), [shed and jetty](../pkg/render/studies/patina/boathouse.blood) remain in the scene for reflections and shadows. A fixed seed places rain and fibres in world space. The open roof admits water. A window faces the sun.

## Physical checks

Pass display seconds to `patina_scene`. The lens moves in real time. The action slows to one tenth speed for 240 ms on either side of contact, then returns smoothly to the original timeline. [patina_clock](../pkg/render/studies/patina/scene.blood) maps display time to simulation time for the rain, needle and material response. Both clocks agree at the first instant, the glass strike and the last instant.

The main contact occurs at 2.5 seconds, frame 75 at 30 Hz and stereo pair 120,000 at 48 kHz. The [drop model](../pkg/render/studies/patina/rain.blood) uses ballistic flight and a normal strike on the glass. The main drop has a radius of 1.66 mm. It reaches the crystal at 2.77 m/s. The [spreading model](../pkg/physics/drop_sheet.blood) grows the initial contact radius with the square root of elapsed time. The maximum uses the [quarter-power scaling of the Weber number](https://www.cambridge.org/core/journals/journal-of-fluid-mechanics/article/abs/maximal-deformation-of-an-impacting-drop/F098BFF4A3AA5C515B1A37E7A43CFE0B). The wetting, damping and rim coefficients are art controls. They have not been calibrated to a specific glass coating.

The [contact profile](../pkg/render/studies/patina/impact.blood) redistributes water from the centre into a raised rim. At 6 ms after the strike, nine beads leave local high points around the rim. Their original velocities continue to drive their flight after the main sheet recedes. The [closed surface](../pkg/render/studies/patina/sheet.blood) uses the volume of the actual triangles to correct height after spreading and separation. A small clearance separates the water and glass ray intersections.

The [magnetized pointer](../pkg/render/studies/patina/pointer.blood) has a pressed spine, two bevelled edges and a closed root on each side of the spindle. Both halves swing together. The polished edges remain exposed on the painted half.

[Scene tests](../pkg/render/studies/patina/scene_tests.blood) check spherical caps at 81 instants, focus, event timing, angular decay and the presence of the crystal, ink, brass and water. [Contact tests](../pkg/render/studies/patina/impact_tests.blood) integrate the volume of the emitted triangles. They also check winding, shared edges and the separation between glass and water. Run them alongside the Rainlight regression to cover the [shared mesh builder](../pkg/render/film_mesh.blood).

```sh
blood --frozen test pkg/physics/drop_sheet_tests.blood pkg/render/studies/patina/impact_tests.blood --engine native
blood --frozen test pkg/render/studies/patina/scene_tests.blood pkg/render/studies/rainlight/scene_tests.blood --engine native
```

Inspect the reflection across the curved rim and the droplet boundary during a focus pull. Compare a dry material with its wet counterpart. The model does not resolve internal flow, contact friction or coalescence between separate drops. Physical appearance and sound synchronization require review of the rendered film.
