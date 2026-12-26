# Vulkan ray-query backend

The Windows x64 driver loads the system Vulkan loader by absolute path. It requires a discrete Vulkan 1.4 device, push descriptors, acceleration structures, inline ray queries, buffer device addresses, deferred host operations and memory budget reporting. It has no CPU rendering path. The validated SPIR-V module is embedded in the DLL at build time.

## Build and verify

Run from the repository root in PowerShell. The build reads the local `~/.local/tools/floki-vk/TOOLCHAIN.json` or the file named by `FLOKI_VK_TOOLCHAIN`. It expects `slangc`, `dxc`, `dxv`, `clang` and `vulkanInclude` paths. Use a C23 compiler supporting `#embed` and the Windows SDK.

```powershell
$env:HEAVY_QUICK = "1"
& "$HOME\.agents\bin\heavy.cmd" bun run pkg/gpu/vulkan/compile_slang.ts --dll --full --bridge
$env:FLOKI_VK_DLL = (Resolve-Path pkg/gpu/vulkan/generated/floki_vk_rt.dll).Path
```

- With no flags, build `generated/floki_npr.spv` and `generated/floki_npr.hlsl`. Check the five scalar layouts against Blood, both Slang reflections and C offsets. Validate the SPIR-V instructions, compile the emitted HLSL using DXC `cs_6_6` and validate the resulting DXIL with DXV. Verify member offsets and array strides in both compiled targets.
- `--dll` retains `generated/floki_vk_rt.dll`. Rebuild it after shader changes. Use `FLOKI_VK_DLL` or put the DLL beside the calling executable.
- `--test` builds an isolated DLL and C23 client, then runs the live hardware tests. `--full` also tests 3870 by 2700 and 1080 by 1920. `--bridge` adds a byte-for-byte comparison through the Windows `floki_gpu_*` host using backend 2. Tests fail on Vulkan validation errors when a validation layer is active.
- Intermediate objects, DXIL, reflection logs, import libraries and the test executable are removed after the build. Generated files are local and ignored by Git.

## Contract

`floki_vk_rt.h` declares the C ABI. `floki_vk_abi.h` is shared with the single Slang source. `pkg/core/ffi.blood` and `pkg/gpu/gpu.blood` own the scalar layouts. The original submit call supplies a neutral camera and unit geometry. Use `floki_vk_submit_scene` for one authored practical or `floki_vk_submit_lit` for up to eight lights. An empty light slice uses the scene lamp. All three copy the input before returning.

Use one owner per handle and serialize its calls. Separate handles may run independently. A new submit waits for the previous command buffer before reusing storage. Finish waits for the queue. Readback also waits and copies tightly packed top-left RGBA8. The caller must provide at least `4 * width * height` bytes. Check every submission status before reading its frame. Maximum dimensions are 8192 per axis, subject to device limits and available memory. Each frame accepts up to 32768 instances.

The four reusable triangle BLAS meshes are a box, cylinder, sphere and capsule. Other mesh IDs use the corresponding base shape with a local full extent, quaternion and uniform scale. Cloth, planes and decals use thin boxes. The view projection is row-major with depth in [0, 1]. The camera looks along negative Z. Velocity and pan are screen pixels per frame.

Bits 8 through 31 of `InstanceRecord.flags` hold the ink group. Group zero keeps separate contours. Two different instances in the same nonzero group keep 18 percent of the measured crease when their relative depth gap is below 3.5 percent. Larger gaps, silhouettes against the background and creases within one instance retain their original treatment.

Set `FLAG_GLASS` (4) for a transparent tint. The closest glass in front of the primary hit blends its linear RGB over that surface or the sky, once per pixel, before quantization. The underlying depth, normal, ID, motion and outline remain intact. Pair it with `FLAG_NO_SHADOW` (2) to exclude the pane from shadow and AO rays. Glass is a single tint layer. Other translucent meshes use seeded coverage.

A practical light's radius is its half-power distance in metres. Attenuation is `1 / (1 + pow(distance / radius, max(0.1, falloff)))` before cel quantization. For a falloff exponent of two the light retains 20 percent power at twice its radius. Shadow rays still terminate at the light.

The first compute pass resolves nearest hits, material pigment, local AO and finite shadow rays. Moving surfaces deposit ink into the temporary output buffer using an integer maximum ordered by depth, opacity and instance. The second pass reads the completed depth and normal buffer, rejects trails behind foreground surfaces and resolves ink, defocus and velocity into RGBA. `floki_vk_center` reports the centre pixel from the first pass. The blocked count refers to the first light, in sixths. A point light reports either zero or six. AO counts four hemisphere queries.

`floki_vk_info` reports the primary local heap budget, estimated process usage, per-handle allocations and a five percent reserve. Allocation checks apply independently to the target heap. The byte counts exclude no-longer-live build scratch. The live test compares two freshly created contexts on the same GPU and driver. No cross-vendor or cross-compiler bit identity is assumed.
