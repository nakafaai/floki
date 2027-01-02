# ADR 0004. GPU-resident unified multiphysics

**Decision date** 30 December 2026

**Scope** Production simulation, physical effects, cinema and game playback

## Decision

The device owns the evolving state of a scene. Upload rest data, boundary conditions and authored controls once. Advance the state on the same adapter that consumes it. A driver may split work across command buffers, but no tick can depend on a state that the host reconstructed, patched or sent back from a readback. A missing capability, bad input, exhausted budget or failed submission ends the run with an error. Replaying a smaller fixture or switching to a host solver would change the experiment.

This extends [ADR 0002](0002-unified-game-cinema-companion.md). It sets the production contract. The [device matrix](../benchmarks.md) separately records which cases have passed. At [the decision revision](https://github.com/nakafaai/floki/tree/25bfc78295e96187e58df624df6c53125b48db1e), the matrix records C01, C43, I07 and O01 on both D3D12 and Metal. The [sliding press](../../pkg/cli/showcase/physics/press/tile.blood) uses a reduced host model photographed with DXR. That footage establishes the intended range of motion. A device solve requires its own measurements.

## Ownership and lifetime

| Owner | Contract |
| --- | --- |
| [Simulation core](../../pkg/sim_core/README.md) | Define units, typed layouts, contact identities, exchange order and budgets. No driver handles cross this boundary. |
| Domain packages | Own the material law, admissible inputs, rest topology, device program, independent reference and physical tolerances. |
| [GPU package](../../pkg/gpu/README.md#plan-and-verify-solver-dispatches) | Admit a closed recipe, check the program and bindings, allocate storage, order dispatches and retain resources until their last consumer retires. |
| [Host](../../pkg/cli/README.md#inspect-a-physics-benchmark) | Select the experiment, pack immutable inputs, request an explicit device and collect completion evidence. |
| [Verification](../../pkg/verify/torture/plan.blood) | Bind the fixture, independent controls, build, driver and program identities to the observed result. |
| [Render graph](../../pkg/graph/blas_refit.blood) | Consume the completed geometry generation. Rebuild on a topology change and refit only when the old structure still describes the primitives. |

Keep implementation and shader generation in Blood. Emit HLSL, MSL and the Vulkan input from reviewed modules. The [source inventory](../source-boundary.md) must report `only_blood_sources: true` and an empty `native_source_files` list. Keep the driver boundary in `pkg/gpu`. The host can assemble a recipe that uses several packages without creating dependency cycles between the device layer and the domain solvers.

### One simulation tick

1. Bind immutable input ranges and the previous committed state. Check adapter, generation, slot kind, stride, alignment, byte range and group counts before recording work. Include staging, scratch, history and readback allocations in the peak budget. Validate dimensions before multiplication.
2. Predict motion and build swept bounds. Sort spatial keys with a stable primitive identity to resolve ties. Deduplicate unordered pairs, reject capacity overflow and narrow the timestep conservatively before committing contact. A failed search cannot report separation.
3. Solve the participating domains. Use a fixed reduction order or a bounded exact accumulator for shared nodes. Insert a device dependency before consuming a producer's writes. A threadgroup barrier alone cannot order distinct groups. Keep dependent stages of a tick together at batch boundaries.
4. Commit both sides of each transfer, then publish the new state, topology version and event range together. A torn seam must invalidate collision adjacency and render connectivity in the same generation. Fence the last use of each range before recycling it.
5. The next step reads that generation directly. The renderer and sound consumer may lag behind the solver. Pin their generations or apply backpressure so a slow reader cannot observe overwritten data.

A device allocation can serve several roles over its lifetime. Give each range an explicit producer, consumer set, access mode and last fence. Keep constants separate from writable history. Seed mutable positions from the actual initial state. Poison unwritten observation ranges and reject a stale tick, partial output or wrong identity at the reader.

### Coupling, image and sound

Use the [coupling ledger](../../pkg/sim_core/coupling.blood) as the reference for a device exchange. Identify the two bodies, channel pair, tick, fraction and contact. Account for linear impulse and angular impulse about a common origin, including the moment arm. Reject a missing reaction even when unrelated contacts happen to cancel globally. Test each side with the other moving, with a fixed boundary and with exchange disabled. A shared buffer with no reciprocal response fails this check.

The [simulation clock](../../pkg/core/simulation_clock.blood) advances at 240 Hz. A 30 fps picture spans eight ticks and a 24 fps picture spans ten. Each tick spans 200 stereo sample pairs at 48 kHz. For tick `k` and a finite fraction `f` in `[0, 1)`, the [contact ABI](../../pkg/sim_core/abi.blood) places the onset at `200 * k + floor(200 * f)` with checked arithmetic. Emit one onset per exchange, including across command buffer boundaries. Keep recorded Foley and its provenance separate from the contact stream.

For a zero-copy claim, trace the allocation and offsets from the solver's write through acceleration structure build or refit and the rendered exposure. A graph plan, matching pixels or two arrays with equal digests cannot establish resource identity. The [Companion](0003-live-companion-viewport.md) observes the native producer's picture and tick.

## Implementation and acceptance order

| Stage | Required behavior | Discriminating checks |
| --- | --- | --- |
| 1. Device dispatch | Bind tetrahedra, vehicle, piles, dam and plume alongside sheet, seam, ocean and contact islands. | Exercise all seven catalog families. Separate E01 dam, E02 plume and E03 spray. Check all 1,200 ticks where the case requires a history. A final snapshot establishes only an endpoint. |
| 2. Solids | Integrate a stable hyperelastic energy with an implicit projected Newton solve, a coarse and local Schwarz preconditioner, vertex block relaxation, embedded finite cells and barrier contact. | Compare energy derivatives, residuals, determinant and volume. Drive the platen from 200 to 50 mm, hold, release and measure lateral bulge, rebound and inversions across S01 through S59. |
| 3. Fabric and hair | Traverse a stackless swept hierarchy. Bound conservative advancement, handle initial intersections, solve bending and tearing and group Cosserat rods by length. | Compare small pair sets against exhaustive queries. Test grazing, crossing, ties, winding, seam twins and rest curvature. Measure a 60,000-vertex drape and 100,000 strands. |
| 4. Rigid contact | Build a Morton hierarchy, resolve convex contact with GJK and EPA, color constraint graphs and propagate stress across bonded pieces. | Check resting stacks, momentum, contact order, sleep and fracture thresholds, then measure at least 100,000 bodies and 20,000 fragments. |
| 5. Continuum | Use sparse 8 × 8 × 8 bricks, APIC and FLIP transfers, multigrid pressure projection, MLS-MPM and three-dimensional combustion. | Check deposited mass, affine reproduction, sparse boundaries, divergence, pressure residual, transport, burn and vent budgets. Compare against resolved three-dimensional fixtures. |
| 6. Shared arena | Feed two-way impulses, render geometry and timed contact events from the same resident state. | Trace allocation identity, topology changes, reciprocal impulses and decoded picture and sound under delayed consumers. |

The targets are D3D12, Metal and Vulkan. Qualify each backend independently. The [catalog](../../pkg/verify/torture/plan.blood) has 160 cases across C, S, O, V, I, R and E. A sample from every family establishes breadth. Complete coverage requires a passing result for each case on each claimed device.

## Evidence

- Keep the CPU reference behind an explicit test or offline validation entry. An independent replay may reject device data. It cannot supply any missing device output. A failed receipt stays failed.
- Check every declared observation in order, including clocks, finite values, topology, event windows and domain invariants. Require a known valid control, a corrupted control and a strong-seam twin for a tear. Bound any differences with tolerances fixed before capture.
- Separate a compile, a dispatch, an endpoint, a trajectory, a coupled solve and a rendered scene in reports. Keep raw device intervals and host fences with their calibration brackets. Do not divide a batch duration into invented per-tick timestamps.
- For a performance comparison, pin the same input and quality settings, verify outputs, warm both paths and run repeated A, B, B, A sequences. Report preparation, transfers, solver, rendering and end-to-end times, peak memory, device, driver and load. Inspect native images through the contact and the next step. A faster kernel alone cannot establish a faster production run.

## Algorithm references

[Incremental Potential Contact](https://ipc-sim.github.io/), [multilevel additive Schwarz](https://wanghmin.github.io/publication/wu-2022-gbm/Wu-2022-GBM.pdf) and [vertex block descent](https://graphics.cs.utah.edu/research/projects/vbd/) address different parts of the nonlinear solve. A preconditioner changes the linear solve. It cannot determine whether a step crosses a contact barrier.

[Parallel hierarchy construction](https://research.nvidia.com/publication/2012-06_maximizing-parallelism-construction-bvhs-octrees-and-k-d-trees), [Cosserat rods](https://animation.rwth-aachen.de/media/papers/2016-SCA-Cosserat-Rods.pdf) and [MLS-MPM](https://yuanming.taichi.graphics/publication/2018-mlsmpm/) inform the spatial, strand and transfer designs. Each implementation must satisfy Floki's clocks, resource ownership and independent physical checks.
