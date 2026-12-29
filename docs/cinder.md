# Cinder

Cinder is a five-second study of a wood fire. A pocket of trapped gas forces apart a check in the near log. Gas flow peaks at 2.20 seconds, frame 66 at 30 frames per second. The split stays open as the pressure falls.

## Follow a parcel

The [source model](../pkg/physics/cinder.blood) reconstructs the last 192 parcel ages at 240 Hz. It includes a history before the first exposure, so the first frame sees a burning fire. Each sample starts from its absolute shutter time. The order of frame requests has no effect on a later frame.

1. A fissure releases preheated volatiles into a moving air stream. The [billet coordinates](../pkg/render/cinder_fuel.blood) locate the source in metres with Y up.
2. Entrained air supplies oxygen and raises the heat capacity of the mixture. The reaction consumes available fuel and oxygen. Radiation and cooling remove energy from the gas.
3. Buoyancy accelerates the mixture through a cross-draft and a finite-core vortex. Hot, lean gas consumes some of its soot. The remaining carbon follows the flow.
4. The [medium builder](../pkg/render/cinder_volume.blood) distributes the soot and radiance over curved sections. A rich hot jet concentrates emission near the outside of its section. A cold section scatters blue-grey light and picks up a warmer tint near the hearth.

The effective heat release of 16.8 MJ/kg and oxygen consumption of 1.244 kg/kg use [NIST wood crib data](https://www.nist.gov/el/fcd/multiple-item-transient-combustion-calorimetry/test142woodcribr1). The mass extinction coefficient of 8,700 m²/kg follows the [FDS technical reference](https://nvlpubs.nist.gov/nistpubs/SpecialPublications/NIST.SP.1018e6.pdf#page=113). These values set the scale of the model. The pressure history, entrainment, soot formation and oxidation rates are artistic controls. This reduced model does not predict fire safety or solve the full pressure field.

## Inspect the fuel

The [heartwood](../pkg/render/cinder_heart.blood) has an off-centre pith, uneven growth rings and recessed radial checks. The sawn ends share their outer samples with the axial surface. Individual [charcoal plates](../pkg/render/cinder_bark.blood) close around a raised top, four chipped walls and a buried underside. Their ends stagger along the grain. The pressure pulse separates the two sides of the main fissure and exposes its incandescent bed.

## Film coefficients

The [film grid](../pkg/gpu/film.blood) holds 192 × 208 × 104 cubic cells at 1.875 mm spacing, ordered with X varying fastest. RGB contains emitted and scattered light per metre. The fourth channel is extinction per metre. All six boundaries taper to vacuum. The renderer integrates the grid on camera and reflected paths. One finite light at the radiated-power centroid approximates illumination of nearby solids.

The optional [Slang function](../pkg/gpu/cinder_medium.blood) evaluates finer structure at each marching point. Call `cinderMedium(gas, worldMetres, seconds, cellMetres)` immediately after interpolating the grid. Supply the same time used for the scene. The function uses the film program's `textureNoise` and adds no resources. Its density corrections follow a continuous draft in world space. A three-band Wien correction adjusts hot soot and a short local attenuation term shades cooler smoke. A host that composes this function into the film program must compile and review the resulting source, reflection and executable together.

## Check the model

```sh
blood --frozen test pkg/physics/cinder_tests.blood pkg/gpu/cinder_medium_tests.blood --engine native
blood --frozen test pkg/render/cinder_wood_tests.blood pkg/render/cinder_volume_tests.blood --engine native
```

These are CPU checks. They cover energy and oxygen, repeatable time sampling, spectral response, integration of a curved packet, the volume boundary, plate closure and movement of the split. They do not measure a GPU or establish picture quality.
