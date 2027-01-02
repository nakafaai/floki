# Migrate an offline asset package

Use [`migrate_asset`](../pkg/interop/migration/repack.blood) to repack one file and [`migrate_stage`](../pkg/interop/migration/stage.blood) to check a package against a Floki layer stack. Both functions take bytes in memory and return complete results. Neither function opens files or contacts a resolver.

## Check a single file

Pass a package-relative path and its bytes. For example, with a `Vec<u8>` named `rig`, a strict import looks like this.

```blood
let asset = floki_interop.migrate_asset("cast/hero.glb", rig.view_of())?
asset.require_clean()?
```

The suffix selects a decoder. A successful migration has decoded the whole source, encoded the target profile and reopened it to check the represented values. Keep the original bytes and the BLAKE3 `source_digest` for rollback. The `output_digest` identifies the returned bytes.

Inspect `asset.losses` before accepting a change. GLB entries identify affected source paths such as `asset.generator` and `accessors[0]`. Any change in file bytes adds a conservative `file` entry, even when only packing or whitespace changed. The strict gate checks the bytes, rejects any loss entry and requires the source and output digests to match even if the caller has cleared the diagnostics. Keep the original inventory separately. A clean second pass describes only the repacked file.

## Bind a variant and sample its motion

Author variants in [Floki graph layers](../pkg/graph/stage.blood). Keep the layers and bindings for future edits. The result retains the composed revision, including the winning layer for each selection and the source of each field.

This example expects a GLB in `rig`, a previously recorded source digest in `pin`, and animation zero on a document with a mesh at node zero.

```blood
let actor = floki_graph.GraphId.named("actor")
let choice = floki_graph.VariantChoice { set: "costume", name: "blue" }
let prim = floki_graph.PrimSpec {
    id: actor, path: "/Show/Actor", selections: [choice.clone()],
    variants: [floki_graph.PrimVariant { choice: choice.clone(), values: [.Material("silk")] }],
}
let layers: Vec<floki_graph.StageLayer> = [
    floki_graph.StageLayer { id: floki_graph.GraphId.named("base"), strength: .Asset, prims: [prim] },
]
let bindings: Vec<floki_interop.StageAssetBinding> = [
    floki_interop.StageAssetBinding { prim: actor, variant: .Some(choice), path: "cast/hero.glb" },
]
let files: Vec<floki_interop.MigrationSource> = [
    floki_interop.MigrationSource { path: "cast/hero.glb", bytes: rig, expected_digest: .Some(pin) },
]
let options = floki_graph.Composition { rate_num: 24000, rate_den: 1001 }
let package = floki_interop.migrate_stage(layers, options, bindings.view_of(), files.view_of())?
let request = floki_interop.GlbCacheRequest {
    node: 0, primitive: 0, animation: .Some(0),
    frames: floki_core.IndexRange { start: 10, end: 15 },
}
let cache = package.animation_cache("cast/hero.glb", request)?
let at_cut = cache.sample(12)?
```

Frame 12 is exactly 1001/2000 seconds. The [position cache](../pkg/interop/migration/cache.blood) computes each absolute instant from the reduced rational rate. Frame zero is clip time zero. Only the pose evaluation uses floating-point seconds. A subrange keeps its frame numbers and excludes the end. Use `.None` for the bind pose. Tracks hold their endpoints. A standalone `asset.animation_cache(rate, request)` takes an explicit `floki_core.RationalRate`.

The cache holds world-space positions in metres, fixed triangle indices, the skin index, request, rate and canonical GLB digest. Empty indices mean consecutive triangles. Use the original GLB for normals, UVs, shading, skeletons and editable tracks. The cache covers one mesh instance and primitive. It applies no additional prim transform or retiming from a separate USDA file. A request permits up to 4,096 frames and 4,194,304 total vertex samples. Invalid selections, stale bytes, overflowing times and consecutive instants that collapse to the same floating-point second fail.

## Resolve the package

- Supply every file once. Binding paths start at the virtual package root. A binding without a variant is always active for its visible prim. A variant binding uses the composed selection on that prim. Unknown choices and bindings outside the composed roots fail.
- Declare sidecars in `MigrationSource.dependencies` relative to the containing file. For example, `fx/mask.png` on `set/hero.glb` resolves to `set/fx/mask.png`. A generated UsdVol layer supplies its own VDB edge. Do not repeat that edge. Sidecars cannot enable unsupported external GLB or USD references.
- The [resolver](../pkg/interop/migration/dependencies.blood) validates all files and arcs, including inactive alternatives. Missing files, duplicate edges, cycles and incorrect optional source digests fail the entire operation. `assets` includes every supplied file. `active` lists selected files and their transitive dependencies. Both use lexical path order. Only active GLBs can be sampled through the package.
- Inspect each asset's losses and each prim's `deferred` IDs. `package.require_clean()` also refuses deferred payloads. To admit a payload, provide its target in the layers and use `Composition.load` with an adequate `payload_limit`.
- Use exact ASCII names with letters, digits, underscores, dots and hyphens, separated by forward slashes. The [path rules](../pkg/interop/migration/paths.blood) reject empty segments, dot segments, trailing dots, device names, URI escapes, drive prefixes, backslashes, case-insensitive file collisions and file/directory conflicts. Limits are 255 bytes per segment and 1,024 per path. The file map defines containment. A host writing to disk must separately enforce filesystem containment, including links and junctions.
- A package accepts 1 to 1,024 files, 1 to 4,096 bindings and up to 4,096 dependency edges. Input and output each have a 256 MiB budget. Repeated reads of paired VDBs have a separate 256 MiB budget. The [individual codec limits](interop.md) still apply.

## Format audit

| Input | Checked result | Limits |
| --- | --- | --- |
| Embedded GLB 2.0 | Reopened document, exact skin and animation values, reported repacking losses | External URIs, unsupported extensions, morph targets and changing topology fail. Standalone glTF and BVH use separate workflows. |
| OpenEXR | Single uncompressed scanline part, signed windows, line order, explicit color metadata and all named HALF, FLOAT and UINT planes | Deep, multipart, tiled and compressed images fail. A flat Z channel holds one depth per pixel. Ancillary attributes outside the typed profile can be lost. |
| PNG | RGBA8 values, including RGB under zero alpha | The writer can drop ancillary chunks and suggested palettes. No color conversion is applied. |
| OpenVDB | Scalar format 225 archive, transforms, grids, supported metadata and cell records | Compression, file UUID and generated statistics can change. A change to decoded grid records fails. |
| USDA or text USD | One editable Floki ABI 1 layer with its optional clock | Native composition arcs, variants, arbitrary time samples and external references fail. USDC and USDZ are rejected. |
| Paired UsdVol | Exact standalone layer emitted by [`VdbCodec.encode_stage`](../pkg/interop/stage/volume.blood) with its contained VDB | The whole layer must match regeneration from the resolved VDB. A matching path alone is insufficient. |
| Alembic, MaterialX, OCIO and unknown formats | Explicit unsupported diagnostic | No geometry-cache conversion, shader translation or color configuration import is attempted. |

## Reproduce the CPU checks

After fetching the locked dependencies in a Floki workspace with Blood 0.0.30, run the focused native tests.

```sh
blood --frozen test --engine native pkg/interop/migration/repack_tests.blood pkg/interop/migration/cache_tests.blood pkg/interop/migration/stage_tests.blood
```

The [binary controls](../pkg/interop/migration/repack_tests.blood) include a shifted EXR offset table, associated-alpha recomposition, exact integer IDs and unsupported headers. The [hand-built GLB](../pkg/interop/migration/cache_tests.blood) checks a translated joint, inverse bind and a weighted vertex. The [stage cases](../pkg/interop/migration/stage_tests.blood) exercise layer overrides, payload admission, contained VDB references, dependency failures and reordered inputs. All fixtures are generated in memory. These tests establish the Floki CPU profiles only. External reader interoperability and device performance require separate evidence.
