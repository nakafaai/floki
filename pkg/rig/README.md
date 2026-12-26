# Character rig

The rig builds body geometry, expression controls and speech poses for the renderer. The [morphology rules](morphology.blood) use body dimensions, posture and garment descriptions. [Facial actions](face_facs.blood) determine the pose of the eyes, mouth and accessories.

## Material calibration

Garments, hair, eye surfaces and facial details use the [shared calibration chart](../core/calibration.blood). The rig returns normalized sRGB components. Shaders and scene assembly convert them to linear light once. Neutral steps provide repeatable contrast. Explicit fabric and accessory colors select named chromatic controls.

Run `blood test pkg/rig` from the workspace root to check the rig with the bundled scene.
