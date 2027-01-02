# Floki rigid

`floki_rigid` is the canonical 100% Pure Blood library package for Floki's large-scale rigid body dynamics, sleeping constraint islands, sequential-impulse and XPBD joint solver, bonded stress-tensor fracture, persistent debris chips, and exact 48 kHz Foley impact onset events.

It declares zero host capabilities (`caps: []`), zero FFI imports, and zero `std.Unsafe`, building directly on `abi`, `floki_core`, `floki_math`, and `floki_sim_core` (Swept-CCD broadphase, `SolverBudget`, and two-way Newton's 3rd Law `CouplingLedger`) with zero broadphase or coupling duplication.

## Exports

- **Cross-backend GPU ABI (`abi.blood`):** `@repr(C) @derive(Copy, Eq, abi.C, abi.Metal, abi.Hlsl)` records with exact 4-byte scalar layouts and little-endian codecs delegated to `floki_core` (`binary_le.blood`): `RigidBodyState` (64 B), `RigidShape` (64 B), `ContactConstraint` (64 B), `BondedLink` (64 B), `DebrisChip` (64 B), and `RigidDispatchParams` (48 B), plus `c_header()`, `hlsl_header()`, and `metal_header()`.
- **Pure Blood GPU compute shaders (`shaders/`):** standalone C11 and HLSL ABI headers (`shaders/headers.blood`), Direct3D 12 `cs_5_1`/`cs_6_0` compute kernels (`shaders/hlsl_integrate.blood`, `shaders/hlsl_contact.blood`), and Metal 3 compute translation unit (`shaders/metal.blood`).
- **Deterministic constraint islands and sleep/wake (`islands.blood`):** canonical Union-Find island partitioning across active contacts, joints, and intact bonds, O(active) island sleep/wake transitions with zero stack jitter, and deterministic greedy contact graph coloring for parallel GPU solves.
- **Rigid dynamics, narrowphase, joints, impact onset, and checkpoints (`solver/`):** row-major `floki_math.Mat3` world inertia and orientation helpers (`solver/inertia.blood`), collision shapes and materials (`solver/shapes.blood`), body runtime state and swept-CCD AABBs (`solver/body.blood`), analytic Sphere, Box, ConvexHull, and StaticPlane narrowphase with 3D SAT and Sutherland-Hodgman face clipping (`solver/sat_clip.blood`, `solver/narrowphase.blood`), Sequential-Impulse / projected Gauss-Seidel solver with split-impulse stabilization and isotropic Coulomb friction (`solver/pgs.blood`, `solver/step.blood`), joint primitives (`solver/joints.blood`), `RigidWorld` lifecycle and GPU ABI exports (`solver/types.blood`, `solver/world.blood`), and bit-exact BLAKE3-verified `RigidCheckpoint` codecs (`solver/checkpoint.blood`, `solver/checkpoint_decode.blood`).
- **Bonded stress-tensor fracture (`fracture.blood`):** pre-fractured bonded compounds connected by 6-DOF weld `FractureBond` links with material presets (`Concrete`, `Wood`, `Stone`, `Glass`), compressive/tensile/shear/torque yield criteria preserving structural equilibrium under gravity, momentum-conserving shard separation, and `FractureEvent` records.
- **Persistent deterministic debris chips (`debris.blood`):** stateless Philox-4x32-10 counter-based RNG spawning persistent 64-bit debris chip IDs with contiguous lineage spans, `SolverBudget`-bounded spawning, ballistic bounce integration, and `std.i64.MAX` lifetime upon settling.
- **Guided pile kernels (`pile_kernels/`):** 240 Hz frictionless guided pile fixtures, packing, CPU solve, and HLSL/Metal compute sources (`pile_kernels/scene.blood`, `pile_kernels/pack.blood`, `pile_kernels/solve.blood`, `pile_kernels/shader.blood`).

## Guided pile dynamics

`PileScene` models 0.25 m rigid cubes in frictionless guides at 240 Hz. The
guides lock rotation and out-of-plane motion. Use `RigidWorld` for free
six-degree-of-freedom bodies. Each step resolves unilateral face contacts
from the bottom up and transfers impulses in reverse order. A block on two
level faces splits its load between them. The solver retains both support
IDs when one carries the rounding remainder.

| Case | Fixture and measured response |
| --- | --- |
| R01 | A sliding foot leaves a 32-block tower unsupported. The upper course drops onto the floor. |
| R02 | Withdrawing a plate drops the keystone of an eight-course pyramid. Adjacent blocks take the load. |
| R03 | Sliding gates open under 256 vertical hopper channels of 16 bodies each. Stepped throats give different fall distances. |
| R04 | Sixteen stacks repeat masses of 1, 2, 4 and 8 kg. The loose caps strike from 0.5 m above. |
| R05 | A tilted rack accelerates in the ramp frame and reaches its stops at 0.4 m/s. |
| R06 | Paired shutters withdraw under the 48 two-block sections of a bridge. The deck falls onto the catch bed. |
| R07 | Four stone cantilevers span two piers. Each falling striker loads a tip weld. When the trial shear exceeds 800 N the tip separates, retaining the incoming momentum. |
| R08 | A seeded fracture spray sets launch offsets for 128 guided impact shoes. Each hit wakes the contacted sleeping island. |

`PileScene.batch` returns the initial upload. The immutable input starts
with four little-endian words for case, bodies per guide group, body count
and drive release tick. Each body contributes eight more for z, kg, two
one-based support IDs local to the group, plate height, opening tick, shear
limit in newtons and x stop. Zero denotes an absent support or stop.

The resident state stores eight signed little-endian 32-bit words per body
in the same order. They hold tick, x, y, x velocity, y velocity, normal
impulse, flags and trial shear impulse. Divide positions by 23,040,000 for
metres, velocities by 96,000 for m/s and impulses by 96,000 for N s. Divide
the shear impulse by 400 for mean force in newtons over the tick. The flag
bits from low to high denote floor, first and second supports, intact and
broken links, sleeping, plate and end stop. Tick zero is the initial
configuration. Tick `t` ends at `t / 240` seconds.

### Resident pile dispatch

`pile_source(false)` emits HLSL for the `cs_6_6` recorder. `pile_source(true)` emits Metal.
Both use entry `floki_pile_step`. Call `scene.validate_batch(batch)` against
the original scene before upload. Bind the input as a read-only array of
32-bit words at `t0` or Metal buffer 3, and the state as a writable array
at `u0` or Metal buffer 6. Dispatch `batch.groups` groups of 64 threads
along x once per tick. Each lane owns its entire contact graph. Order
writes before the snapshot copy and the next dispatch. Keep the state
resident between steps. A missing lane leaves a stale clock.

The CPU and both generated kernels integrate the drives, resolve face
contacts, transmit the reactions, test shear and propagate wake along
the contacted chain. They take no host-solved tick data. Check each
snapshot with `scene.unpack` and compare against the approved CPU state
and geometry checks. The largest snapshot occupies 131,072 bytes. Stream
snapshots in tick order to bound host memory. The [resident plan](../gpu/solver/pile.blood)
can retain all 1,200 snapshots with `solver_pile(target, move input, budget, true)`. The [device tests](../cli/torture_dynamics_device_tests.blood)
compare each captured tower and lintel state with its independent reference.

## Convex rigid contact

[ContactScene](contact/scene.blood) packs oriented boxes in metres,
kilograms and seconds at 240 Hz. Piece order defines stable IDs. A zero
mass fixes a body. Positive [weld limits](contact/fracture.blood) join a
piece to its successor. Separate chains can contain up to 32 pieces each.
A missing link terminates a chain. A fixed piece cannot carry a link.

Pass 2 to 131,072 pieces, 1 to 131,072 candidate slots and 1 to 1,200
ticks. Choose 1 to 8 colors and 1 to 32 iterations with at most 64 total
color passes per tick. The [GPU recipe](../gpu/README.md#rigid-contact-data)
accepts only the unmodified pack and observes every tick. See the
[physical controls](../cli/README.md#rigid-contact-fixtures) for units and
the expected results at rest, on impact and on each side of yield.

The [device program](contact/program.blood) appends six entries to the
shared Morton broadphase. It predicts swept bounds, intersects the time
intervals on 15 box axes and uses [GJK and EPA](contact/convex.blood)
for the support envelope. Angular speed times the corner radius bounds
rotation within the tick. The envelope can produce early contacts. One
point represents each touching pair. The [impulse solver](contact/constraints.blood)
uses a normal accumulator and a Coulomb disk. One device lane assigns
colors in sorted pair order. Contact impulses run in parallel within
each color. A pair active on the preceding tick can persist inside the
10 µm broadphase margin. Its signed gap still limits the normal impulse.
Matching normals and anchors carry 90% of the previous normal impulse
into a separate sweep over all colors before relaxation. A saturated
color mask or unresolved simplex faults the run.

For each cut, the solver sums the force and moment needed to bring the
prefix to the whole chain's rigid velocity. The Euclidean norm of the
tension, compression, shear and moment divided by their individual limits
must exceed one to split. Forces are in N and moments in N m. All cuts use
the same intact motion. Each surviving component then advances with its
own linear and angular momentum. The first broken tick stays in the link
record. A link load is a tick average, with no fractional audio onset.
This path covers boxes and chain bonds. The guided piles above use their
own contact law and program.

The geometry follows [van den Bergen's treatment of convex support maps](https://graphics.stanford.edu/courses/cs468-01-fall/Papers/van-den-bergen.pdf).
[Catto's sequential impulses](https://box2d.org/files/ErinCatto_SequentialImpulses_GDC2006.pdf)
describe the accumulated impulse clamp. The weld criterion uses Floki's
[combined stress law](fracture.blood), with independently computed cut
loads in the [beam reference](reference/welds_tests.blood).
The [Box2D contact solver](https://github.com/erincatto/box2d/blob/main/src/contact_solver.c)
illustrates accumulated friction limits. The [Blast stress solver](https://docs.omniverse.nvidia.com/kit/docs/blast-sdk/latest/docs/api/extensions/ext_stress.html)
distinguishes directional bond loads on a graph. Here ordered chains
permit a direct prefix sum for each cut.

## Offline verification

The [contact references](reference/impulses_tests.blood) exercise stack
settling, angular momentum and sliding. The [bond tests](reference/thresholds_tests.blood)
check shear and tension on both sides of yield. These helpers exist only
in tests. They never supply state to a solver submission.

Run the CPU torture suite without a GPU or host capabilities:

```sh
blood --frozen test pkg/rigid
```
