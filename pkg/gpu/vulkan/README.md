# Vulkan ray queries on Windows

Floki's Vulkan backend renders the current stylized scene with inline ray queries. A Windows x64 DLL owns the device, acceleration structures and readback. The [Slang kernel](floki_npr.slang) runs as SPIR-V. The build also validates a DXIL translation offline. The Windows D3D12 backend still has a [separate shader](../win/floki_shaders.hlsl).

## Offline build on Windows x64

Install Blood 0.0.25, Slang, DXC, DXV, Vulkan headers, the Windows SDK and a C23 compiler with `#embed` support. Keep the toolchain configuration outside Git. Set `FLOKI_VK_TOOLCHAIN` to a trusted JSON file with absolute paths for `slangc`, `dxc`, `dxv`, `clang` and `vulkanInclude`. The last path must point to the directory containing `vulkan/`.

From the repository root in PowerShell, build the CLI and pass its path to the standalone [Blood build program](../../../scripts/compile_slang.blood). Stop if any command fails.

```powershell
blood pkg fetch
blood --frozen build floki_cli.main --dev -o floki.exe
blood --frozen run scripts/compile_slang.blood --dev -- .\floki.exe --dll
```

The program runs the configured executables directly. A private staging directory holds compiler outputs until the [CLI audit](../../cli/README.md#prepare-and-audit-an-offline-compute-program), DXV and C layout checks succeed. The program writes each output atomically under `generated/`. The DLL embeds its shader. Rebuild the CLI and DLL together after source changes.

| Flags after the CLI path | Scope |
| --- | --- |
| No flags | Generate SPIR-V and HLSL, inspect ray queries and layouts, compile the HLSL with DXC and run DXV. |
| `--dll` | Also build and keep the native library. |
| `--test` | Run the [hardware harness](vk_rt_selftest.c) using a newly built library. |
| `--full` | Run the hardware checks with both full-resolution output profiles. |
| `--bridge` | Run hardware checks through the Windows host bridge and compare output bytes. |

The default and `--dll` builds are offline. Each of the last three flags selects device execution. Add `--dll` if you also want to retain the tested library.

## Render on a device

A hardware run requires a Vulkan 1.4 loader and a discrete device with push descriptors, buffer device addresses, acceleration structures, deferred host operations, ray queries and memory budget reporting. See the [device checks](vk_device.h). Set the DLL path explicitly or put the DLL next to the executable.

```powershell
$env:FLOKI_VK_DLL = (Resolve-Path pkg/gpu/vulkan/generated/floki_vk_rt.dll).Path
.\floki.exe render examples/room.json opening.png --backend vulkan
```

## Device boundary

The [C entry points](floki_vk_rt.h) consume [version 1](../../core/ffi.blood) frame records. Keep one owner per handle. Check each submit result. Finish waits for the outstanding frame. Readback also waits and copies tightly packed RGBA8 rows from the top left. Reserve at least `4 * width * height` bytes using checked arithmetic.

The [submit path](floki_vk_rt.c) caps each dimension at 8192 and each frame at 32,768 instances. The [geometry adapter](vk_geometry.h) maps supported mesh IDs to reusable shapes and accepts at most eight lights. Device limits and available memory may reduce those budgets. These are constraints of this backend. General mesh import, a shared Blood shader compiler and multi-backend path tracing remain development goals.

See the [CLI guide](../../cli/README.md) for view selection and the [project overview](../../../README.md) for the architecture.
