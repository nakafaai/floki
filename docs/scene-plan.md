# Measure a set or scene

Build the [Floki CLI](production-guide.md#development) and run these commands from the repository root. Choose new output names on each run.

```sh
./floki plan --example gate.html
./floki plan builtin:calibration-studio room.html
./floki plan builtin:calibration-studio detail.html 0 1000000000 0.35
```

Open a file directly in Chrome. It contains the drawing, controls and full measurement record. It needs no server, script or network. A successful export means the CLI opened a new file, wrote the document and read back identical bytes. Keep the SHA-256 from the JSON receipt with the source revision. The HTML includes object names, coordinates and IDs.

## Check a blocked gate

The [complete workshop example](../pkg/cli/plan/example.blood) uses three contact solids. Pick **Stop** to inspect its bearing on **Plinth**. Its bottom and the plinth top share Y = 0 m. The entire underside must fit within 0.000002 m. This checks seating only.

Pick **Gate**. Its reference extent is 1 × 0.625 × 0.0625 m along X, Y and Z. It swings from 0 to π/2 about +Y. The stop centre is at (0.5, 0.25, −0.5) m. Both end poses clear it. At π/4 its horizontal distance from the pivot is √0.5 m, inside the one-metre leaf, and the two height intervals overlap. Look for a negative witness. The [continuous sweep](../pkg/math/contact/hinge.blood) encloses the smallest signed separation to 0.000001 m. The orange line samples the centre 49 times. Only the sweep supplies the reported clearance.

## Read the drawing

Use one local datum for the whole plan. With a distant site, call [to_camera_relative_m](../pkg/graph/world_partition.blood) on every integer millimetre position with the same origin before creating boxes or admitting vertices. Keep the site origin with your source. Use the same frame for pivots, eye, targets and cut level. At 100 km, adjacent float32 positions are 0.0078125 m apart. Rounding absolute positions first erases a 2 mm gap. The [shifted control](../pkg/render/plan/survey_tests.blood) requires the gap within 0.0000001 m after rebasing.

The pose bridge rejects spacing above 0.0001 m. A plan also refuses coarse admitted bounds with `plan.local_frame`. This is a resolution check. It cannot recover digits lost before admission. Already-quantized boxes and RenderScene vertices must originate in the local frame. Measurement tolerances describe the supplied geometry only.

The datum is world (0, 0, 0). Positions use right-handed metres with +Y up, consistent with [glTF 2.0 coordinate units](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html#coordinate-system-and-units). Floki cameras look along local −Z. A positive rotation about +Y moves +X toward −Z. The manifest stores degrees. Hinge records store radians.

| View | Right | Up | Projection |
| --- | --- | --- | --- |
| Top | +X | −Z | Orthographic |
| Front | +X | +Y | Orthographic |
| Side | −Z | +Y | Orthographic |
| Orbit | Depends on azimuth | Projected +Y | Perspective |

Use the scale bar only in the three orthographic views. The orbit buttons choose eight viewpoints at 45° intervals around the drawing centre. N denotes the −Z side. **Shell** reveals walls and the ceiling. **Cut** keeps Y at or below the chosen height and draws section edges. Switch both on to look into the room from above. As in a [plan cut plane](https://help.autodesk.com/cloudhelp/2022/ENU/AutoCAD-Architecture/files/GUID-4E7897DB-9E1E-42D2-BAB4-49E1D9CA87A0.htm), changing the level changes which surfaces appear. Here the elevation is absolute. The default 1.2 m is a drawing choice. Open sections have no invented caps.

Select a face or a name. **Isolate** hides other objects and camera lines. It reveals a selected wall or ceiling even with **Shell** off. **Cut** still applies. Turn it off to inspect a fixture above the cut. **All objects** restores the shell and trace settings. The drawing fits all motion and camera paths. The view centre can differ from the world origin, which is the floor centre in a serialized room.

The dimension lines show the two projected spans in each axial view. Dimensions are the differences between the largest and smallest world coordinates of the full object, even after cutting. Centre means the midpoint of those bounds. A rotated object can have larger world spans than its local edge lengths. Figures round to 0.0001 m. Expand **Source measurements** for unrounded vertices, checks and identifiers. The document uses [CSS 3D rendering contexts](https://www.w3.org/TR/css-transforms-2/#3d-rendering-contexts) for depth order and picking. A face selection identifies a plan object, with no production pixel or frame receipt.

## Use your own world

`floki plan WORLD.json NEW.html [PART_INDEX TIME_NS CUT_M]` accepts the [world manifest](../pkg/graph/manifest.blood). The optional arguments select a zero-based part, an absolute nanosecond within that part and a finite world Y height in metres. Defaults are 0, 0 and 1.2. The example at 1000000000 ns selects the second shot at its cut. Invalid options, unsupported physics bindings, duplicate identities and existing output paths fail.

[Room dressing](../pkg/render/scene_builder.blood) supplies the components of each named fixture, including generated clutter. The calibration block occupies X = 0.75 to 1.25, Y = 0 to 0.6 and Z = −0.25 to 0.25 m before display rounding. The [native check](../pkg/render/plan/world_tests.blood) allows 0.000001 m for the float32 instance records. The camera axis runs from the evaluated eye to the focus point. The path samples the shot, independently of the chosen drawing time. The two gate results project the bounds centre through the actual wide and vertical matrices. A centre can fall outside while part of the object remains in frame. A centre inside can be occluded.

The room check compares oriented envelopes of emitted parts between distinct props and between props and the shell. It skips internal joints, shell against shell, sky and decals. It reports the least signed gap for each object pair at or below 0.0005 m. Negative gaps indicate overlap of the measured envelopes. Face rounding and the nominal sizes of non-box shapes limit what this implies for the visible surfaces. The 32,768 part-pair budget stops before a partial object pair. Compare tested and candidate counts. An unchecked pair, missing bearing, unmeasured actor or absent simulation remains unresolved.

The calibration room has six shell groups, eight props and ten wall markings. Choose **Front**, select **north / crosshair 2** in the list and turn on **Isolate**. The centre lies 0.0015 m inside the north wall plane at Z = −2.5 m. The drawing uses the emitted decal envelope. Its name combines the supporting surface, kind and zero-based recipe index. Changing the recipe can change these identities. The [raised fixture control](../pkg/render/plan/world_tests.blood) also checks a box touching the wall above the default cut and compares every piece with the regular renderer.

## Use a typed scene

In a Floki workspace with [render](../pkg/render/README.md#measure-a-scene) and [Companion](../pkg/companion/README.md#open-an-offline-plan), pass an admitted `floki_render.RenderScene` to the following function.

```blood
priv fn inspect(scene: floki_render.RenderScene) -> str fails { floki_core.FlokiError } {
    let plan = scene.plan()?
    floki_companion.plan_document(plan, 1.2)?
}
```

The plan reads the actual admitted triangles, including nonuniform placement and any previous corner positions. The [rotation test](../pkg/render/plan/survey_tests.blood) scales a 2 × 2 × 0.5 m solid by (2, 0.5, 3) and turns it a quarter turn around Y. Its expected world spans are 1.5 × 1 × 4 m. Use `plan.sheet()` for object, provider, primitive and source-face identities. The path joins previous and current bounds centres when every vertex has history. Triangle data alone cannot establish support or an intervening collision.

For typed solids, pass the contact boxes themselves to `ScenePlan.add_box`. An offset doorway keeps its actual occupied pieces. The plan checks up to 32,768 static pairs in insertion order. It records signed separations at or below 0.0005 m with both object IDs. A negative value means penetration of these solids. No remaining pairs are certified. Add the supported faces and hinge relationships from the world as in the workshop example. A bad input or unresolved sweep returns an error. Handle it before export. The viewer refuses more than 60,000 drawing elements. Use a scoped exposure for larger worlds.
