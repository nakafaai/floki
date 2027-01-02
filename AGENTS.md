# Working on Floki

Use Blood 0.0.30 with the standard library from the same release. The [workspace](workspace.blood) lists all workspace packages in strict topological dependency order. The [lock](package.lock) records the source revision and content digest of each external package. TLS code requires the `tls.Tls` capability and cryptographic operations require `crypto.Crypto`; Floki supplies the pre-alpha `tls.Unaudited` and `crypto.Unaudited` layers at its host and grant-issuer roots.

## Check a change

1. Run `blood pkg fetch` from the repository root. Add official packages with `source: .Blood` and explicit capability grants. Use `blood pkg update` only for intentional dependency changes. Review the resulting lock and update the [source policy](pkg/cli/source_audit.blood) for each reviewed manifest or lock change.
2. Run focused tests while editing, for example `blood --frozen test pkg/core pkg/math`. For final verification run `blood --frozen check` first. Use `--frozen --read-only-store` on subsequent commands for that snapshot. Repeat the check after any source edit.
3. Build the [CLI](pkg/cli/README.md) and follow the [development checks](README.md#development). Inspect the full dependency map, the committed source inventory and the guide coverage of the proposed change. Keep the matching user guide current in the same pull request.
4. Set `BLOOD_NO_VERDICT_CACHE=1` for fresh test results. A full test run on Windows or macOS selects hardware tests. Use the CPU checks documented for each package on machines without a reserved device. Label device evidence with its actual backend.

For a guide change, check the linked example against its source and run it when its platform is available and authorized and check relative links, heading anchors and command options. Separate procedural Blood APIs, serialized world inputs, offline compiler evidence and device measurements. Keep regression images and their provenance in the test documentation.

## Keep contracts explicit

- **SOTA Hybrid Audio:** Strictly ban code-synthesized oscillators/beeps and unverified audio in demonstration films and games. Allow audited AI studio audio generation (Astra 6.3 `audiogen`, Google Flow Music Lyria 4, ElevenLabs) alongside verified field recordings, recorded Foley, and original acoustic music when paired with `CREDITS.md` provenance, SHA-256 pins for every input recording and stem, 48 kHz mastering/loudness/clipping checks (BS.1770 / EBU R128), zero private `.dat` continuation leaks in Git or asset directories, and native ear-check QA of the decoded programme (synchronization, loudness, and clipping).
- **Capability-First Native Multimodal QA:** Select the best available native multimodal reviewer by modality and availability with zero rigid model lockout. Astra (`gpt-6.3-astra`) supports `video_understanding` up to 60 fps and 1:1 `view_image`; because its audio path downsamples to 24 kHz mono, pair it with a 48 kHz stereo `.wav` check for loudness, clipping, and stereo imaging. Neon (`gemini-4-neon`) inspects local media directly through `read_file` with `VideoOptions` up to 24 fps and `AudioOptions` up to 30 min, including `.flac` and offline-only clips.
- Build Floki as an agent-first, 100% Pure Blood, 100% GPU-first unified game, cinema, and live companion engine (see [ADR 0002](docs/adr/0002-unified-game-cinema-companion.md)). Extend the modular DAG architecture cleanly whenever a real production requirement is missing instead of faking physics or taking shortcuts. Target public release readiness without artificial holds once every picture, decoded non-oscillator audio, hardware parity, and production proof passes.

- Keep data, simulation and rendering decisions in Blood. Prefer the standard library and pinned packages when their precision, units, validation and error semantics match. The [standalone Vulkan builder](scripts/compile_slang.blood) owns process execution. Update its Git blob pin in the source policy after reviewing changes. Keep host I/O at the edge.
- Preserve the public `floki_core` clocks, seed stream, record layouts and `floki_math` double-precision camera conventions. Test independent expected values at cuts, overflow boundaries and projection edges.
- Keep runtime formats current only: 48-byte frame v2 records, schema-2 game saves, `visemeSchema` 2 for runtime speech, canonical EXR files with an explicit ACEScg profile, modern MCP 2026-07-28 with per-request metadata, current editorial verification without a profile flag, and Companion `/v1/s/{session}/control` and `/v1/s/{session}/events` routes. Explicit offline helpers (`migrate_visemes`, `decode_ap1_offline`) are not runtime defaults.
- Maintain `only_blood_sources: true` with zero native or shader source files (`native_source_files: []`). Review every change to package manifests, `workspace.blood`, `package.lock`, `blood-lint.json`, or `scripts/compile_slang.blood` against the [source boundary inventory](docs/source-boundary.md). Keep generated binaries, toolchain paths, credentials and machine-specific settings outside Git. Run device checks only with explicit access.

## Blood style and size ratchet

### Module size
Keep new and newly split `.blood` modules at a soft target of `250-500` non-doc lines and a hard ceiling of `<= 800` non-doc lines. Split by domain concept or merge hotspot into deep modules with colocated `*_tests.blood` exercising the public surface. Never slice files mechanically for line count.

### Shrink-only ratchet
Pre-existing files above `800` non-doc lines and pre-existing folders above `25` non-test `.blood` files carry explicit shrink-only ceilings in the Pure Blood source audit. Before expanding a file or folder above its ceiling, extract the area you touch into a focused module and lower or remove the ceiling.

### Folder shape and naming
Organize internal splits in plain subfolders without fake subpackages. Fold `3+` `x_*` files into `x/`. Aim for `~15` non-test `.blood` files per folder and keep new or compliant folders at `<= 25`. Keep `util/`, `misc/`, `helpers/`, `common/`, `foo/foo.blood`, and 2-4 letter C-style file prefixes out of the tree.

### Idiomatic Blood 0.0.30
Keep `blood-lint.json` at `{"lexicon": true}` with zero warnings. Write explicit `pub` and `priv` visibility, `.len()`, leading-dot variants like `.Some(x)`, and `Owner.Companion` names without trailing semicolons. Prefer `Option<T>` and `std.NonMaxU32` over sentinels, keep `@derive(Copy)` at `<= 64 B`, and take read-only slice parameters (`[T]`, `[u8]`, `str`). Place `@budget(max_heap_allocs: 0)` only on `priv` test helpers and keep `*_tests.blood` free of `pub` declarations.
