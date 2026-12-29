# Working on Floki

Use Blood 0.0.26 with the standard library from the same release. The [workspace](workspace.blood) lists all workspace packages in strict topological dependency order. The [lock](package.lock) records the source revision and content digest of each external package.

## Check a change

1. Run `blood pkg fetch` from the repository root. Add official packages with `source: .Blood` and explicit capability grants. Use `blood pkg update` only for intentional dependency changes. Review the resulting lock and update the [source policy](pkg/cli/source_audit.blood) for each reviewed manifest or lock change.
2. Run focused tests while editing, for example `blood --frozen test pkg/core pkg/math`. For final verification run `blood --frozen check` first. Use `--frozen --read-only-store` on subsequent commands for that snapshot. Repeat the check after any source edit.
3. Build the [CLI](pkg/cli/README.md) and follow the [development checks](README.md#development). Inspect the full dependency map, the committed source inventory and the guide coverage of the proposed change. Keep the matching user guide current in the same pull request.
4. Set `BLOOD_NO_VERDICT_CACHE=1` for fresh test results. A full test run on Windows or macOS selects hardware tests. Use the CPU checks documented for each package on machines without a reserved device. Label device evidence with its actual backend.

For a guide change, check the linked example against its source and run it when its platform is available and authorized and check relative links, heading anchors and command options. Separate procedural Blood APIs, serialized world inputs, offline compiler evidence and device measurements. Keep regression images and their provenance in the test documentation.

## Keep contracts explicit

- Use verified field recordings, recorded Foley and original acoustic music for every demonstration film. Keep a `CREDITS.md` and SHA-256 pins for the input recordings and stems. Do not use synthesized audio in demonstrations. Check the final picture and listen to the decoded programme, including synchronization, loudness and clipping.
- Build Floki as an agent-first, 100% Pure Blood, 100% GPU-first unified game, cinema, and live companion engine (see [ADR 0002](docs/adr/0002-unified-game-cinema-companion.md)). Extend the modular DAG architecture cleanly whenever a real production requirement is missing instead of faking physics or taking shortcuts. Target public release readiness without artificial holds once every picture, decoded non-synth audio, hardware parity, and production proof passes.

- Keep data, simulation and rendering decisions in Blood. Prefer the standard library and pinned packages when their precision, units, validation and error semantics match. The [standalone Vulkan builder](scripts/compile_slang.blood) owns process execution. Update its Git blob pin in the source policy after reviewing changes. Keep host I/O at the edge.
- Preserve the public `floki_core` clocks, seed stream, record layouts and `floki_math` double-precision camera conventions. Test independent expected values at cuts, overflow boundaries and projection edges.
- Maintain `only_blood_sources: true` with zero native or shader source files (`legacy_files: []`). Review every change to package manifests, `workspace.blood`, `package.lock`, `blood-lint.json`, or `scripts/compile_slang.blood` against the [source boundary inventory](docs/source-boundary.md). Keep generated binaries, toolchain paths, credentials and machine-specific settings outside Git. Run device checks only with explicit access.
