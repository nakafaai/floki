# Windows direct ABI probe

`floki_gpu.probe_windows` is an opt-in diagnostic for one Windows x64 adapter. The default `DxProbeRequest {}` fails with `Disabled` before any DLL lookup. The caller must provide the four services shown below. The probe leaves the existing render backend and ABI 1 entry points alone.

On success the report identifies the adapter by DXGI index, PCI vendor and device IDs, both LUID halves and dedicated video memory. It also reports the raw D3D12 raytracing tier, the driver's NVENC maximum and the number of codec GUIDs returned by each of two simultaneously open sessions. Each count must be nonzero. This is a discovery result. No frame, queue, shader, fence, codec configuration or bitstream is submitted.

## Run the CPU checks

Use Blood 0.0.23 with its matching standard library. The probe adds no package dependency, SDK source, C shim or import library. The [GPU manifest](../pkg/gpu/package.blood) lists `@indirect`, `LoadLibraryExW`, `GetProcAddress`, `FreeLibrary` and `GetLastError` in `ffi.symbols`. Its existing `floki_gpu_*` pattern covers the test-only `floki_gpu_dx_test_*` symbols. Blood requires the literal `@indirect` even with a wildcard.

For an isolated check, put only the `pkg/gpu/dx_probe*.blood` files in an empty local directory with this `package.blood`. Keep the legacy GPU sources and unrelated tests outside that directory.

```blood
Package {
    name: "floki_gpu"
    src: "."
    caps: []
    ffi: .Some { value: Ffi {
        symbols: ["@indirect", "floki_gpu_*", "LoadLibraryExW", "GetProcAddress", "FreeLibrary", "GetLastError"]
    } }
}
```

```sh
blood test dx_probe_tests.blood dx_probe_callback_tests.blood dx_probe_fixture_tests.blood --list
blood test dx_probe_tests.blood dx_probe_callback_tests.blood dx_probe_fixture_tests.blood --engine native --dev
blood test dx_probe_tests.blood dx_probe_callback_tests.blood dx_probe_fixture_tests.blood --engine native --release
blood check
blood lint
```

The portable tests pass Blood `@c_fn` addresses through `@c_symbol` and the same typed `@indirect` calls used for hardware. The test objects have independent vtables and counters. They exercise equal and distinct IUnknown pointers, failure after acquisition, missing slots, version failures, nonzero NVENC status, partial opens, duplicate handles, close twice and cleanup errors. The boundary test injects a fault into every word of two adjacent 32-byte records. Windows adds the disabled entry test and a loader test using only `kernel32.dll`, `GetCurrentProcessId` and a deliberately absent export. Check the executed count and failures, skips and refusals.

## Win64 call contract

The [x64 calling convention](https://learn.microsoft.com/en-us/cpp/build/x64-calling-convention?view=msvc-170) gives these nonvariadic calls one 64-bit slot per pointer. Opaque handles and raw table entries occupy `u64`. A borrowed flat Blood record passes one const pointer, `mut` an output pointer. `@ptr` suppresses the extra slice length. The first `u64` of each `@indirect` operation selects the function and is consumed by Blood. The table below lists the actual native arguments. `HRESULT` and `NVENCSTATUS` use signed 32-bit storage, `UINT` and `ULONG` use unsigned 32-bit storage.

| Symbol or interface slot, zero based | Arguments in order | Return and purpose |
| --- | --- | --- |
| [LoadLibraryExW](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-loadlibraryexw) | UTF-16 name with NUL, null file, `0x800` | `HMODULE` from the system directory (`LOAD_LIBRARY_SEARCH_SYSTEM32`) |
| [GetProcAddress](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getprocaddress) | module, exact NUL-terminated export | function address, reject null |
| [GetLastError](https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-getlasterror) | none | `DWORD` for load or lookup failure |
| [FreeLibrary](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-freelibrary) | module | `BOOL`, release one loader reference |
| [dxgi.dll!CreateDXGIFactory1](https://learn.microsoft.com/en-us/windows/win32/api/dxgi/nf-dxgi-createdxgifactory1) | `REFIID`, `void**` | `HRESULT`, acquire IDXGIFactory1 |
| [IDXGIFactory1 slot 12](https://learn.microsoft.com/en-us/windows/win32/api/dxgi/nf-dxgi-idxgifactory1-enumadapters1) | `this`, `UINT`, `IDXGIAdapter1**` | `HRESULT`, EnumAdapters1 on the requested index |
| [IDXGIAdapter1 slot 10](https://learn.microsoft.com/en-us/windows/win32/api/dxgi/ns-dxgi-dxgi_adapter_desc1) | `this`, `DXGI_ADAPTER_DESC1*` | `HRESULT`, GetDesc1 for identity and software flag |
| [d3d12.dll!D3D12CreateDevice](https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-d3d12createdevice) | adapter, `0xc000`, `REFIID`, `void**` | `HRESULT`, ID3D12Device at feature level 12.0 |
| [IUnknown slot 0](https://learn.microsoft.com/en-us/windows/win32/api/unknwn/nf-unknwn-iunknown-queryinterface(refiid_void)) | `this`, `REFIID`, `void**` | `HRESULT`, QueryInterface for the device's IUnknown |
| [IUnknown slots 1 and 2](https://learn.microsoft.com/en-us/windows/win32/com/rules-for-managing-reference-counts) | `this` | `ULONG`, AddRef and Release respectively |
| [ID3D12Device slot 13](https://learn.microsoft.com/en-us/windows/win32/api/d3d12/nf-d3d12-id3d12device-checkfeaturesupport) | `this`, feature 27, `D3D12_FEATURE_DATA_D3D12_OPTIONS5*`, size 12 | `HRESULT`, CheckFeatureSupport |

A negative HRESULT fails. `DXGI_ERROR_NOT_FOUND` (0x887A0002) carries the requested index. Nonnegative status still requires a valid output for each object acquisition. A null device output parameter would instead request D3D12 capability testing and may yield `S_FALSE`. This probe requests a device only after opt-in. It rejects software adapters (flag 2) and vendors other than 0x10DE without trying a different index.

Each successful acquisition owns one reference, including QueryInterface returning the same address. Each linear owner consumes its cached Release once. The additional AddRef and Release pair exercises the inherited slots. Returned counts never govern ownership. A null or misaligned interface, null table or missing method is a failed probe. A missing Release is malformed driver output with no safe recovery through that interface. Arbitrary invalid non-null pointers are outside the trust boundary.

The interface IDs are `770aae78-f26f-4dba-a829-253c83d1b387` for IDXGIFactory1, `189819f1-1db6-4b57-be54-1821339b85f7` for ID3D12Device and `00000000-0000-0000-c000-000000000046` for IUnknown.

## NVENC handshake and teardown

Use the [NVIDIA 12.2 programming guide, section 3.1.1.4](https://docs.nvidia.com/video-technologies/video-codec-sdk/12.2/pdf/NVENC_VideoEncoder_API_ProgGuide.pdf#page=8) for DirectX 12 and the [12.2 header mirror](https://github.com/FFmpeg/nv-codec-headers/blob/n12.2.72.0/include/ffnvcodec/nvEncodeAPI.h) for the exact wire contract. The two exports come from `nvEncodeAPI64.dll`. The remaining addresses are returned by the driver. All five functions return `NVENCSTATUS`, where only zero is success.

| Function | Address source | Arguments in order |
| --- | --- | --- |
| `NvEncodeAPIGetMaxSupportedVersion` | export | `uint32_t*` |
| `NvEncodeAPICreateInstance` | export | `NV_ENCODE_API_FUNCTION_LIST*` |
| `nvEncGetEncodeGUIDCount` | slot 1, byte 16 | session, `uint32_t*` |
| `nvEncDestroyEncoder` | slot 27, byte 224 | session |
| `nvEncOpenEncodeSessionEx` | slot 29, byte 240 | `NV_ENC_OPEN_ENCODE_SESSION_EX_PARAMS*`, `void**` |

The maximum uses `(major << 4) | minor`. Reject anything below `0xc2` and request API 12.2 even on newer drivers. The API word is `0x0200000c`. Function-list revision 2 is `0x7202000c` and session-parameter revision 1 is `0x7201000c`. Table slots start at byte 8. The writable table contains raw words because a mutable record with C function handles is restricted in Blood 0.0.23. Validate every required address before adopting typed `std.ffi.CFn` values.

Pass the queried IUnknown to each open with DirectX device type 0 and zero reserved storage. Keep both handles live through the second codec-count query. [The open contract](https://github.com/FFmpeg/nv-codec-headers/blob/n12.2.72.0/include/ffnvcodec/nvEncodeAPI.h#L3878-L3904) requires cleanup on creation failure. Record any non-null partial handle before checking status. Reject null success, aliasing and zero codec counts. A duplicated address is destroyed once. A failed second open destroys its partial handle first, then the first session, then releases the COM references and DLLs. A missing partial handle leaves only the first session to destroy.

Clear a slot before invoking destroy, attempt both destroys even on error and preserve each status by zero-based stream. The stream field on a pre-session version or table error is unused. `DxProbeFailure` retains the primary cause and cleanup results. Failed DLL unloads set bits 0 (DXGI), 1 (D3D12) and 2 (NVENC). A cleanup error alone makes the probe fail. A failed destroy does not establish that the driver freed the resource. Do not retry an uncertain handle.

## Layout and callback evidence

| Record | Bytes / alignment | Selected byte offsets |
| --- | --- | --- |
| GUID | 16 / 4 | 0, 4, 6, 8 with the last eight bytes in array order |
| DXGI_ADAPTER_DESC1 | 312 / 8 | vendor 256, device 260, video memory 272, LUID 296 and 300, flags 304 |
| D3D12_FEATURE_DATA_D3D12_OPTIONS5 | 12 / 4 | BOOL 0, render pass tier 4, raytracing tier 8 |
| [D3D12_RESOURCE_BARRIER](https://learn.microsoft.com/en-us/windows/win32/api/d3d12/ns-d3d12-d3d12_resource_barrier) | 32 / 8 | kind 0, flags 4, 24-byte transition/aliasing/UAV union 8. Transition data ends at byte 28, followed by padding |
| NV_ENCODE_API_FUNCTION_LIST | 2552 / 8 | version 0, reserved 4, 318 pointer-width words from 8 |
| NV_ENC_OPEN_ENCODE_SESSION_EX_PARAMS | 1552 / 8 | version 0, type 4, device 8, reserved 16, API 24, 253 reserved words at 28 and 64 reserved pointers at 1040 |

The test callback `floki_gpu_dx_test_message` exercises the `D3D12MessageFunc` shape, returning void after three 32-bit enum arguments, a description pointer and a context pointer. The test owns the context throughout each synchronous call. It checks the current thread identity against a stored token and rejects cancelled, zero-generation and stale registrations. A mismatched token is injected on the same thread. No callback is registered with a live debug layer. A real asynchronous registration would also need synchronized context lifetime and quiescence after unregistration. [NVENC asynchronous encoding](https://docs.nvidia.com/video-technologies/video-codec-sdk/12.2/pdf/NVENC_VideoEncoder_API_ProgGuide.pdf#page=23) uses OS events.

The layout review used Windows SDK 10.0.22621.0 `Unknwn.h`, `guiddef.h`, `dxgi.h`, `d3dcommon.h`, `d3d12.h`, `d3d12sdklayers.h`, `libloaderapi.h` and `winerror.h`. Locally available `nvEncodeAPI.h` copies were 12.1 and 13.1. Both agree on the selected field spans and slots. The 12.2 pin comes from the versioned header above. No SDK implementation or headers are distributed by this probe.

## Opt-in verification on hardware

Use the integrated [CLI](../pkg/cli/README.md#inspect-a-windows-device) with `floki device-probe dxgi --enable-hardware INDEX` for JSON results. The CLI provides the services declared by the [GPU package](../pkg/gpu/dx_probe_windows.blood). The separate procedure below isolates the loader from the current renderer.

Run only on a reserved Windows x64 machine with an approved NVIDIA adapter. Record the Windows build, driver and DLL versions, SDK headers, Blood version, executable hash and requested adapter index. Use a separate diagnostic process. An isolated executable avoids linking the legacy backend into the observation.

1. In a separate local directory, use the same standalone manifest with `caps: [.Env, .Stdio]` for this caller only. Copy the five non-test `dx_probe*.blood` files there. Save the following as `main.blood`. Keep the library's own capabilities unchanged.

```blood
namespace floki_gpu

pub fn main() -> u8 fails { std.sys.IoError } {
    let args = provide { std.sys.Host } { std.os.args() }
    if args.len() != 2 || args[0] != "--enable-windows-probe" { return 64 }
    let index = std.num.parse_u64(args[1]) ?? std.u64.MAX
    if index > std.u32.MAX.to_u64() { return 64 }
    let request = DxProbeRequest { allow_hardware: true, adapter_index: index.to_u32() }
    let result = provide { std.Unsafe } {
        provide { DxProbeWindows } {
            provide { DxComCalls } {
                provide { DxNvCalls } { try probe_windows(request) }
            }
        }
    }
    provide { std.sys.Host } {
        match result {
            .Ok(report) => {
                std.sys.Stdio.write_out("$report\n")?
                0
            },
            .Err(error) => {
                std.sys.Stdio.write_out("$error\n")?
                1
            },
        }
    }
}
```

2. Build with `blood build floki_gpu.main -o probe.exe`. Running `probe.exe` without the flag or with an invalid index must exit 64. Inspect the PE imports for the four loader calls and verify that no graphics DLL is a static dependency of this isolated executable.
3. **Hardware activation starts here.** From PowerShell, run `.\probe.exe --enable-windows-probe 0` only if index 0 is the intended adapter. Substitute its actual index when necessary. Record stdout and the exit code. Success is exit 0 with matching LUID and device IDs, the raw tier and version, and two positive codec counts. Exit 1 reports a probe or cleanup failure. Preserve the stage, status and both cleanup results. For an out-of-range index expect `AdapterNotFound` after the loader and version checks succeed.
4. Repeat in a fresh process with a debugger or API trace. Verify distinct session addresses, both counts while the sessions are open, reverse-order destroys, balanced COM references and reverse DLL unloads. Use the CPU injections for partial-open errors. Do not exhaust live device resources to manufacture a failure.

The probe does not establish a DXR 1.1 pipeline, shader model, loaded DXIL, encoder engine count, successful stream initialization, independent frame contents, asynchronous event safety or decoding through EOS. Those require subsequent device and video checks. A successful CPU run or cross-target IR build leaves all live hardware claims open.
