# Vulkan loader probe for Windows x64

`floki_gpu.vk_probe.run(Options {})` returns `Disabled` before any DLL lookup. Only `allow_hardware: true` admits a hardware run. An optional `adapter_index: .Some(n)` restricts the choice to the zero-based enumeration index. An unsuitable ordinal fails without switching adapters. The default chooses the first eligible device.

This standalone diagnostic leaves the ABI 1 driver and rendering paths intact. It requires a Vulkan 1.4 loader and a discrete 1.4 device with a nonempty compute queue and ordinary device-local memory. It uses no validation shim, render DLL, extension, window, shader or software fallback. Success covers device creation, a 4,096-byte unbound allocation, a zero-batch queue submission and a confirmed fence transition. It does not establish ray-query support, a memory budget, rendered output, throughput or backend parity.

## Integration

The [GPU manifest](../pkg/gpu/package.blood) lists the six named imports, grants `@indirect` for typed function pointers and links `kernel32` on Windows. The package retains its original dependencies and has no filesystem or process capabilities. No Vulkan import library or SDK build step is needed.

| Win32 symbol or grant | Purpose |
| --- | --- |
| `LoadLibraryExA` | Load the fixed ASCII basename `vulkan-1.dll` with `LOAD_LIBRARY_SEARCH_SYSTEM32` (0x800). No caller-controlled path. |
| `GetProcAddress` | Resolve the loader bootstrap and pre-bind the core instance destructor before acquiring the first Vulkan object. |
| `FreeLibrary` | Balance the successful module acquisition after releasing all driver objects. |
| `GetLastError` | Capture the Windows error code for OS allocation, release and load failures. |
| `LocalAlloc`, `LocalFree` | Own one fixed, aligned 48-byte block for nested create inputs. Reuse it for the queue record and priority after instance creation returns. |
| `@indirect` | Call a checked, typed `std.ffi.CFn` through the address operand required by Blood 0.0.23. The operand is excluded from the C arguments. |

| Where resolved | Vulkan symbols | Purpose |
| --- | --- | --- |
| Loader exports | `vkGetInstanceProcAddr`, `vkDestroyInstance` | Obtain the global and instance resolver and guarantee teardown even if the instance table is incomplete. |
| Null instance | `vkEnumerateInstanceVersion`, `vkCreateInstance` | Require 1.4 and request core 1.4 with no enabled extensions. |
| Live instance | `vkEnumeratePhysicalDevices`, `vkGetPhysicalDeviceProperties` | Count and fill physical handles, check type and API, and record adapter name, vendor, device and driver IDs. |
| Live instance | `vkGetPhysicalDeviceQueueFamilyProperties`, `vkGetPhysicalDeviceMemoryProperties` | Check queue flags and count, memory-type flags, heap index, size and locality. |
| Live instance | `vkCreateDevice`, `vkDestroyDevice`, `vkGetDeviceProcAddr` | Create one queue, pre-bind the child-device destructor and obtain per-device dispatch. |
| Live device | `vkGetDeviceQueue`, `vkAllocateMemory`, `vkFreeMemory` | Acquire queue zero of the chosen family and pair the small allocation with its release. |
| Live device | `vkCreateFence`, `vkGetFenceStatus`, `vkDestroyFence` | Create an unsignaled fence, verify both states and release it after retirement. |
| Live device | `vkQueueSubmit`, `vkWaitForFences`, `vkDeviceWaitIdle` | Submit a fence signal, wait up to two seconds, and drain on a nonterminal wait error. |

Microsoft documents the [system DLL search policy](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-loadlibraryexa), [symbol lookup](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getprocaddress), [module release](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-freelibrary) and the [fixed allocation](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-localalloc) and [release](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-localfree) rules.

The [Khronos loader interface](https://github.com/KhronosGroup/Vulkan-Loader/blob/main/docs/LoaderApplicationInterface.md) documents core exports. [Instance dispatch](https://docs.vulkan.org/refpages/latest/refpages/source/vkGetInstanceProcAddr.html) accepts child objects. [Device dispatch](https://docs.vulkan.org/refpages/latest/refpages/source/vkGetDeviceProcAddr.html) stays within that device. The [Blood FFI guide](https://github.com/anomalyco/blood/blob/f3fc22cb0beab5bef698feaf274a7d472deb61af/docs/guide/ffi.md) and [indirect call checker](https://github.com/anomalyco/blood/blob/f3fc22cb0beab5bef698feaf274a7d472deb61af/compiler/check/foreign.blood) define the root authority and address convention.

## Lifetime and failure

Every run owns a fresh set of tables. Null procedures, failed Vulkan calls and successful calls with null output handles are errors. No output handle is adopted on a failed create. The count/fill path retries `VK_INCOMPLETE` at most twice after the initial attempt and refuses counts above 256 devices or queue families. Physical-device and queue handles are borrowed. Fence, allocation, device and instance are released in that order. Closing again must return `AlreadyClosed` before a second driver call. The report is returned only after host cleanup.

A [queue submission](https://docs.vulkan.org/refpages/latest/refpages/source/vkQueueSubmit.html) with no batches still signals its fence. The probe checks `VK_NOT_READY`, waits for a successful signal and verifies `VK_SUCCESS`. A timeout remains a failure after a successful drain. The two-second timeout bounds the first wait only. Device idle can take longer. A [lost device](https://docs.vulkan.org/spec/latest/chapters/devsandqueues.html#devsandqueues-lost-device) permits retiring references. If wait, idle and a final status query all fail to confirm retirement, `UnresolvedFence` reports all three responses. The probe keeps the device objects and DLL alive until process exit to avoid [destroying an in-use fence](https://docs.vulkan.org/refpages/latest/refpages/source/vkDestroyFence.html). Run the diagnostic in a disposable process and stop on that error.

## Win64 layout checks

The reference is [Khronos Vulkan-Headers 1.4.357](https://github.com/KhronosGroup/Vulkan-Headers/blob/e3b1eec08173d6b825cd3ac88c885a63b621504a/include/vulkan/vulkan_core.h) and its [platform macros](https://github.com/KhronosGroup/Vulkan-Headers/blob/e3b1eec08173d6b825cd3ac88c885a63b621504a/include/vulkan/vk_platform.h). Check the installed headers against that commit. The two SHA-256 values, in order, are `a7ac0d7e35e77f642c175af5d36729cfdae2d626d2aaa9145c030a42bd44edc6` and `a2cd9085c66776845d2524c3b0e73ccf4827ba046aa6f676c4b8ddbed47d6552`.

With `$include` set to the absolute Vulkan include directory, dump the records without linking or executing a driver.

```powershell
clang -std=c23 -fsyntax-only -x c -Xclang -fdump-record-layouts-complete -I "$include" "$include\vulkan\vulkan_core.h"
```

All sizes, alignments and offsets are bytes. Offsets follow header declaration order.

| Record | Size | Alignment | Offsets |
| --- | ---: | ---: | --- |
| `VkApplicationInfo` | 48 | 8 | 0, 8, 16, 24, 32, 40, 44 |
| `VkInstanceCreateInfo` | 64 | 8 | 0, 8, 16, 24, 32, 40, 48, 56 |
| `VkPhysicalDeviceProperties` | 824 | 8 | 0, 4, 8, 12, 16, 20, 276, 296, 800 |
| `VkQueueFamilyProperties` | 24 | 4 | 0, 4, 8, 12 |
| `VkMemoryType` | 8 | 4 | 0, 4 |
| `VkMemoryHeap` | 16 | 8 | 0, 8 |
| `VkPhysicalDeviceMemoryProperties` | 520 | 8 | 0, 4, 260, 264 |
| `VkDeviceQueueCreateInfo` | 40 | 8 | 0, 8, 16, 20, 24, 32 |
| `VkDeviceCreateInfo` | 72 | 8 | 0, 8, 16, 20, 24, 32, 40, 48, 56, 64 |
| `VkMemoryAllocateInfo` | 32 | 8 | 0, 8, 16, 24 |
| `VkFenceCreateInfo` | 24 | 8 | 0, 8, 16 |

Blood uses distinct transparent handle types for native pointer arguments. Handles from out-parameters remain untrusted 8-byte words until checked. The unused limits and sparse-properties tail retains its native alignment and extent. The [Win64 calling convention](https://learn.microsoft.com/en-us/cpp/build/x64-calling-convention) applies to the Vulkan function pointers. The five-argument wait crosses as `i32 (ptr, i32, ptr, i32, i64)`. The test callbacks exercise the real indirect calls and inspect byte offsets independently. All share the `floki_gpu_probe_test_` prefix and are absent from the standalone production entry's IR.

| Test symbol suffixes | What the callback checks |
| --- | --- |
| `resolve`, `device_proc`, `version` | Dispatch scope, nullable function return and API output word. |
| `create_instance`, `destroy_instance`, `enumerate`, `properties`, `families`, `memory` | Nested input pointer, count/fill behavior, output offsets and last release. |
| `create_device`, `destroy_device`, `queue`, `allocate`, `free` | Queue descriptor, priority, allocation size, heap choice and release order. |
| `create_fence`, `destroy_fence`, `status`, `submit`, `wait`, `idle` | Status transitions, submission and wait arguments, error propagation and safe retirement. |

## CPU verification

From the repository root, select only these files. Other GPU tests in the package can use hardware. These tests never load the Vulkan DLL. On Windows they use fixed host memory, Blood callbacks, and one negative bootstrap against the system `kernel32.dll`. The latter checks both a present symbol and an absent Vulkan bootstrap, then balances the library reference.

```powershell
$env:BLOOD_NO_VERDICT_CACHE = "1"
blood test pkg/gpu/vk_probe_tests.blood pkg/gpu/vk_probe_native_tests.blood --engine native --show-output
blood test pkg/gpu/vk_probe_tests.blood pkg/gpu/vk_probe_native_tests.blood --engine native --release
```

Require every selected Windows test to execute with no skips, refusals or failures. Check and lint the same six probe files. Revalidate the layouts after a compiler, header or target change.

## Hardware verification

For the integrated [CLI](../pkg/cli/README.md#inspect-a-windows-device), use `floki device-probe vulkan --enable-hardware INDEX`. The CLI provides the system services at its main entry. The [GPU routine](../pkg/gpu/vk_probe.blood) returns a report for JSON encoding. The standalone procedure below isolates the loader and uses a separate flag and a text report.

Only the hardware owner may run the last command, after the device has been released for this test. Use a fresh local directory outside the checkout. The following two-package workspace exercises the same public Blood API in a separate process without changing the existing CLI or enabling its other backends. Copy `vk_probe.blood`, `vk_probe_abi.blood`, `vk_probe_devices.blood` and `vk_probe_dispatch.blood` from `pkg/gpu` into `gpu/` unchanged. Compare the four file hashes to the revision under test. Create `driver/` and the four files below.

**`workspace.blood`**

```blood
Workspace {
    toolchain: "0.0.23"
    members: ["gpu", "driver"]
}
```

**`gpu/package.blood`**

```blood
Package {
    name: "floki_gpu"
    src: "."
    caps: []
    ffi: .Some { value: Ffi {
        symbols: ["LoadLibraryExA", "GetProcAddress", "FreeLibrary", "GetLastError", "LocalAlloc", "LocalFree", "@indirect"]
        windows: Link { libs: ["kernel32"] }
    } }
}
```

**`driver/package.blood`**

```blood
Package {
    name: "vk_probe_host"
    src: "."
    entry: "vk_probe_host.main"
    caps: [.Env, .Stdio]
    ffi: .Some { value: Ffi {} }
    deps: [Dep { name: "floki_gpu", allow_ffi: true }]
}
```

**`driver/main.blood`**

```blood
namespace vk_probe_host

pub fn main() -> u8 {
    provide { std.Unsafe } {
        provide { floki_gpu.vk_probe.Loader, floki_gpu.vk_probe.Calls, std.sys.Host } {
            let args = std.os.args()
            if args.len() != 1 || args[0] != "--enable-vulkan-probe" {
                std.sys.Stdio.eprintln("Vulkan disabled. Pass --enable-vulkan-probe explicitly.")
                return 2
            }
            let options = floki_gpu.vk_probe.Options { allow_hardware: true }
            let result = try floki_gpu.vk_probe.run(options)
            match result {
                .Ok(report) => {
                    std.sys.Stdio.eprintln("$report")
                    0
                }
                .Err(error) => {
                    std.sys.Stdio.eprintln("$error")
                    1
                }
            }
        }
    }
}
```

The root package must declare `Ffi {}` to provide `std.Unsafe`, even with `allow_ffi` on its dependency. Keep the outer `provide { std.Unsafe }` separate from the services. The flag is the only accepted argument.

Build on Windows x64 with Blood and std-store 0.0.23, then run the disabled control. Record the source revision, compiler and executable hashes, OS, system loader version and test log. Check exit code 2 and the disabled message before proceeding.

```powershell
blood build vk_probe_host.main -o probe.exe
if ($LASTEXITCODE -ne 0) { throw "Probe build failed" }
Get-FileHash .\probe.exe
.\probe.exe
if ($LASTEXITCODE -ne 2) { throw "Disabled control failed" }
```

**Hardware only, after release**

```powershell
.\probe.exe --enable-vulkan-probe
if ($LASTEXITCODE -ne 0) { throw "Hardware probe failed" }
```

Capture the report from stderr. Require 8-byte pointers, loader and device APIs at least 1.4, a nonzero device count, an in-range ordinal, the intended adapter and driver, valid queue and memory indices, 4,096 allocation bytes, `fence_signaled: true` and `double_close_rejected: true`. Record validation diagnostics if the Khronos validation layer is available. Reject any validation error, a different adapter, missing evidence or a nonzero exit. Repeat in a fresh process to check independent ownership. Keep the existing backend until separate ray-query, readback, recovery, memory and parity checks pass.
