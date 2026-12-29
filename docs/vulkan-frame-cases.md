# Vulkan comparison manifest v1

This is a proposal for independent review. It specifies 41 open observations. No device recording has been accepted. Keep diagnostic recordings separate from formal books, including after this document is revised.

## Builds and scope

The engineering baseline is commit `82871d10bdce25ee7d111f458472677a7d85aed0`. Its complete 82,481-byte LF listing from `git ls-tree -r --full-tree` has SHA-256 `e82f7d5b0939be0ff877acfee3b65f16de4ce16b0d3a3b8fba3a39a6a8c541c6`. The [plan](../pkg/cli/parity_plan.blood) prints `3e6861876589b5f9df2aca8561fa8f10a8bfbac49da5806b10631f41b5248005`. It predates the candidate.

For formal work, freeze a new, independently reviewed full listing of the integrated pre-removal tree, including candidate code and all twelve native pins. Use its one printed plan digest across all 107 observations and both roles. Any change to that tree, manifest, executable, arguments, runtime or device requires a new review. Never promote engineering evidence into a formal book.

| Build | Source and options | Use |
| --- | --- | --- |
| R | Retained Windows bridge and standalone DLL built with the unchanged [builder](../scripts/compile_slang.blood), `--dll` only | Existing behavior reference |
| S | Same retained host, compile the retained kernel with the candidate's exact Slang options | Isolate compiler flags by comparing R with S |
| G | Same retained host, use the generated shader with those strict options | Isolate source generation by comparing S with G |
| C | Blood Vulkan host and the generated strict module, compiled from the reviewed candidate commit | Compare C directly with R for acceptance, and with G for host diagnosis |

Use independent fresh build directories. Supply the official v1 [records](../pkg/gpu/vulkan/floki_vk_abi.h), header, source and harness from the pinned listing. The original Slang SHA-256 is `f6e0b7fdfc67942ee4d19b1ef8a106b93ba69c97045db1cac49a8ddd00a54fa5`. Use the [strict compiler identities](vulkan-frame.md#build-and-inspect-the-shader). The other Windows x64 SHA-256 pins used in engineering are below.

| Binary or header | SHA-256 |
| --- | --- |
| Blood 0.0.25, compiler 02fef4fd, store e480e909 | `14ed48d623421642edd0cbd16265f00714286f0c1ad4c347a70a129a9a9b8973` |
| Clang | `8d68ccdc9b027b0d416714f6bba5c5c76ee51a722ec485ac1ba7fbba0aa43ed7` |
| DXC | `b72f208e5df4d40c7eb52a241942f49f88dccc377af6701b4b575f80a8b1cc0c` |
| DXV | `23382bb60681f813fbef2d9aa6e0bbb615d2b4669476b5bc4bba3e5fcda1e8c4` |
| dxcompiler.dll | `518cca724267f5d89e1ab5610b70cdcb29311ed65bb9f20ce956f451e7245238` |
| dxil.dll | `5f85c590a2580c261c8969d1667b8ffeb9bd4bb4e983e067ec880ae4e7039b85` |
| vulkan_core.h | `a7ac0d7e35e77f642c175af5d36729cfdae2d626d2aaa9145c030a42bd44edc6` |

The exact R Slang vector is `floki_npr.slang -entry main -stage compute -validate-with-downstream-compiler -warnings-as-errors all -target spirv -profile spirv_1_6 -capability spvRayQueryKHR -emit-spirv-directly -reflection-json STAGE/spirv.json -o STAGE/floki_npr.spv`. The strict vector is `vk-frame.slang -entry main -stage compute -warnings-as-errors all -matrix-layout-row-major -fp-mode precise -target spirv -profile spirv_1_6 -fvk-use-entrypoint-name -emit-spirv-directly -validate-with-downstream-compiler -reflection-json vk-frame.spirv.json -o vk-frame.spirv -capability spvRayQueryKHR`. S changes only the input filename to `floki_npr.slang`. Use the unchanged builder's DXC, DXV, layout, DLL and bridge compiler arguments in the retained builds. Record actual absolute argv, resolved SDK, linker, compiler diagnostics, environment, CLI, executable, dependency, module and DLL digests privately. Only compare matching device UUID, ordinal, vendor, driver, runtime, capabilities, queue family and validation configuration. Pin these before collection.

The offline R engineering DLL was 228,352 bytes, SHA-256 `314f430191be103b865369ee5c428db0ff931bf1597f60a1b08a69cc688d7fa3`. Its export table had 13 entries and its single embedded 55,908-byte SPIR-V module began at byte 107644, SHA-256 `b18a43aabb843113cc8684922a9bd9d33dd66e315d7112fd7d0dffd7780fd532`. Strict source builds S and G produced identical 60,512-byte modules, SHA-256 `b0922ba0d250c0fade6a7df481c61582132cfb3eb9cf443cf4e06ba86aa001d1`. All three reflection files had SHA-256 `2d62f4818b0b033454c33ba1094897b334d04f524c1bec75fec1833c6c70a0e3`. Preserve the exact R DLL for engineering replay. Pin the actual formal R DLL and embedded bytes at review. Binary divergence alone says nothing about pixels.

## Fixed inputs

Use the [harness](../pkg/gpu/vulkan/vk_rt_selftest.c) at Git blob `51ae49fd3b1a423be0c734d92e7c3dd23b65db09`, SHA-256 `7236dc10aadc66fe8d7db30cdc3dd7501680e54a2d2c478caa4bd599a3266e1b`. Its constructor bodies, data, assignments, call order, loops, comparisons and thresholds are part of this manifest. Preserve every CHECK, including exact comparisons. Evaluate floats as IEEE binary32 with nearest-even rounding per operation, double expressions in binary64, no contraction. Zero unspecified fields. Encode scalar records in declaration order, little-endian, without padding. Store float bits, including signed zeros. Use quiet NaN bits `7fc00000` for invalid controls.

- P is `packet(257,173)`, the eight u32 words `1,257,173,301,1443398741,2,0x913a751b,0x1af37b20`. Its image has 177,844 bytes. E uses 258 by 174 instead. Recompute the packet and camera for each changed extent.
- D is `object(72,0,1.3f,0)` with default scene and surface. Z is a default submission with null objects and zero count. W is the exact two-object `test_extent` receiver and blocker using `scene_for`, `object` and `paint`. L is W plus the single explicit `test_bridge` light. Use the records at the start of each fixture before applying any row's mutations. D, Z, W and L select default, default, scene and lit submission respectively.
- H selects the Windows host, backend 2. V selects a distinct direct library handle. Unless a row says otherwise, create one fresh valid handle at P, use a single owner, execute tokens left to right, then destroy once. For common controls exercise H then V where applicable. For every successful image submission, read the full result and compare it with its counterpart. The V observation also records the centre. When a row specifies later finish, readback or failure, preserve that call order before any extra read. Recreate fixtures between separate trials.
- Initialize every output payload with `a5` bytes, preceded by 32 bytes of `c3` and followed by 32 bytes of `3c`. Both guards and every unwritten byte must remain intact. Pair outputs use distinct 4,096-byte buffers and three size words `0xa5a5a5a5`. Adapter buffers have 256 bytes. Success is zero except for returned values, handles and void calls. Negative calls write nothing except the explicitly specified paired sizes. Never dereference a rejected pointer or count.

## Ordered cases

| # | Case | Stimulus | Required observation |
| ---: | --- | --- | --- |
| 01 | `floki_gpu_create` | Create P, then E. Separately try (0,173), (257,0), (8193,173) and (4294967295,4294967295). | Distinct nonzero live tokens, then four zeros. Destroy every live token. |
| 02 | `floki_gpu_submit` | Submit Z, read, submit D, overwrite the caller object with zeros, finish, read. | Sky then the unmodified D image. Submit copies its inputs. |
| 03 | `floki_gpu_submit_scene` | Submit W, read, then W with one surface for two objects, read again. | Success, then -1 with W retained. |
| 04 | `floki_gpu_submit_lit` | Submit L, finish and read. Repeat with null lights and count 1. | Success, then -1 with L retained. |
| 05 | `floki_gpu_finish` | Finish before any submit, then submit D, finish twice, read. | Three successful finishes and D. |
| 06 | `floki_gpu_readback_rgba` | Read before submit, submit D, read with null pointer, then 177843, 177844 and 177845 bytes. | -5, then -1, -6, 0, 0. Only 177844 image bytes may change. |
| 07 | `floki_gpu_vram_usage_bytes` | Sample usage after creation, after W retirement and on the stale token. | Check both live samples against the corresponding V heap transactions, then zero. |
| 08 | `floki_gpu_vram_budget_bytes` | Sample budget at the same three points. | Live primary heap budget twice, then zero. |
| 09 | `floki_gpu_dedicated_bytes` | Query before and after W, destroy, query again. | Largest local heap size twice, then zero. |
| 10 | `floki_gpu_adapter_name` | Request null output, capacity 1, 256, then exactly the returned length. | -1, -6, then identical UTF-8 bytes and length without a terminator. |
| 11 | `floki_gpu_nvenc_open` | Open stream 0, codec 0, 24 fps at P and E. At E try stream 2, codec 2, fps 0 and 241 separately. | -1 on the odd extent, -2 at E, -1 for each invalid argument. |
| 12 | `floki_gpu_encoder_engines` | Query streams 0, 1, 2 at E and stream 0 after destroy. | All counts are zero. |
| 13 | `floki_gpu_nvenc_encode` | At E encode slot 0 with key 1, capacity 4096. Then try slot 2, null and capacity 0 separately. | -2, then three -1 values. Buffers unchanged. |
| 14 | `floki_gpu_encode_pair` | At E encode pair with key 1 and count 3. Reset and repeat with count 1, null A and zero capacity B separately. | -2 writes [0,0] only. Each -1 preserves all three words. |
| 15 | `floki_gpu_nvenc_close` | At E close streams 0, 1, 2 in order. | -2, -2, -1. |
| 16 | `floki_gpu_destroy` | Submit W, destroy before readback, destroy again, finish stale token. | No live allocations after retirement, no second release, finish -1. |
| 17 | `clean-build` | Rebuild R, S, G and C from fresh roots using the profiles above. | Capture complete logs and digests, including embedded R bytes, import and export lists and linked SDK versions. |
| 18 | `abi-layout` | Compare scalar layouts and inspect the mapped P, W and L bytes at both boundaries. | Match every field, stride, bit, push offset and binding in the dispatch contract below. |
| 19 | `reject-stale` | Destroy D after finish, open a replacement, then call submit, finish, read, name and destroy on the old token and zero. | No token reuse. Each signed operation returns -1, no writes. The replacement still renders D. |
| 20 | `reject-overflow` | Use the complete test_errors sequence. Separately try count 32769, size_t max, ns_high 0x80000000, version 2 and a width mismatch. | -1 on each invalid submission. Apply the early and late readback rules below. |
| 21 | `memory-bounds` | Run the fixed heap vectors and the exact test_capacity sequence. Also deny the first post-create allocation by one byte. | Check size limits and allocation stability. Late budget failure returns -3 then read -5. |
| 22 | `device-loss` | On an authorized fault-injection setup return VK_ERROR_DEVICE_LOST at submission and at retirement in separate processes. | Record -4, no pixels, ordered cleanup and success for D in a fresh process. Preserve unretired work until process exit. |
| 23 | `barrier-order` | Trace two consecutive W submissions on one queue, then Z. | Require all dispatch dependencies below, actual traversal instructions and three completed reads. |
| 24 | `hit-miss` | Run the complete harness and bridge controls below, followed by Z and D. | Every harness assertion, all decoded bytes and centre values. Z misses. D hits 72 at 3.5 m within 0.001 m. |
| 25 | `decoded-wide` | Run the three-frame sequence below at 3870 by 2700. | Three complete independently decoded RGBA8 images in order. |
| 26 | `decoded-portrait` | Run the same sequence at 1080 by 1920. | Three complete independently decoded RGBA8 images in order. |
| 27 | `floki_vk_create` | Use the dimensions and calls of row 01 without a backend argument. | Same token and rejection rules on V. |
| 28 | `floki_vk_submit` | Use the sequence in row 02 on V. | Z has depth 1e8 and zero ID, blocked and ambient counts. D has ID 72. |
| 29 | `floki_vk_submit_scene` | Use row 03 on V, then the invalid-camera and late-surface trials below. | -1 for each invalid input. Check retained and cleared states separately. |
| 30 | `floki_vk_submit_lit` | Use row 04 on V, then the original 1, 2, 8 and 9-light controls. | First three valid, ninth light rejected with -1. Keep measured luminance and bytes. |
| 31 | `floki_vk_readback_rgba` | Use row 06 on V. Repeat a full read after successful finish. | Same errors, byte counts and guards. Both complete reads match. |
| 32 | `floki_vk_finish` | Use row 05 on V and finish a destroyed token. | Successful empty and repeated finishes, stale finish -1. |
| 33 | `floki_vk_destroy` | Use row 16 on V, also destroy zero. | No extra release and no invalid dereference. |
| 34 | `floki_vk_vram_usage_bytes` | Sample V usage before and after W and after destroy. | Two current values from the heap rule below, stale value zero. |
| 35 | `floki_vk_vram_budget_bytes` | Query V budget before and after W and after destroy. | Two actual reported budgets and zero. |
| 36 | `floki_vk_dedicated_bytes` | Query V dedicated size before and after W and after destroy. | Two identical primary heap sizes and zero. |
| 37 | `floki_vk_adapter_name` | Use row 10 on V, then query the destroyed token. | Same lengths and bytes, stale query -1. |
| 38 | `floki_vk_info` | Read info on creation and after W, then with null output and a stale token. | 0, 0, -1, -1. Record the full 296-byte Win64 result and verify heap and identity fields. |
| 39 | `floki_vk_center` | Read centre before submit, after Z, D, W and L, then with null output and a stale token. | -5, four valid records, -1, -1. W has ID 42, depth 4 m within 0.001 m and six blocked samples. |
| 40 | `loader-failure` | On H isolate a missing DLL and each missing bridge export. On V isolate a missing system loader, missing instance resolver, and loader API 1.3. | Every create returns zero, no fallback, no leaked module. Distinguish all failure sites. |
| 41 | `video-unavailable` | At E exercise both streams and codecs 0 and 1 at 24 fps, then rows 12 through 15 before and after D. Repeat open on P. | Valid E calls return -2, zero engines, unchanged buffers and two zero sizes. P open returns -1. |

## Submission and failure states

Start each trial with a completed D and keep its bytes. Repeat independently for H and V. First submit a mismatched width, missing sidecar, wrong surface count, null nonempty light list and singular camera (`m11 = 0`) in separate trials. Each returns -1 before invalidation, so readback still yields D. Next try mesh ID 11 and W with the first surface's `size_y` set to the specified NaN. Both fail after invalidation with -1 and readback -5. V centre follows readback availability.

Set W's `eye_valid` to 0.5 in a separate trial. H clears its presentation flag before forwarding to V. V rejects this camera before clearing its own submission flag. Expect -1 then -5 through H and -1 then D on a separate direct V handle. Never conflate these two states. On growth or device failure preserve actual writes, return and retirement status even if no image can be published. A failed comparison stays open.

For loader isolation use reviewed fault injection in a disposable process. The eleven required bridge names are the V table entries except `info` and `center`. Suppress each resolution in turn. Also suppress only those two diagnostic exports and require H to remain usable. Do not alter the system loader. Check per-object creation, map, unmap, release and module lifetimes. On unresolved retirement terminate the process without destroying referenced objects or retrying. Record the process exit and the outstanding ownership separately.

## Numeric and dispatch controls

For each primary heap observation use the largest device-local heap, breaking equal sizes by first index. Record heap size, reported limit, reported usage, actual outstanding allocation sizes and the live sample per call. Check `current = max(usage, allocated)`, `reserve = floor(limit / 20)`, then subtract current and reserve in that order. Reject each underflow and any extra greater than the remainder. The following integer byte vectors exercise this rule independently of the live heap. Keep stricter candidate safety guards separately visible.

| Limit | Usage | Allocated | Extra | Current | Reserve | Admit |
| ---: | ---: | ---: | ---: | ---: | ---: | --- |
| 1000 | 100 | 400 | 550 | 400 | 50 | Yes |
| 1000 | 100 | 400 | 551 | 400 | 50 | No |
| 1019 | 969 | 32 | 0 | 969 | 50 | Yes |
| 1019 | 970 | 32 | 0 | 970 | 50 | No |
| 1000 | 1001 | 32 | 0 | 1001 | 50 | No |
| 1000 | 1 | 2 | 18446744073709551615 | 2 | 50 | No |

Validate the [v1 dispatch](vulkan-frame.md#dispatch-contract) on the actual device. Inspect set 0 slot 0 as the TLAS, then seven storage buffers of strides 32, 32, 176, 96, 48, 16 and 4. Check the separate push range at offset 0, size 80, stage compute. Four inverse rows begin at 0, 16, 32 and 48. Phase and light count occupy bytes 64 and 68, and the words at 72 and 76 are zero. Verify 64-byte instances, masks, ordinal, flags and the selected BLAS address. Inspect actual recording and validation output for the following ordering.

1. Make host uploads visible, then build each unit mesh once. Order all bottom-level writes before the top-level reads and serialize any overlapping scratch use.
2. Build the TLAS for the current placements, including zero instances. Make acceleration writes visible to compute. Clear stroke keys before any shader access.
3. Bind the real ray-query pipeline and issue phases 0 then 1 with ceil(width / 8) by ceil(height / 8) by 1 groups. Require an intervening compute write to compute read and write dependency. Observe primary, ambient and shadow queries with masks 1, 2 and 2, candidate handling, committed custom indices and the atomic maximum.
4. Order shader writes before transfer reads. Copy the full image and the 16-byte centre layer at `16 * (floor(height / 2) * width + floor(width / 2))`. Establish transfer-write to host-read visibility and successful retirement before decoding. Retain the native barrier trace even when equivalent dependencies use different calls.

For row 24 execute the exact harness in source order, including `test_errors`, `test_light_radius`, `test_shadow`, `test_ao_and_motion`, `test_ink_groups`, `test_trail_occlusion`, `test_lights_and_meshes`, `test_glass`, `test_clock_and_focus`, `test_capacity`, `test_bridge` and both `test_extent` calls. Require the six falloff measurements, clear, full, partial, non-casting, beyond-light and foreground shadows, ambient contacts, motion, ink, paint, paper, seam controls, reversed and occluded trails, all eleven rotated meshes, light and alpha variations, 1,025 exact tint pixels, reordered and hidden panes, clock wrap, flicker and defocus. Run 32,768 to 1 to 32,768 three times on the same handle. Compare allocations before and after the cycles, and each large image against the first. Compare all three bridge signatures against the direct calls. Apply every original threshold within each run. Cross-build byte comparison remains exact.

## Sequence and independent decode

Rows 25 and 26 each use one handle per boundary per run. Use W at the specified extent with the following changes only. Leave seed words unchanged. Submit, finish, read and save each complete frame before the next submission. Sample V centre after each read.

| Index | Frame | ns_low | ns_high | Blocker tx | Blocker flags |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 301 | 1443398741 | 2 | 1.0 | 0 |
| 1 | 302 | 1485065408 | 2 | 1.3 | 0 |
| 2 | 303 | 1526732074 | 2 | 1.0 | 2 |

Store each frame as straight, display-referred, top-left RGBA8 of pitch `4 * width`. Require opaque alpha. Preserve the raw bytes and one lossless, non-interlaced RGBA8 PNG per index. Decode each stored PNG with [PngCodec](../pkg/interop/png.blood) and independently with the pinned software decoder, FFmpeg SHA-256 `589e50b766d251afdf181dd664d40bd94407e200b019989fd7468c7d118a28d0`. Use the direct argument vector `-v error -nostdin -hwaccel none -threads 1 -i INPUT.png -frames:v 1 -f rawvideo -pix_fmt rgba pipe:1`. Record exit code, diagnostics, extent, pitch and every decoded byte. Require zero exit status, empty error output, no additional frames or bytes, and exact agreement with the raw readback and the independently decoded reference at each index. A single image or self-roundtrip cannot satisfy either sequence.

## Serialization and volatility

Perform two independent process runs in order R, S, G, C then C, G, S, R. Reset handle ordinals per process. Execute cases in table order. Each case begins with a fresh handle unless the row specifies another setup. Preserve the complete raw trace of each run, including failed attempts. A missing call, missing capture, unsupported export, unverified device, unapproved fault injection or uncertain retirement leaves its case open.

- Input bytes are ASCII `floki-vulkan-v1`, NUL, the 64 lowercase hex characters of the reviewed plan SHA-256, NUL, the 64 lowercase hex characters of this exact UTF-8 LF manifest's SHA-256, NUL and the exact case name without a trailing newline. This names the complete row and its pinned fixtures. Retain the materialized input records, arrays, pointer presence, capacities, flags, mutations and guards with both traces. Verify those bytes independently against the row and across roles.
- Preserve the original handle, address, timestamp, heap, allocation, barrier and call records. The normalized stream replaces each nonzero handle with its one-based creation ordinal by resource kind. Encode null as zero and each pointer as owning allocation ordinal plus byte offset. Preserve reuse, stale-token relationships and aliasing. Replace wall-clock readings with event order. Never change authored frame numbers, nanoseconds, seeds, numeric status or image data.
- Keep live heap usage and wall times in raw evidence. For live heap comparisons retain the heap index, size, requested allocation sizes, measured reserve, admission inputs and both sides of each formula in the trace. Compare deterministic vectors and the signed differences between observed and recomputed current, reserve and available bytes in the normalized result. Compare the signed allocation delta for each capacity cycle. Do not require independently sampled system pressure to be equal.
- Encode normalized observations in repetition and call order. Each event contains a u32 repetition, u32 call ordinal, length-prefixed UTF-8 operation name, i64 return value (zero for void), u64 normalized handle ordinal, then a u32 number of named fields in bytewise name order. Encode each field as length-prefixed UTF-8 name and length-prefixed bytes. All lengths are u64 little-endian. Use little-endian scalar widths from the ABI, signed i64 for differences, full written and untouched bytes including guards, and the decoded RGBA and centre records for image calls. Include the frame packet with each read and the terminal result with each trial. Preserve raw padding separately and exclude undefined padding from normalized fields.
- Hash that complete result stream for `result_sha256`. For `trace_sha256` hash the length-prefixed role, backend, case and both length-prefixed raw traces, in order. Retain binaries, manifests, per-frame hashes, validation messages and logs for independent inspection. Separate raw diagnostic S and G traces from both books. The [comparator](../pkg/cli/parity_check.blood) cannot verify completeness. Freeze the reviewed R book and SHA-256 before comparing C. Even a match leaves native retirement subject to a separate review and clean rebuild.
