# A local FLIP window and surface water

`floki_physics.FlipWindow` advances a bounded 3D liquid volume, film on moving mesh sites and airborne drops. `Fluid` continues to own the surrounding depth-integrated sheet. The CPU reference uses double precision, metres, seconds, cubic metres, pascals and water density of 1,000 kg/m³. Positive Y points up.

## Run one tick

Use these public calls inside a Blood test or function that propagates `floki_core.FlokiError`. The example transfers half of one column from the room and advances both owners to tick 1.

```blood
let zero = floki_math.vec3(0.0, 0.0, 0.0)
let grid = floki_physics.GridSpec { origin: zero, width: 2, height: 2, depth: 1, cell: 0.5 }
let spec = floki_physics.FlipSpec { grid, particle_limit: 8 }
let room = floki_physics.WorldSolver.new(grid, floki_core.Seed { state: 17 })?
let pool = floki_physics.FlipWindow.new(spec, room.tick)?
room.fluid.deposit(grid.center(0), 0.125, zero)?
let moved = pool.exchange(mut room.fluid, 0, .IntoWindow, 0.0625)?
assert moved.retained == 0.0 && room.fluid.volume() == 0.0625
let step = pool.advance(floki_math.vec3(0.0, -floki_physics.GRAVITY, 0.0))?
room.advance_to(step.tick, [])?
step.balance.verify()?
let saved = room.checkpoint()
let resumed = floki_physics.FlipWindow.restore(spec, saved.tick, pool.checkpoint())?
assert resumed.tick() == 1 && step.end_ns == 4166666
```

Each call to `advance` covers exactly 1/240 second of world time. For a fractional frame rate, use `rate.frame(index)?.ticks` with a `floki_core.RationalRate` and process every tick in the half-open interval. Supply **total** body acceleration, including gravity. `end_ns` uses the absolute tick boundary so rounding never accumulates. The caller owns transforms, timeline scheduling and coordination with the rest of the world.

### Admission and failure

- Call `spec.plan()` to inspect counts and backing storage before allocation. Each axis is limited to 128 cells. The sheet and sparse atlas have their own limits. `FlipWindow.new` and `restore` reject a plan above either budget.
- Choose one to eight particles per band cell, a band radius of one to eight cell widths and a hard particle limit. A full closed tank can have no surface particles. Draining it may expose a band that needs more particles. The edit then fails atomically.
- Host planning includes a candidate state, working faces, transport, pressure, remapping and staging. Device planning reserves two FP32 MAC arrays, eight scalar cell fields and 40 bytes per admitted particle including sort space. Supply other live device costs through `reserved_bytes`, including gas, film, uniforms, alignment and any allocator overhead. Set both budgets from the remaining capacity of the host and selected device.
- A 128³ window with eight particles per band cell, 4,194,304 particle slots and a 208 MiB reservation plans 480.375 MiB of device storage. Raising the slot count to 16,777,216 plans 960.375 MiB, above the default 768 MiB budget. These are storage calculations. They do not measure throughput or physical peak memory.
- A failed tick leaves the clock, fields, particles, film, ledger and ID allocator unchanged. Resolve the cause and retry the same tick. The solver never advances a partial tick or silently changes quality.

## Water ownership and boundaries

The authoritative volumes are liquid in `cells()`, attached water in `film()` and water in `drops()`. A marker samples existing liquid. Foam is a bounded tracer in that liquid. Neither adds to the volume.

Use `pour` and `drain` for external sources and sinks. Use `exchange` with `.IntoWindow` or `.IntoSheet` for an existing sheet. Column indices belong to the window and increase in X, then Z. The corresponding sheet column is located in world space. Cell size and horizontal centres must align. Fill from the lowest accessible cell above the highest obstruction and drain from the top. Only the accepted packet changes owners. `retained` gives the unfulfilled request. A sheet receives horizontal momentum and reports the discarded vertical impulse through `reaction`.

An initially empty window can instead call `seed` with a [sparse signed distance atlas](../pkg/physics/atlas/sdf.blood). Call `exchange_halos()` after each batch of edits. The atlas origin is sample zero. For exact cell-centre samples set it to `grid.center(0)` and use the liquid cell spacing. Sampling beyond the atlas or using stale halos rejects the whole edit. The positive half-band must span at least half the liquid cell width. At each cell centre, the initial volume fraction is `clamp(0.5 - distance / h, 0, 1)`. The seed counts as supplied water. Do not seed and also transfer the same water from a sheet.

`walls` samples another exchanged atlas. Negative samples are solid. It prescribes one velocity for those walls during the tick. Tank faces are sealed and stationary. A pose covering existing water or a drop is refused. The caller must move the water or resolve the contact before submitting that pose.

### Numerical path

1. Reconstruct the interface from cell fractions. Propagate signed, truncated distances along the six grid directions. This is a grid distance approximation. Wet cells inside the band carry deterministic subcell quadrature. Interior cells contribute centre samples.
2. Scatter volume-weighted velocities to staggered faces with trilinear weights. Retain the original velocities. Apply acceleration and wall-normal velocities before projection.
3. Cells at least half full have a pressure unknown. Other cells have atmospheric pressure. Solve the six-neighbour system with diagonally preconditioned conjugate gradients in stable cell order. Verify divergence on the corrected faces, including closed components. An incompatible boundary, residual above tolerance or exhausted iteration budget rejects the tick.
4. Gather the velocity difference onto each sample, then blend toward the projected velocity using `pic`. Zero selects FLIP and one selects PIC. Advect markers with the projected field and trace voxel crossings. Transport liquid, momentum and foam through the same bounded face packets. A receiver cannot forward newly arrived water in that substep.
5. Advance existing drops, exchange surface fluxes, emit new drops, reconstruct the band and reseed. Recentring preserves the cell velocity while retaining velocity differences between surviving markers.
6. Verify volume and momentum. The wall and pressure impulse comes from the weighted face changes. Film contact and drag contribute their own substrate impulses. The ledger records incident source momentum, outgoing momentum and body impulse separately.

The CFL controller considers particle and grid speeds, incoming and outgoing face flow, external acceleration, drop motion and the surface transport rate. It checks projected speeds before any mutation. A tighter interval repeats projection at the reduced duration. Inspect `FlipStep` for accepted substeps, retries, peak CFL, pressure iterations, peak pressure, pre-projection divergence, final residual, marker count and the balance. `cells()` exposes the velocity field and last projected pressure at grid locations. The signed distance describes the latest remap.

## Surface water

Bind one `FilmSite` per mesh dual cell in increasing nonzero ID order. Use world-space centres, unit normals, material velocity, area in m², adhesion and capacity in metres and drag in inverse seconds. Each `FilmLink` is an undirected pair of site **indices** with `a < b`. Sort pairs lexicographically and submit each once. Width is in metres and capillary diffusivity in m²/s. Use `pose_film` for the whole new pose before advancing.

- `wet` admits external rain and returns unaccepted water to the caller. `wick` debits the liquid voxel containing the site. Use it when the contact owner reports immersion.
- The film follows the moving tangent plane. Implicit drag opposes relative motion. Edge flow combines upwind transport and smoothing of thickness differences. A common receiver limit prevents several edges from spending the same capacity.
- A downward-facing site or downhill outlet sheds the volume above its adhesion thickness. A dry link still counts when identifying downstream neighbours. The emitted drop receives a stable ID and the site's water velocity. Its next flight interval uses constant acceleration and swept contact with the tank, obstacles or a reconstructed pool surface.
- Impact gives the receiver the drop's volume and momentum. Impact speed controls the foam fraction. A full receiver or exhausted drop pool aborts the tick. `FilmPatch.wetness()` reads the same volume used by the transfer. Material and sound consumers can read it alongside `film_flux`, `emitted` and `returned`.

## Replay

Save `checkpoint()` beside the sheet and other world state at the same tick. Restore with the expected specification and tick. The versioned little-endian record includes grid velocities and pressure, markers in order, mesh sites and links, film, drops, next ID and ledger. CRC32C checks transport integrity. The reader also checks counts, occupancy, marker ownership, mesh validity and balance. It rebuilds derived distances. Memory budgets may change, subject to admission. The `WorldSolver` payload does not embed this record. Keep the prior pair until both owners have advanced successfully. After restoring the room, pass its tick as the expected liquid tick. Reapply the external geometry and forces for subsequent ticks.

## Offline compute interface

`window.dispatch(acceleration, dt)` prepares one admissible interval without advancing the simulation. It returns little-endian FP32 uploads, a double-precision CPU reference rounded to FP32 and per-pass work counts. `FlipKernel.slang()` lowers the closed Blood stencil program. Use compute entry `flokiFlip`, set 0 and groups of 64 × 1 × 1. Submit `work(kernel).groups_x` by `groups_y` by 1. Skip zero work. For a zero-marker scatter, bind an unused marker-sized resource if the backend requires a nonempty binding.

| Slot | Buffer | Contents |
| --- | --- | --- |
| 0 | `params` (`uniforms`) | 64 bytes. Grid XYZ and cell count at 0, marker count, face count, samples per cell and Y offset at 16, acceleration times dt and dt at 32, PIC, cell size, Z offset and reserved zero at 48 |
| 1 | `cells` | float4 velocity XYZ and volume, with negative volume marking a solid |
| 2 | `ranges` | uint32 per cell. Bit 31 identifies a pressure unknown. Low bits are the one-based marker start or zero for a grid sample |
| 3 | `particles` (`markers`) | Two float4 values per marker. Grid-relative position and volume, then velocity and zero |
| 4 | `prior` | One FP32 pre-force velocity per face |
| 5 | `field` | One FP32 working velocity per face |
| 6 | `potential` (`correction`) | One FP32 scaled pressure per cell, equal to pressure times dt divided by density and cell size |
| 7 | `product` | One FP32 matrix product per cell |

Names in parentheses are the corresponding `FlipDispatch` fields. Face arrays concatenate X, Y and Z lattices. Each lattice has an extra sample along its normal and stores X fastest, followed by Z and Y. Insert storage barriers between passes. Compare the indicated readbacks with `batch.reference` using an FP32 tolerance.

| Pass | Slots | Work and readback |
| --- | --- | --- |
| `Scatter` | 0, 1, 2, 3, 4, 5 | One writer per face gathers nearby marker ranges or interior samples. Compare 4 with `before` and 5 with `forced` |
| `PressureProduct` | 0, 1, 2, 6, 7 | Apply the pressure operator per cell. Compare 7 with `product` |
| `Correct` | 0, 1, 5, 6 | Apply the uploaded pressure gradient in place. Compare 5 with `corrected` |
| `Gather` | 0, 3, 4, 5 | Update slot 3 in place. Compare with `gathered`. Its first XYZ now holds the displacement in metres for swept collision |

The physics package selects no GPU runtime. Its dispatch helper supplies the CPU pressure reference for isolated comparisons. The [Windows compute queue](direct-compute.md#flip) instead builds the right-hand side and solves the pressure system on the GPU, then checks corrected flux and gathers markers. Time-step selection, collision tracing, packet transport, surface film, reseeding and state commit remain outside that submission. Check numerical agreement on the intended adapter.
