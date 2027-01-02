# Vulkan ray queries on Windows

Floki's Vulkan 1.4 backend runs 100% in Pure Blood (`vk_probe.VkFrameRenderer`, `vk_probe.VkChain`, and `vk_probe.query`). The historical C Vulkan RT DLL, C headers, C selftest harness and committed `.slang` file (`floki_vk_rt.{c,h}`, `floki_vk_abi.h`, `vk_device.h`, `vk_geometry.h`, `vk_rt_selftest.c` and `floki_npr.slang`) were retired after completing 41/41 hardware parity on Windows x64.

## Build the Pure Blood Vulkan frame shader offline

Emit the self-contained ABI 1 Slang shader plan from Pure Blood and compile it to SPIR-V with Slang outside the repository:

```powershell
blood pkg fetch
blood --frozen check
blood --frozen --read-only-store build floki_cli.main --dev -o floki.exe
$plan = .\floki.exe shader-plan vk-frame spirv | ConvertFrom-Json
Set-Content -LiteralPath "$SHADER_DIR/$($plan.input)" -Value $plan.source -Encoding utf8NoBOM -NoNewline
Push-Location $SHADER_DIR
slangc @($plan.arguments)
Pop-Location
.\floki.exe shader-audit vk-frame spirv $SHADER_DIR
```

The standalone [Blood build program](../../../scripts/compile_slang.blood) remains available as an offline toolchain helper for Slang/DXC/DXV validation.

## Render on a device

A hardware run requires a Vulkan 1.4 loader (`vulkan-1.dll`) and a discrete device with push descriptors, buffer device addresses, acceleration structures, deferred host operations, ray queries and memory budget reporting.

Point `FLOKI_VK_SHADER_DIR` to the audited SPIR-V shader directory before running `floki render --backend vulkan`, or invoke `floki vk-frame render` / `floki vk-frame stream` directly with `--enable-hardware INDEX`:

```powershell
$env:FLOKI_VK_SHADER_DIR = (Resolve-Path $SHADER_DIR).Path
.\floki.exe render builtin:calibration-studio opening.png --backend vulkan
```

## Device boundary

[VkFrameRenderer](../vk/render/renderer.blood) and [GpuSession.open_vulkan](../driver.blood) consume [version 1](../../core/ffi.blood) frame records directly in Pure Blood via reviewed `@indirect` Vulkan loader symbols. Each dimension is capped at 8,192 pixels, each frame at 32,768 instances and at most eight lights. Finish waits on the timeline/fence, and readback copies tightly packed RGBA8 rows from the top left.

See the [Vulkan frame guide](../../../docs/vulkan-frame.md), the [CLI guide](../../cli/README.md) and the [project overview](../../../README.md).
