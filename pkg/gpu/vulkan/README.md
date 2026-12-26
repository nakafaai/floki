# Vulkan ray queries on Windows

Floki's Vulkan backend renders the current stylized scene with inline ray queries. A Windows x64 DLL owns the device, acceleration structures and readback. The [Slang kernel](floki_npr.slang) runs as SPIR-V. The build also validates a DXIL translation offline. The Windows D3D12 backend still has a [separate shader](../win/floki_shaders.hlsl).

## Requirements

- A Vulkan 1.4 loader and a discrete device with push descriptors, buffer device addresses, acceleration structures, deferred host operations, ray queries and memory budget reporting. See the [device checks](vk_device.h).
- [Bun](https://bun.com/docs/installation), Slang, DXC, DXV, Vulkan headers, the Windows SDK and a C23 compiler with `#embed` support.
- A local JSON file with string fields `slangc`, `dxc`, `dxv`, `clang` and `vulkanInclude`. Use absolute executable paths for the first four fields and the include directory containing `vulkan/` for the last. Keep this file outside the repository.

## Build from the repository root

Set `FLOKI_VK_TOOLCHAIN` to the absolute path of that JSON file. In PowerShell, run the following commands.

```powershell
bun run pkg/gpu/vulkan/compile_slang.ts --dll
$env:FLOKI_VK_DLL = (Resolve-Path pkg/gpu/vulkan/generated/floki_vk_rt.dll).Path
.\floki.exe render examples/room.json opening.png --backend vulkan
```

The [build tool](compile_slang.ts) still uses TypeScript during the Blood migration. The DLL embeds its shader. Rebuild it after source changes. The loader also accepts the DLL next to the executable.

| Invocation | Scope |
| --- | --- |
| No flags | Generate SPIR-V and HLSL, inspect ray-query instructions, compare scalar layouts, compile the HLSL with DXC and run DXV. |
| `--dll` | Retain the native library in the ignored `generated/` directory. |
| `--test` | Run the [hardware harness](vk_rt_selftest.c) on a compatible device. |
| `--full` | Include both full-resolution output profiles in the hardware run. |
| `--bridge` | Run hardware checks through the Windows host bridge and compare output bytes. |

Offline compilation alone cannot establish that a device selected the kernel or produced a correct image.

## Device boundary

The [C entry points](floki_vk_rt.h) consume [version 1](../../core/ffi.blood) frame records. Keep one owner per handle. Check each submit result. Finish waits for the outstanding frame. Readback also waits and copies tightly packed RGBA8 rows from the top left. Reserve at least `4 * width * height` bytes using checked arithmetic.

The [submit path](floki_vk_rt.c) caps each dimension at 8192 and each frame at 32,768 instances. The [geometry adapter](vk_geometry.h) maps supported mesh IDs to reusable shapes and accepts at most eight lights. Device limits and available memory may reduce those budgets. These are constraints of this backend. General mesh import, a shared Blood shader compiler and multi-backend path tracing remain development goals.

See the [CLI guide](../../cli/README.md) for view selection and the [project overview](../../../README.md) for the architecture.
