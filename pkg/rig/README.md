# Character rig

The rig builds body geometry, expression controls and speech poses for the renderer. The [morphology rules](morphology.blood) use body dimensions, posture and garment descriptions. [Facial actions](face_facs.blood) determine the pose of the eyes, mouth and accessories.

The [pose solver](ik.blood) constructs X, Y and Z rotations from paired sine and cosine values in double precision. Rotations compose with the [Hamilton product](../math/README.md). A rotation about one axis stores the sine of the half angle in that component and the cosine in the scalar component.

## Material calibration

Garments, hair, eye surfaces and facial details use the [shared calibration chart](../core/calibration.blood). The rig returns normalized sRGB components. Shaders and scene assembly convert them to linear light once. Neutral steps provide repeatable contrast. Explicit fabric and accessory colors select named chromatic controls.

Run `blood test pkg/rig` from the workspace root to check the rig with the bundled scene.

## Import a tagged viseme pose

The scene ABI and mouth dictionary are separate versions. ABI 1 scenes still use the current 18 channels. Use [`migrate_visemes`](viseme_schema.blood) on explicitly tagged imports. Set `visemeSchema` to 1 for the historical dictionary or 2 for the current one. Keep the speaker, language, reading mode and timing source with each pose.

| Historical IDs | Current channels |
| --- | --- |
| V00 through V02 | V00 through V02 |
| V03 through V07 | V09 through V13 |
| V08 | V15 |
| V09 | V14 for a velar such as /k/ or /ŋ/, V17 for /h/. Missing IPA fails with `legacy_V09_requires_ipa`. |
| V10, V11 | V17 for /ʔ/, V16 for /w/ |
| V12 through V17 | V03 through V08 |

Use the [current dictionary](viseme_ipa.blood) for the full phone list. `VisemeMigration` keeps every original weight and confidence value. Its `frame()` method checks the mapping again and normalizes after combining contributions. `Rig.sample_migrated` checks the speaker ID and evaluates the pose at the requested time. Existing scenes are never guessed to be legacy data.

Run `blood test pkg/rig/viseme_schema_tests.blood` for all 18 IDs, the 26 Indonesian letter names, explicit vowel distinctions and invalid imports.
