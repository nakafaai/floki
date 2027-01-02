# Cinder

Cinder is a five-second study of a wood fire. A pocket of trapped gas forces apart a check in the near log. Gas flow peaks at 2.20 seconds, frame 66 at 30 frames per second. The split stays open as the pressure falls.

## Sample the crack at frame 66

Call [`floki_render.cinder_scene(seconds)`](../pkg/render/studies/cinder/scene.blood) with a finite time from 0 through 5. The result is a [`floki_film.FilmScene`](../pkg/film/scene.blood) in metres with Y up. Use a 16:9 gate for the intended composition. At 30 Hz the take has 150 frames indexed from 0 through 149. Exactly 5 seconds is available as an endpoint sample.

Start with the [scene test](../pkg/render/studies/cinder/scene_tests.blood). From the repository root, run `blood --frozen test pkg/render/studies/cinder/scene_tests.blood --engine native`. It builds the scene without opening a device. In a Blood test that depends on `floki_core`, `floki_render` and `floki_gpu`, select one frame and size the first group of scanlines like this.

```blood
let frame = floki_core.FrameIndex { value: 66 }
let mark = floki_core.time_at(frame, .Fps30)?
let scene = floki_render.cinder_scene(mark.value.to_f64() / 1000000000.0)?
let strip = floki_gpu.FilmStrip {
    width: 1920, height: 1080, first_row: 0, rows: 64, samples: 32, seed: 701,
}
assert strip.pixel_count()? == 122880
assert scene.medium.voxels.len() == 4153344
```

The scene owns its triangles and volume. A render host can pass both `scene` and `strip` to the [Windows film interface](../pkg/gpu/film/host/windows.blood) with its device request, validated reflection and shader module. Reuse the same scene for the remaining rows of this exposure. The final strip has 56 rows at this resolution.

## Expose the take

The lens starts on the end grain and moves left, just high enough to look across the crown. The focus plane reaches the vent before the crack and follows the plume during the recovery. The [firebox](../pkg/render/studies/cinder/masonry.blood) has brick returns, a projecting lintel and an open flue. The cool directional key enters through the flue. [Forged andirons](../pkg/render/studies/cinder/iron.blood) frame the [ash bed](../pkg/render/studies/cinder/ash.blood). The room behind the camera closes the reflected environment.

For a 180-degree shutter centred in each frame, use times `(frame + 0.25 + (stratum + 0.5) / (2 * strata)) / 30` in floating point. With two strata the first exposure of frame 66 samples 2.2125 seconds. Build the scene once for each shutter time. Keep the sequence seed fixed across frames and give the strata disjoint sample intervals. Average linear radiance and both raw moments with the same weights before [resolving the image](../pkg/render/film_resolve.blood). Keep exposure fixed and check the hottest core on the output transform.

| Time in seconds | What to inspect |
| --- | --- |
| 0.30 | The end grain and chipped charcoal should hold still as the lens moves. |
| 2.20 | The near lip should clear the ignition point. The pressure peak coincides with sample 105,600 at 48 kHz. |
| 2.27 | Check that individual sparks tumble away from the split and cool without strobing. |
| 3.60 | Check the cool edge of the smoke against the brickwork and look for a visible volume boundary. |
| 4.93 | The crack should remain open as the glow falls away. |

## Follow a parcel

The [source model](../pkg/physics/studies/cinder/vent.blood) reconstructs the last 192 parcel ages at 240 Hz. It includes a history before the first exposure, so the first frame sees a burning fire. Each sample starts from its absolute shutter time. The order of frame requests has no effect on a later frame.

1. A fissure releases preheated volatiles into a moving air stream. The [billet coordinates](../pkg/render/studies/cinder/fuel.blood) locate a dozen outlets on the wood, including two smouldering sources. Each outlet sets a diameter, a fuel flow and a lateral exit velocity.
2. Entrained air supplies oxygen and raises the heat capacity of the mixture. The reaction consumes fuel and oxygen. Blue emission follows the power released in fresh gas. As more of the charge burns, soot forms and its thermal radiation becomes dominant. Smouldering wood releases soot from the start.
3. Buoyancy carries the gas through the cross-draft. Two smaller rolls travel up through the larger eddies, changing both the velocity of the gas and the rate at which it entrains air. All outlets sample those rolls at the same world position and time. Radiation and cooling remove heat. Hot, lean gas consumes some of its soot.
4. The [medium builder](../pkg/render/studies/cinder/volume.blood) distributes soot and radiance over curved sections. A rich jet burns along two exposed lips around a dimmer centre. Strain moves energy between the lips while preserving the integral across the section. The thinnest sections use four samples across each cell to reduce changes in optical mass during motion.
5. Two smouldering outlets on opposite sides of the fire release cool smoke. A fraction of the soot curls away from each rising plume into a narrower filament. The two parts share the original extinction and light. The cool gas scatters blue-grey light and picks up a warmer tint near the hearth.

The effective heat release of 16.8 MJ/kg and oxygen consumption of 1.244 kg/kg use [NIST wood crib data](https://www.nist.gov/el/fcd/multiple-item-transient-combustion-calorimetry/test142woodcribr1). The mass extinction coefficient of 8,700 m²/kg follows the [FDS technical reference](https://nvlpubs.nist.gov/nistpubs/SpecialPublications/NIST.SP.1018e6.pdf#page=113). These values set the scale of the model. The pressure history, entrainment, soot formation and oxidation rates are artistic controls. This reduced model does not predict fire safety or solve the full pressure field.

## Inspect the fuel

Each log has a [continuous skin](../pkg/render/studies/cinder/heart.blood). Both cuts share their outermost vertices with the bark, including the torn shoulder on the near end. Branching cracks cross uneven growth rings around an off-centre pith.

The [bark](../pkg/render/studies/cinder/bark.blood) follows the twist of the wood around two knots. To form drying cracks, the model scatters sites in the grain and cuts a groove where the distances to the two closest sites converge. Long fibres cross several patches of char. Short [splinters and flakes](../pkg/render/studies/cinder/peel.blood) project from the cut and bridge some of the grooves. Each has a heel, a curled top and an underside.

The pressure pulse parts the banks of the main split around a fixed root. Recess depth, local air access and ash cover set the glow at each vertex. The pulse heats exposed carbon near the vent. The set of emitting triangles stays fixed as the banks move. This is a reduced surface response. Gas transport and oxidation use the separate parcel model above.

[Carbon flakes](../pkg/physics/studies/cinder/spark.blood) leave that same vent. Their birth times sample the pressure release, with occasional independent sparks from other fissures. The solver advances gravity, drag and cooling to the exact shutter time. Oxidation thins the carbon and returns heat to its surface. The [spark geometry](../pkg/render/studies/cinder/spark.blood) follows each flake's orientation. Its apparent streak comes from shutter integration.

Each [fallen coal](../pkg/render/studies/cinder/clinker.blood) has a lobed body under separate scales of mineral crust. The body and crust sit on the displaced triangles of the ash bed. Gaps between scales expose a hotter layer. An analytic heat response integrates the charge released at the vent and applies a 280 ms cooling time. Heating falls off with distance. This lets the coals brighten after the crack while their dark crust stays in place.

## Film coefficients

The [film grid](../pkg/film/scene.blood) holds 192 × 208 × 104 cubic cells at 1.875 mm spacing, ordered with X varying fastest. RGB contains emitted and scattered light per metre. The fourth channel is extinction per metre. All six boundaries taper to vacuum. The renderer integrates the grid on camera and reflected paths. One finite light at the radiated-power centroid approximates illumination of nearby solids.

The [film program](../pkg/gpu/film/program/camera.blood) displaces the lookup with a [curl field](../pkg/gpu/film/shaders/vorticity.blood) and evaluates [fine structure](../pkg/gpu/film/shaders/cinder_medium.blood) after grid interpolation on primary and reflected paths. The scene sets `combustion_s` to the shutter time. The density correction follows a continuous draft in world space. A three-band Wien correction adjusts hot soot and a short local attenuation term shades cooler smoke. Use the [film study](film-studies.md) to compare the first flash at frame 66 with the later flakes at frame 68.

## Check the model and measure setup

```sh
blood --frozen test pkg/physics/studies/cinder/vent_tests.blood pkg/physics/studies/cinder/spark_tests.blood --engine native
blood --frozen test pkg/gpu/film/shaders/cinder_medium_tests.blood pkg/render/studies/cinder/scene_tests.blood pkg/render/studies/cinder/motion_tests.blood --engine native
blood --frozen test pkg/render/studies/cinder/wood_tests.blood pkg/render/studies/cinder/volume_tests.blood --engine native
```

The [reaction tests](../pkg/physics/studies/cinder/vent_tests.blood) cover energy, oxygen, soot growth, the divergence of the smaller rolls and repeatable time sampling. The [medium tests](../pkg/render/studies/cinder/volume_tests.blood) reverse the strain, distinguish fresh gas from scattering smoke and check the integral of each band. A host that grades smoke by colour should preserve blue light with high emission relative to extinction at the root.

The [wood tests](../pkg/render/studies/cinder/wood_tests.blood) follow shared edges around the split and across both cuts in the packed film geometry. They check that the lens sees the vent while the wood hides the root. Eight samples spaced 1/120 second apart check the movement, normals and material of each triangle during the release. The remaining CPU checks cover the volume boundary, ash and coal closure, spark flight and framing. Inspect the rendered exposures to judge flame width, visibility through smoke and motion blur.

To time setup, run the [scene benchmark](../pkg/cli/film/scene_bench.blood) after `blood --frozen check`.

```sh
blood --frozen --read-only-store bench pkg/cli/film/scene_bench.blood -k bench_cinder_scene --samples 5
```

Each iteration constructs and releases one complete host scene at 2.20 seconds, including the medium. Report the commit, Blood version, CPU, machine load and sample distribution. Measure GPU upload, traversal, resolution and encoding separately before reporting end-to-end throughput. Review motion and colour on the decoded film.
