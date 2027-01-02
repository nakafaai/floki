# Floki deformable

`floki_deformable` is the canonical 100% Pure Blood library package for Floki's high-density deformable simulation suite: dual-mode cloth (0-ULP realtime XPBD + cinema-grade Barrier-IPC anti-interpenetration cloth with physical edge tearing), tetrahedral volume-preserving Stable Neo-Hookean muscle and flesh soft bodies, and quaternion-framed Cosserat elastic rod hair and fur.

It declares zero host capabilities (`caps: []`), zero FFI imports, and zero `std.Unsafe`, building directly on `abi`, `floki_core`, `floki_math`, `floki_sim_core` (IPC barrier, swept-CCD broadphase, and two-way momentum coupling ledger), and `floki_cloth_xpbd` (0-ULP fast mode) with zero solver duplication.

For real-time cloth, `ClothMode.FastXpbd0Ulp` calls the shared XPBD solver. Use `ClothMode.HeroBarrierIpc` when a shot needs barrier contact. The [cloth tests](ipc_cloth_tests.blood) show how adjacent seams share vertices and loads.

## Embed a closed surface

Start with an outward-facing [triangle surface](cell/surface.blood). Each shell must close around every vertex. The volume calculation checks indices and orientation before summing signed volumes around a local origin. [Cover the mesh](cell/lattice.blood) with cubic cells and select one to eight samples per axis. The limit of 128 cells on each axis and two million cells in total includes padding.

The [embedding](cell/embedding.blood) assigns a separate node to each connected solid at a shared corner. It examines the eight adjacent cells and stores only the participating components. Five tetrahedra fill each occupied cell. The sampled volume fraction scales their rest volumes and the mass distributed to the corners.

Call `FiniteCellGpuMesh.validate` before using a supplied mesh. The [layout checks](cell/layout.blood) verify all 24 arrays, including their zero padding, then reconstruct the skin with both sets of weights. The [embedding tests](cell/embedding_tests.blood) include a sphere with shared poles, a 200 mm cube and two disconnected solids that touch the same grid edge.

The [generalized winding number](https://users.cs.utah.edu/~ladislav/jacobson13robust/jacobson13robust.pdf) classifies each subcell midpoint. This is a low-order [embedded-domain approximation](https://www.sciencedirect.com/science/article/abs/pii/S0045782508001163). A cell with `s` samples per axis has a fraction of `hits / s³`. Features smaller than that sampling interval can disappear. The half-cell test integrates a box of 187.5 cm³ at 1,000 kg/m³ within 10 micrograms of 0.1875 kg and checks affine shear energy to relative error below 0.000001.

## Bound an overlapping volume solve

[Divide a mesh into patches](schwarz/partition.blood) before allocating its dense rest system. Each of at most 16 patches owns up to 16 vertices. Its remaining slots hold neighbours, for a total of 32 nodes per patch. A smaller requested width also reduces the number of vertices a patch can own. A vertex has one owner even when it participates in several solves.

Each vertex contributes three scalar equations. At the maximum supported size, the 768 by 768 matrix stores 589,824 double-precision coefficients, or 4,718,592 bytes. This figure covers the dense matrix alone. The constructor rejects out-of-range dimensions before multiplying them. [Boundary tests](schwarz/partition_tests.blood) exercise the largest admitted allocation and the first rejected size. An independent [64-vertex control](schwarz/reference_tests.blood) compares residuals of the two-level and diagonal preconditioners.

[Assemble both levels](schwarz/assembly.blood) from the symmetric rest operator. Each core needs three non-collinear positions to represent its three translations and three rotations. The coarse matrix is the projection onto those modes. Both levels are uploaded as lower triangles with [checked membership](schwarz/packing.blood). The [binary upload](schwarz/serialization.blood) starts with node, patch and mode counts, followed by 13 word offsets for the 12 arrays and their exclusive end. The [projection tests](schwarz/packing_tests.blood) compare strain energy in both coordinate systems and reject inconsistent membership, ownership and padding.

The additive operation is the sum of the lifted local solves and `B (Bᵀ A B)⁻¹ Bᵀ r` for residual `r`. Floki uses overlapping patches and a rigid coarse space. [Wu, Wang and Wang](https://wangzhendong619.github.io/papers/Wu-2022-AGM.pdf) use non-overlapping domains. Their timings do not transfer to this partition. Before serialization, each rounded local and coarse Cholesky pivot squared must exceed 32 binary32 epsilons times its original diagonal. A positive diagonal alone cannot guarantee this. The test rejects a singular and an indefinite block alongside two controls bracketing the margin.

## Check a volume press

[PressSolid.embed](press/rest.blood) uses the virtual nodes of a finite-cell mesh, its lumped mass and its embedded surface. It assembles the rest stiffness once. The lateral grip acts only at the two ends of the specimen. A zero grip leaves the ends free to slide.

Pass [PressSolid.upload](press/upload.blood) one pair of platen heights in metres for each 240 Hz tick. The two planes must remain more than twice the contact margin apart. A stroke can contain up to 1,920 ticks. The [upload tests](press/upload_tests.blood) check the vertex colors, incident corners, material density and response to shear and dilation.

The [serial reference](press/reference_tests.blood) compresses a 200 mm cube between two platens, optionally holds the top plane fixed, then releases it. It evaluates inertia, elastic strain and contact energy in double precision for each trial vertex. The [compression tests](press/compression_tests.blood) inspect each accepted sweep, compare the local derivative and curvature with finite differences, and measure volume, width and height independently. The reference runs only in tests.

The [vertex block update](https://graphics.cs.utah.edu/research/projects/vbd/) uses the [stable Neo-Hookean energy](https://research.pixar.com/docs/2022.SiggraphCourses.KE.pdf#page=86) with shifted volumetric stiffness `λ + μ`. At rest a simple shear of size `γ` costs `μ γ² / 2` per unit volume. The determinant is affine in a single corner, so its second derivative vanishes in that block. The logarithmic guard below the determinant threshold and the two platen barriers contribute separate derivatives. The rest operator excludes the moving barriers.

### Inspect the embedded stroke

The [resident program](press/program.blood) uses [eight-color vertex relaxation](press/relax.blood) followed by [a two-level correction](press/correction.blood). Each sweep minimizes one vertex block at a time within its contact and determinant barriers. Vertices of a color share no element. All nine systems use the residual at the end of the last sweep. The common step halves at most 24 times and must decrease the full potential by the Armijo margin of 0.0001 times the predicted decrease. A rejected correction leaves the relaxed state intact.

The [two device trials](../cli/press/device_tests.blood) use the same 200 mm cube with 125 nodes, 320 tetrahedra and eight skin vertices. At 240 Hz the top plane closes in 48 ticks, holds for four ticks and returns in 48 ticks. Each leg follows the cubic `3t² - 2t³` on the unit interval so the platen stops before reversing. Each tick allows 24 color sweeps.

| Trial | Platen motion | Contact band on each face | Observations |
| --- | --- | --- | --- |
| Specimen height | Bottom at −1 mm, top from 201 to 53 mm and back | 2 mm | 100 ticks, full compression at ticks 48 through 52 |
| Platen gap | Bottom at 0 mm, top from 200 to 50 mm and back | 1 mm | 101 ticks including the starting position, full compression at ticks 49 through 53 |

The first trial targets a **50 mm specimen height** at a **54 mm platen gap**. On [the original D3D12 run](https://github.com/nakafaai/floki/commit/11dac2dd76ee56bdf3a5cdf1cff9c8a66fd90c68), the height ranged from 50.765 to 50.789 mm at ticks 48 through 52. This measures the difference between the highest and lowest node elevations.

The second trial checks the [ADR 0004 platen command](../../docs/adr/0004-gpu-unified-physics.md#implementation-and-acceptance-order) independently. It uses a narrower activation band so the 50 mm gap can accommodate two positive contact clearances within the same 2 mm specimen height tolerance. The [input checks](../cli/press/fixture_tests.blood) compare each packed coordinate with its binary32 reference and reject even a one-bit change during the hold. The 50 mm command is stored in metres as binary32 `0.05`, equivalent to approximately 50.000000745 mm. Both trials check that each face is inside its contact band during full compression and that height plus both measured clearances equals the actual gap.

After the backend verifies the completion, [PressSolid.observe](press/observation.blood) multiplies each uploaded matrix by the measured solution in double precision. Each residual norm must be at most `0.00001 + 0.001 × ‖rhs‖₂`. The reader reconstructs the rigid lift and patch sum and checks both position and velocity integrated over one tick to 1 micrometre. Every determinant must be positive. During the hold, height error must stay below 2 mm, volume error below 5% and minimum determinant above 0.5. The middle layer must exceed 500 mm and 1.5 times the wider end. Both shoulders must exceed 1.25 times that end. Release requires more than 150 mm of height, more than 2.5 times the compressed height, less than 3% volume error and minimum determinant above 0.5.

These two trials have their own acceptance tests. The larger S01 through S59 results in the [device matrix](../../docs/benchmarks.md) use the separate tetrahedral dynamics recipe. The [960-tick sliding gallery](../cli/showcase_tile_press.blood) uses a narrower specimen and different boundary conditions.

The [CPU time step comparison](press/compression_tests.blood) repeats the 50 mm gap trial in 101, 202 and 404 steps. The initial open interval, both ramps and the hold keep their physical durations. At every original sample the commanded platen heights must agree exactly. Each run checks energy descent, positive determinants, compression, volume and rebound with at most 24 sweeps per step.

## Resolve thin moving obstacles

[Impact sheets](impact.blood) keep two material coordinates fixed and solve transverse displacement under tension. Test the triangle sweep across the entire step. Both endpoints can be clear even when the tool passed through the sheet. The [device kernels](impact_kernels.blood) read the preceding displacements, velocities and reactions and return one ordered record for every site.

## Exports

- **Cross-backend GPU ABI (`abi.blood`):** `@repr(C) @derive(Copy, Eq, abi.C, abi.Metal, abi.Hlsl)` records with exact 4-byte scalar layouts and little-endian codecs: `DeformableNode` (48 B), `TetElement` (64 B), `CosseratSegment` (64 B), `TearEvent` (48 B), and `DeformableDispatchParams` (48 B), alongside `c_header()`, `hlsl_header()`, and `metal_header()`.
- **Pure Blood GPU compute shaders (`shaders.blood`):** standalone C11 header (`DEFORMABLE_C_HEADER`), HLSL ABI header (`HLSL_DEFORMABLE_ABI_HEADER`), Direct3D 12 `cs_5_1`/`cs_6_0` compute kernels (`HLSL_TET_NEO_HOOKEAN_SRC`, `HLSL_COSSERAT_ROD_SRC`), and Metal 3 compute translation unit (`MSL_DEFORMABLE_SRC`).
- **Dual-mode cloth and physical tearing (`ipc_cloth.blood`):** `ClothMode` (`FastXpbd0Ulp` delegating directly to `floki_cloth_xpbd` with 0-ULP parity, and `HeroBarrierIpc`), anisotropic Baraff-Witkin stretch/shear + discrete dihedral bending, `floki_sim_core` logarithmic barrier + swept-CCD broadphase + continuous time-of-impact (`ccd_toi`) step clamping, independent `count_crossings` verifier, and mass/momentum-conserving edge tearing emitting `TearEvent` and `CouplingImpulse` records.
- **Tetrahedral soft bodies (`tet_soft.blood`):** 3D Stable Neo-Hookean FEM built directly on `floki_math.Mat3` (`Young's modulus` Pa, `Poisson's ratio`, density `kg/m^3`, deformation gradient `F`, `J = det(F)`, shifted Lame parameters `mu`/`lambda`) with implicit projected-Newton integration, strict inversion protection (`det(F) > 0`), volume preservation, and `floki_sim_core` barrier contact + two-way `CouplingImpulse` emission on `PhysicsChannel.SoftBody`.
- **Cosserat elastic rod hair and fur (`cosserat_hair.blood`):** unit-quaternion Cosserat rod segments with stretch/shear and Darboux bend/twist stiffness, kinematic moving root attachment, aerodynamic drag, wetness mass scaling, solid obstacle barrier contact, and two-way `CouplingImpulse` emission on `PhysicsChannel.Hair`.

## Check a cloth sweep

Call [`count_swept_crossings(start, end, triangles, obstacles)`](crossings.blood) with two arrays of positions in metres and the same topology at both ends. The sweep interpolates positions linearly. Each non-adjacent face pair and each face-solid pair counts once. `first_toi` gives the earliest contact as a fraction from zero through one, or `.None` for a clear sweep. Audit individual substeps before a tear changes the mesh.

[Time isolation](contact/events.blood) splits the cubic signed volume at derivative roots for moving vertex-face and edge-edge contacts. Sphere offsets produce equations of degree up to six. Finite-feature distance checks include tangencies, coplanar motion and collapsed edges. Calculations use binary64. The [solver](ipc_cloth.blood) rejects a blocked pin path before publishing the substep. The solver also audits the straight path from the previous sample to the converged one before a tear or impulse can be committed. A free face approaching a solid uses the [barrier and brake](cloth_energy.blood) at the closest point and records the reaction in the coupling ledger.

## Check cloth crossings at one instant

Pass finite positions in metres, indexed faces and solid obstacles to [`count_crossings`](crossings.blood). Each pair of faces without a shared vertex index counts at most once, even when two edges pierce the opposite face. Use `self_crossings` for this count. The minimum sampled vertex-to-face gap can stay positive during an edge piercing. For solid contact, the [closest point](contact/distance.blood) can lie at a vertex, on an edge or in the face. The signed clearance to a sphere is the distance from its centre to this point minus its radius. Collapsed faces use their remaining segments or point.

[`segment_triangle_intersects`](crossings.blood) includes edge, vertex and endpoint contact. It uses [adaptive orientation predicates](https://www.cs.cmu.edu/~quake/robust.html) from [Floki math](../math/geometry/predicates.blood). The two endpoint signs locate the segment relative to the face plane. Three more signs test the face edges, following the [orientation approach of Guigue and Devillers](https://doi.org/10.1080/10867651.2003.10487580). Only two zero plane signs require a 2D overlap test. A collinear target triangle or a nonfinite input returns false.

The segment and barycentric margins are dimensionless fractions of 10⁻⁹. When the geometric test misses, even if the segment crosses the plane outside the face, the proximity check can still count a gap below 1 nm. Both endpoints must lie within 1 nm of the plane and the doubled face area must be at least 10⁻¹² m². These conditions apply only to proximity.

The proximity check first rejects a gap of at least 1 nm between the original axis-aligned bounds. For closer boxes it measures point-to-face and edge-to-edge distances relative to the point in the segment box nearest the origin. It traverses each edge from the end nearer that local origin so a long edge can retain a small gap at its tip. These binary64 distances can still lose precision near the cutoff. The [CPU controls](crossings_tests.blood) cover two strict piercings with a determinant magnitude of 2⁻⁴¹ m³, grazing edges, distant vertices and disjoint pairs with overlapping bounds.

## Check curved fabric and strands

Build [bending hinges](bend/hinges.blood) from oriented triangle pairs with material coordinates. Flat hinges use a rest-altitude stencil with constant stiffness, following the [isometric bending model](https://cims.nyu.edu/gcl/papers/bergou2006qbm.pdf). At curved hinges the squared normal chord measures change from the rest fold. The exact gradient includes the change in the edge frame. [Sparse blocks](bend/stiffness.blood) and the matrix-free product use the exact flat Hessian and a positive semidefinite Gauss-Newton approximation for curved hinges. A collapsed face invalidates the evaluation.

[Winding queries](untangle/winding.blood) use signed solid angles near an oriented surface and area dipoles in the far field, following [Barill et al.](https://www.dgp.toronto.edu/projects/fast-winding-numbers/). A threshold of 0.5 assumes a closed, outward-oriented mesh. The device uses the magnitude of the exact winding for repair and checks the new side with a second sum.

[Volino and Magnenat-Thalmann](https://doi.org/10.1145/1141911.1142007) minimize the length of intersection contours. Floki uses that length as an independent diagnostic. Its [local relaxation](untangle/contours.blood) pulls segment midpoints toward a length-weighted centroid and separates the two incident faces along their normal difference. This force approximates the recovery direction. It does not evaluate the exact length gradient or handle coplanar overlap.

[Strand packing](hair/layout.blood) sorts by decreasing segment count with input order breaking ties. Supply root targets in original input order. The [binary64 reference](hair/reference.blood) projects stretch, shear, bend and twist, clamps against skin planes and applies Coulomb impulses to neighboring lanes. That adjacency models a bundle with known neighbors.

The [flat stiffness product](bend/kernels.blood) subtracts the first corner's probe vector before applying the inverse altitudes. This cancels a shared translation before rounding the weighted terms. For rotation increments up to one radian the [strand kernel](hair/kernels.blood) evaluates the cosine and normalized sine of the half angle through eighth order. Small corrections then remain proportional to the rotation vector without dividing by its length.

The [strand time step tests](../cli/fabric/refinement_tests.blood) use one, two and four substeps per 240 Hz tick. A single clamped segment with no drag or damping isolates transverse shear. Each of the 12 projections per substep scales the tip displacement by `1 / (1 + k Δt² / (m L²))` for tip mass m, length L and shear stiffness k. The test compares the tip at 3/240 s with the small-step limit of that scheme. A separate driven wet bundle checks root attachment, frame normalization and skin clearance at every tick. Run both with the [CPU time step checks](../cli/README.md#compare-cpu-time-steps).

### Upload a fabric solve

| Operation | Device inputs and result |
| --- | --- |
| [BendMesh.upload](bend/upload.blood) | Supply positions in m, a fixed probe and mobility in m/N. Each sweep evaluates gradients in N and a stiffness product before the position update. Zero mobility pins a vertex. Choose a stable step for the mesh. |
| [WindingMesh.upload](untangle/upload.blood) | The fixed surface uses preorder subtree escapes. An exact signed check determines whether to project through the closest point by the requested clearance in m. The device checks the new side and reports the fast estimate separately. A query on the surface fails. |
| [contour_upload](untangle/patch.blood) | Supply a local patch of at most 64 disjoint face pairs. Each sweep intersects them, links transverse cuts by metric distance, distributes the length-weighted shrink and separation forces and clamps each displacement. Check the remaining crossing length independently. |
| [WarpLaneHair.upload](hair/upload.blood) | Supply a fresh bundle, one root target per strand and a drive. Each 240 Hz tick predicts drag and gravity, performs 12 projection passes with rest Darboux strain, integrates material frames and applies adjacent-lane friction. Root targets stay fixed after the first tick. One skin plane is optional. The existing [offline rod solver](cosserat_hair.blood) also integrates obstacle barriers at two Gauss points per segment and keeps the nodal landing brake. Those samples can detect contact between clear endpoints. They do not certify every continuous segment or implement arbitrary obstacle contact on the device. The rotational shear correction uses the multiplier crossed with the director, so a free frame rotates toward a displaced tip. |

These are separate procedural operations. A bend relaxation sweep has no inertia or gravity. Point projection assumes a closed collider. Local contour relaxation cannot certify a global crossing-free sheet. The [rod implementation](hair/kernels.blood) uses [position and orientation based Cosserat rods](https://animation.rwth-aachen.de/media/papers/50/2016-SCA-Cosserat-Rods.pdf) with Floki's inverse inertia floor and finite compliance.


## Solve transverse cloth contact

A [layer grid](layer.blood) tracks normal motion on registered material charts. Fixed folds and opposing panels share a contact normal. The solve preserves sheet ordering and limits stretch on each link. It assumes correspondence in the tangent plane, so it cannot model arbitrary sliding. The [device kernels](layer_kernels.blood) advance one tick at a time and preserve the last completed state across batches.

## Physical seam tearing

Drape face normals in `mesh_wind` and blanket normal accumulation evaluate their triangle cross product in f32, matching the cloth GPU shaders and `ClothVec3.cross` bit for bit; do not route them through the f64-promoting `Vec3.cross` helper. The wind pressure speed uses the explicit left-associative f32 `cloth_dot_f32` helper for the same bit-exact CPU/GPU parity under Blood 0.0.30 instead of the f64-accumulating `Vec3.dot`.

[`IpcCloth.step_tick`](ipc_cloth.blood) solves at 240 Hz. Every substep interpolates pins from their positions at the start of the tick. The solver checks the prescribed segment before the Newton solve, including motion between clear endpoints. If continuous collision detection cannot certify the full pin path, the tick fails with `ipc_cloth.pin_path`. The solver computes swept bounds and contact margins in binary64, then rounds the bounds outward for the binary32 [sort-and-sweep pass](../sim_core/broadphase.blood). The crossing count at tick boundaries computes fresh bounds from the current vertices.

Each substep measures the separating force from both incident triangles **before** changing any edge. An edge breaks only when the mean outward force divided by its rest length strictly exceeds its strength in N/m. A crack advances from an exposed tip along the ordered seam strip. Both faces of an intact edge keep their shared vertices. A loaded run bounded by intact edges at both ends is tested again on the next substep.

Each failed edge emits at least one [`TearEvent`](abi.blood). Each appended vertex has one event and one pair of opposite [coupling impulses](../sim_core/coupling.blood). The solver validates the full fracture batch before changing connectivity or the caller's ledger.

At each tip the solver starts from the right face and follows the surviving hinges incident to that vertex. This keeps the connected faces together when the sheet bends across the seam plane.

Set `capture_substeps` to retain converged positions and velocities in `history` for the latest successful tick. A sample with a split also holds the positions and velocities immediately after opening. Capture is off by default. A failed tick restores vertex state, connectivity, event IDs and the incoming ledger, even after an earlier substep opened a seam. The [regression tests](ipc_cloth_tests.blood) cover a bent strip, crossing layers, ledger exhaustion and a retry from the original pin positions.

The [C43 CPU fixture](../cli/torture_tear.blood) pulls a 20 by 28 sheet by 35 mm across a 19/28 m span. The nominal strain is 5.16%. With a warp stiffness of 64 N/m, the two half-cell triangles predict 1.65 N/m at uniform extension. The paired strengths are 0.8 and 3.6 N/m. The [calibration tests](../cli/torture_tear_tests.blood) compare two substeps per tick with four on the same pin path through tick 125. Both resolutions open the weaker seam at tick 106. Check the 10% limit locally on both sides of the split. Nominal extension alone misses the transient peak. The [fracture checks](../cli/torture_tear_fracture.blood) verify connectivity and conservation. The [independent sweeps](../cli/torture_tear_sweeps.blood) retain the [verifier's 0.1 nm contact margin](../verify/torture_metrics.blood) for vertex-face and edge-edge motion.

### Open a panel along a seam

The [planar membrane](fracture_panel.blood) tracks strain and mass as each edge opens. Adjacent broken edges share a tip. The [history reader](fracture_panel_stream.blood) checks each transfer in order, including the first split, the crack front and the intact twin under the same load.

### Planar seam inputs

[`planar_seam_upload`](ipc_kernels_upload.blood) accepts the initial C43 sheet at either strength. It validates the complete rest mesh, material, contact parameters, masses and zero velocities before indexing any faces. It rejects a previous solve, a folded sheet or a mixed-strength seam. The four little-endian arrays contain 2,400 substep jobs, 560 rest nodes, 1,026 faces and 560 incident-face lists. Both jobs for a tick carry the same absolute grip target. Pinning ends at tick 436. The [packing tests](ipc_kernels_upload_tests.blood) check every drive sample and all incidences.

### Planar IPC solve

[`planar_seam_hlsl` and `planar_seam_metal`](ipc_kernels.blood) generate the same `floki_ipc_planar_seam` operation. Each dispatch advances one 1/480 s substep with one group of **128 × 1 × 1** threads. HLSL declares this size and Metal requires the host to supply it. Both kernels stride by 128 and reduce all 128 contributions. The admitted grid and clock use exactly 28 cells per metre and 480 substeps per second. The shader uses these integer scales for the strain, inertial term and velocity to avoid taking reciprocals of rounded single-precision intervals. Rebind only the job row, issue a storage barrier after each pass and retain both outputs across command batches. Use strict floating point and disable fast math. The two pin targets are the midpoint from the tick start and the drive endpoint. Both coordinates in the sheet plane remain free on all unpinned vertices.

| Buffer | HLSL | Metal | Bytes per element | Elements |
| --- | --- | --- | ---: | ---: |
| jobs | t0 | 0 | 64 | 2,400, one bound at a time |
| rest_nodes | t1 | 1 | 32 | 560 |
| faces | t2 | 2 | 16 | 1,026 |
| incidence | t3 | 3 | 32 | 560 |
| out_nodes | u0 | 4 | 32 | 588 per substep |
| out_trace | u1 | 5 | 4 | 1,280 per substep |

The group uses 28,368 bytes of shared storage. It predicts damped motion, gathers incident Baraff-Witkin gradients and minimizes inertia, elastic and logarithmic contact energies with up to 14 diagonally preconditioned iterations. Each search starts at 0.85 times the safe step and allows 18 Armijo trials. During contact, up to 32 conservative advances use the maximum endpoint speed on each side, including the neighbours along the lip. This accounts for a fast endpoint leaving contact while its neighbour is still inside the barrier. The shader computes energy differences from changes in strain to retain small signals in binary32.

A planar hinge has zero bending gradient and contributes its diagonal until detached. A fixed reduction tree and a bounded prefix over 28 endpoints avoid atomic accumulation. The prefix uses the full pre-edit load sample. A through-cut redirects right-side face indices, removes the seam hinges, halves each shared mass and gives both tips the same velocity and opposite 5 µm offsets. A partial cut fails.

**Contact domain.** Each intact patch is a rectangle in material coordinates. The shader requires the Frobenius norm of the displacement gradient on every triangle to be at most 0.2. Integrating along any straight segment bounds distances below by 0.8 times their rest values. This excludes inversions and keeps disjoint features on one patch at least 0.8 pitch divided by √2 apart. In the zero-gravity plane, all other forces, pins and contact normals also lie in that plane.

After fracture, each lip is a graph of x against z with slope bounded by 0.2 / 0.8. For each corresponding pair, let `b = Δx - 0.25 |Δz|`. Interpolation preserves the lower bound on b along the lip. The minimum distance between the two patches is at least `min(b) / sqrt(1 + 0.25²)` by the slope bound. Requiring b above 1.04 times the contact floor also protects the full linear sweep because the gradient norm and the absolute value are convex. A trial outside the bounds is halved. Exhaustion or an invalid starting state reports a fault.

The vertical displacement is limited to one eighth of a pitch. Opposite contact can therefore involve only faces touching the same seam row. Inside the barrier band the tangential mismatch is limited to 0.2 times the transverse gap. Under the gradient bound the nonvertical edges recede from the gap. The solver groups coincident vertex-face and edge-edge terms by row, projects onto neighbouring vertical edges and counts each opposed vertical pair once. The [native contact test](ipc_kernels_tests.blood) compares energy, force and curvature against the ungrouped CPU evaluation. This domain excludes folds, obstacles, mixed seam strengths and gliding contact. Device execution and timing require separate backend validation.

### Reading the two substeps

Create one [`PlanarSeamReader.new(cloth)`](ipc_kernels_replay.blood) from the unloaded sheet for each strength. Pass the concatenated node and trace histories (57,446,400 bytes) to `reader.read(raw, step)` in order from step 0 through 2,399. Call `reader.finish(raw)` on the same bytes to verify completeness and recover the maximum position, velocity and tension errors. A failed read invalidates the run. For a single diagnostic, `planar_seam_read(cloth, raw, step)` checks the entire prefix through that step. Repeating this diagnostic for every step would repeat the reference solve.

The [decoder](ipc_kernels_read.blood) returns one-based `tick` and `substep` values. Each node stores its displacement from rest after edits, velocity, mass, displacement before edits and index. The decoder restores world positions in the xz plane. `history.positions` and `history.velocities` precede fracture. Only the birth sample populates `opened` and `released`. Masses and right-side tip IDs describe the state carried into the next dispatch.

The trace holds the clock, fault, vertex and birth counts, accepted iterations, backtracks, squared gradient at the last search and peak barrier energy. It records all 27 tensions in N/m, with zero for detached edges. Each new endpoint contributes a 48-byte event and two opposite 64-byte impulses. Accumulate these records once. A failed dispatch, invalid geometry, corrupt padding, inconsistent feedback or unsupported fracture invalidates the run. The [decoder tests](ipc_kernels_read_tests.blood) use native fracture records and corrupt individual fields to verify rejection.

### Trajectory verification

After readback, the reader advances [`IpcCloth.step_tick`](ipc_cloth.blood) independently in binary64 from the same analytic drive. It compares every vertex before and after each split, the time of each topology change and the force on every intact seam. The reference supplies no device inputs or returned vertex values. Account for this CPU work under verification time.

| Phase | Maximum position error | Maximum velocity error | Maximum tension error |
| --- | ---: | ---: | ---: |
| Unloaded, ticks 1 through 99 | 0 | 0 | 0 |
| Intact or released | 0.3 µm | 0.12 mm/s | 0.000016 N/m |
| Detached with grips still held | 3 µm | 1.5 mm/s | 0 |

These are absolute limits for the C43 fixture. Position and velocity use Euclidean distance. The larger recoil limits apply only once the reference has separate lips. Detached edges always require zero tension. The [replay checks](ipc_kernels_replay_tests.blood) reject changes to the preceding feedback and enforce ordered reads. The final hashes bind the checked rows to the supplied bytes. Recomputing a hash after changing an interior vertex still leaves that vertex subject to the independent trajectory check.

## Drive a tetrahedral recovery trial

[`TetDynamics`](tet_kernels.blood) uses the Stable Neo-Hookean element law from [`tet_soft.blood`](tet_soft.blood), lumped mass, damped symplectic Euler, unilateral tool contact and equal and opposite normal impulses at matched material samples. This explicit integrator is separate from the projected Newton solver in `TetSoftBody.step_tick`. Contacts here are frictionless and require corresponding material samples.

[`TetBatch`](tet_kernels_pack.blood) packs the rest elements, node boundaries, ordered corner incidence and tick inputs for [`tet_solver_source`](tet_kernels_source.blood). Dispatch `floki_tet_force` per element, then `floki_tet_predict` and `floki_tet_resolve` per node with a barrier between stages. Copy each resolved state before reuse. Check the returned positions, velocities, impulses and clocks against the reference before accepting device output.

## Offline verification

Run the CPU torture suite without a GPU or host capabilities:

```sh
blood --frozen test pkg/deformable
```
