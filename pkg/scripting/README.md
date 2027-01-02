# Sandboxed deterministic scripting, DSL compiler, capability-gated host ABI, and atomic hot-reload

`floki_scripting` is a Layer 4 zero-capability (`caps: []`) 100% Pure Blood library package providing deterministic gameplay and mod scripting built on `floki_core`, `floki_math`, `floki_graph`, `floki_game`, and `floki_narrative`. It uses zero host capabilities, zero FFI, and zero `std.Unsafe`.

## WASM-aligned deterministic stack VM and `.fmod` container

[vm/](vm/) implements the deterministic execution core across [`values.blood`](vm/values.blood), [`module.blood`](vm/module.blood), [`verify.blood`](vm/verify.blood), [`fmod.blood`](vm/fmod.blood), [`numeric.blood`](vm/numeric.blood), [`state.blood`](vm/state.blood), and [`exec.blood`](vm/exec.blood) (with colocated [`runtime_tests.blood`](vm/runtime_tests.blood)):

- **Canonical IEEE-754 values (`ValType`, `Val`):** `i32`, `i64`, `f32`, and `f64` values where every floating-point operation, constant, memory load, and global store normalizes NaN bit patterns to canonical IEEE-754 quiet NaN (`0x7fc0_0000` for `f32`, `0x7ff8_0000_0000_0000` for `f64`) and enforces WASM signed-zero `min`/`max` semantics for bit-exact cross-architecture parity.
- **Sandboxed paged linear memory (`LinearMemory`):** 64 KiB pages (`WASM_PAGE_BYTES = 65536`), bounded `initial_pages`/`max_pages` capped at `MAX_ABSOLUTE_MEMORY_PAGES`, explicit `grow(delta_pages)`, and overflow-safe bounds-checked little-endian loads and stores (`i8`, `u8`, `i16`, `u16`, `i32`, `i64`, `f32`, `f64`) returning `ScriptError.MemoryOutOfBounds` with zero host panics.
- **Static bytecode verifier (`validate_module`):** worklist abstract-interpretation CFG verifier validating memory limits, duplicate import/global/export names, immutable global guards, data segment bounds, every immediate index, and exact operand-stack type balance across every branch merge and return path prior to execution.
- **`.fmod` binary container (`encode_fmod`, `decode_fmod`):** `FMOD\x01` magic header, canonical little-endian section encoding, and a trailing 32-byte BLAKE3 integrity digest rejecting truncated, malformed, or 1-bit-tampered modules before running `validate_module`.
- **Fuel-metered VM and GGPO snapshots (`ScriptVm`, `VmBudget`, `VmSnapshot`):** iterative call-frame engine enforcing `max_fuel`, `max_call_depth`, `max_value_stack`, and `max_memory_pages` with clean `OutOfFuel`, `CallStackOverflow`, and `ArithmeticTrap` exits, plus BLAKE3-pinned `snapshot`/`restore` over globals, linear memory, PRNG seed, and telemetry stats.

The encoder and decoder share entry limits and a 4,096-byte limit on each name. Calls to functions declared later are checked against the complete signature table. A snapshot can only restore into the same module with the same effective memory maximum and at least the initial page count. Constants retain their original bit patterns across host writes and restores. Lifetime counters saturate at `u64.MAX` while each call still enforces its own fuel limit.

## Gameplay script DSL compiler

[compiler/](compiler/) implements a full lexer, depth-bounded recursive-descent parser, type checker, and bytecode emitter (`compile_source`, `compile_to_fmod`) across [`lexer.blood`](compiler/lexer.blood), [`ast.blood`](compiler/ast.blood), [`parser.blood`](compiler/parser.blood), [`builtins.blood`](compiler/builtins.blood), [`expr.blood`](compiler/expr.blood), and [`emit.blood`](compiler/emit.blood) (with colocated [`compile_tests.blood`](compiler/compile_tests.blood)):

- Declarations: `memory`, `global`, `const`, `import`, `fn`, and `export fn`.
- Statements and expressions: typed or inferred `let` bindings, local and global reassignment (`=`, `+=`, `-=`, `*=`), `if`/`else if`/`else`, `while`, `break`, `continue`, `return`, unary `-`/`!`, binary arithmetic, bitwise, comparison, short-circuit `&&`/`||`, direct and host function calls, conversions (`to_i32`, `to_i64`, `to_f32`, `to_f64`), math intrinsics (`abs`, `sqrt`, `min`, `max`, `select`), and linear memory intrinsics (`mem_load_i32`, `mem_store_i32`, `mem_load_i64`, `mem_store_i64`, `mem_load_f32`, `mem_store_f32`, `mem_load_f64`, `mem_store_f64`, `mem_load_u8`, `mem_store_u8`, `mem_size`, `mem_grow`).
- Produces validated `ScriptModule` values (verified by `validate_module`) with exact 1-based line and column `CompileError` diagnostics on malformed or ill-typed user mod source, adhering strictly to Blood `0.0.30` source conventions (`leading-dot`, `bare-match-variant`, `callable-type`).

Expression trees are limited to 64 levels, including left-associated arithmetic. Names stored in a module can occupy at most 4,096 bytes. A module permits 1,024 imports and up to 4,096 globals, signatures, functions and exports each. A function can have up to 64 parameters and 4,096 local slots including parameters. The compiler points to the first excess declaration. It reports a body over 65,536 instructions at its function name. Statements after an unconditional exit still receive type checks. Their bytecode and pending loop jumps are discarded together.

## Capability-gated host sandbox and atomic hot-reload

Both `ModSlot.load` and `call_export_transactional` check declared host signatures. Before publishing events or story changes, a transaction checks its commands together with those already queued in [the world](../graph/world_ecs/world.blood). It composes proposed transforms through the final hierarchy, including descendants whose local coordinates did not change. A conflicting target or an out-of-range world position rejects the transaction and preserves the earlier queue, VM state and story. The audit log retains the attempted calls. Flush the queue against the same world before applying unrelated changes.

[host_abi.blood](host_abi.blood) bridges sandboxed scripts to engine world state with zero ambient authority:

- **Capability bitmask (`ScriptHostCaps`):** explicit opt-in permissions (`CAP_NONE`, `CAP_READ_ENTITY`, `CAP_MOVE_ENTITY`, `CAP_EMIT_GAME_EVENT`, `CAP_NARRATIVE_READ`, `CAP_NARRATIVE_WRITE`, `CAP_SPAWN_DECAL_EVENT`, `CAP_RNG`) with zero filesystem, network, process, or raw pointer surface. Every host import checks its capability bit first and fails deterministically with `ScriptError.CapabilityDenied { cap }` without mutating world state.
- **Transactional world integration (`ScriptWorldContext`, `ScriptHostBridge`):** reads `floki_graph.WorldEcs` entity positions and `floki_game.AreaTracker` trigger volumes, queues deferred transform/despawn updates into `floki_graph.WorldCommandBuffer`, emits typed `ScriptGameEvent` values (including decal spawn events), and reads/writes `floki_narrative.StoryDirector` variables under fuel and capability caps, with atomic rollback on trap via `call_export_transactional`.
- **Atomic hot-reload (`ModContract`, `ModSlot`, `hot_reload_mod`):** validates replacement `.fmod` digests, bytecode, export/import ABI signatures, and capability policies on staged instances, migrates matching-name/matching-type globals and live linear memory, and rolls back atomically on any failure with zero corruption of live running mod state.

## Verification

Run the scripting verification suite after syncing the workspace with `blood --frozen check`:

```sh
blood --frozen --read-only-store lint pkg/scripting --json
blood --frozen --read-only-store test --release --engine native pkg/scripting
```
