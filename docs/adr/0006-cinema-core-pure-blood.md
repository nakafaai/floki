# 0006. Cinema Core 2.0 under 100% Pure Blood

Status: Accepted for implementation (2026-12-31).

## Context

General film production systems currently lead in five film-specific areas: full OpenPBR shading, production path tracing, production-grade denoising, color management, and a native preview plus project timeline experience. Floki has a strong base in 240 Hz coupled simulation, 48 kHz audio, GPU compute, visibility, volume rendering, imaging, and an editorial core, but it is not yet equal in those film-specific areas. The owner requires Floki to become significantly better while remaining 100% Pure Blood. Third-party native libraries are not allowed. Only Blood and operating-system system frameworks through checked FFI remain available.

## Decision

1. **No third-party native libraries.** External denoising and color-management libraries are replaced by pure Blood packages. `floki_color` provides a strict subset parser for color-pipeline configuration plus built-in AgX, ACES, film stocks, view transforms, gamut conversion, LUT baking, and multilayer EXR AOV output. Unsupported configuration features fail with explicit typed errors. `floki_denoise` provides deterministic AOV-guided temporal and spatial denoising on CPU and GPU. Both packages are `caps: []`.
2. **Full material and light transport.** Extend `pkg/render` beyond its current OpenPBR subset: solid refraction, rough dielectric transmission, energy-conserving multiple-scattering microfacet compensation, skin and thin-sheet subsurface scattering, spectral dispersion, and generalized hair. The existing CPU camera transport remains the independent reference. The GPU path tracer provides one integrator over DXR 1.1, Metal ray tracing, and Vulkan ray query with shared scene data and AOVs.
3. **GPU film capture becomes generic.** Move generic film camera, shutter strata, film development, and receipt logic out of showcase and study code into reusable modules. `showcase` and `study` then call those modules and keep identical output bytes.
4. **Color is a first-class stage.** `floki_color` works in scene-linear AP1, verifies LUT and view transforms against pinned charts, and writes multilayer EXR AOVs. No external color-configuration parser or AgX transform may hide inside a separate host.
5. **Denoising stays deterministic.** `floki_denoise` uses AOV guides, motion vectors, and history keys built from film frame, cut, view, epoch, light digest, and shutter stratum. The same inputs and seed produce identical output. Denoise can be disabled for ground-truth comparison.
6. **NLE and director experience are part of the engine.** `pkg/cinema`'s existing edit timeline becomes a host-accessible `floki edit` command and a Companion timeline and preview surface. A native director window can use official Blood `pkg/ui` packages after they are proven and pinned; until then, Companion is the Pure Blood web path. Non-programmer director mode provides scrub, parameter sliders, storyboard, shot browser, take manager, and render queue, while code-first authoring stays available.
7. **Metal parity is verified, not cosmetic.** Add Metal ray tracing through the existing checked Objective-C selector FFI pattern in `pkg/gpu`, with generated Metal source compiled at runtime and no committed native files. Metal and DXR outputs are compared against the CPU reference and each other under fixed seeds and scenes. Optional Metal intersection functions are a later optimization; portable curve and hair intersection must work on all backends first.
8. **Success is measured without stars.** Five benchmark scenes gate the program: coated glass and dispersion, skin and wax SSS, macro hair, simulation and volume, and an editorial round trip. Metrics include error against high-sample CPU reference, noise and temporal variance at fixed sample count, frame time and memory, deterministic digest equality, cross-backend parity, setup steps to first film, and iteration latency from parameter edit to refreshed frame.

## Consequences

- Three library packages are added over time: `pkg/film`, `pkg/color`, and `pkg/denoise`, each `caps: []`, each requiring workspace, DAG, source-audit, guide, and test updates in the same PR.
- Existing OpenPBR materials and tests keep their current defaults. New fields and lobes are additive and calibrated; removing or changing existing behavior requires a separate reviewed decision.
- Denoising, color, and path tracing must not reduce Nenek Sukahati's canonical outputs by a single bit. The art and web parity gates stay separate from the new film benchmark.
- The Pure Blood boundary makes color-pipeline compatibility a deliberate subset rather than a drop-in replacement. Any unsupported transform is a documented failure, never a silent approximation.

## Implementation order

1. C0: benchmark scenes, reference harness, and accepted ADRs.
2. C1: CPU reference for full OpenPBR, SSS, dispersion, hair; `floki_color` and `floki_denoise` CPU contracts.
3. C2: DXR GPU path tracer, AOVs, shader audit, device proof on the RTX adapter.
4. C3: Metal ray tracing and VideoToolbox parity, then Vulkan ray query.
5. C4: `floki edit`, Companion timeline and preview, director mode.
6. C5: long-form deliverables, hero film, and public head-to-head benchmarks.
