# Vulkan comparison manifest v1 (Archived Pre-Retirement Reference)

> Historical reference specification archived from the pre-retirement parity sign-off (Blood `0.0.25`, commit `82871d10bdce25ee7d111f458472677a7d85aed0`). All 41 Vulkan cases (part of the 107-case Vulkan/D3D12/Metal matrix) completed parity before retiring all 12 historical native files; active `main` trees run on Blood `0.0.26` with `only_blood_sources: true` and `native_source_files: []` (see [docs/source-boundary.md](source-boundary.md)). Keep diagnostic recordings separate from formal books.

## Builds and scope

The engineering baseline is commit `82871d10bdce25ee7d111f458472677a7d85aed0`. Its complete 82,481-byte LF listing from `git ls-tree -r --full-tree` has SHA-256 `e82f7d5b0939be0ff877acfee3b65f16de4ce16b0d3a3b8fba3a39a6a8c541c6`. The [plan](../pkg/cli/parity_plan.blood) prints `3e6861876589b5f9df2aca8561fa8f10a8bfbac49da5806b10631f41b5248005`. It predates the candidate.

For formal work, freeze a new, independently reviewed full listing of the integrated pre-removal tree, including candidate code and all twelve native pins. Use its one printed plan digest across all 107 observations and both roles. Any change to that tree, manifest, executable, arguments, runtime or device requires a new review. Never promote engineering evidence into a formal book.

| Build | Source and options | Use |
| --- | --- | --- |
| R | Retained Windows bridge and standalone DLL built with the unchanged [builder](../scripts/compile_slang.blood), `--dll` only | Existing behavior reference |
| S | Same retained host, compile the retained kernel with the candidate's exact Slang options | Isolate compiler flags by comparing R with S |
| G | Same retained host, use the generated shader with those strict options | Isolate source generation by comparing S with G |
| C | Blood Vulkan host and the generated strict module, compiled from the reviewed candidate commit | Compare C directly with R for acceptance, and with G for host diagnosis |

Use independent fresh build directories when replaying the archived pre-retirement commit `82871d10bdce25ee7d111f458472677a7d85aed0`. Supply the historical v1 records (`pkg/gpu/vulkan/floki_vk_abi.h`), header, source and harness from that pinned pre-retirement listing. The original Slang SHA-256 is `f6e0b7fdfc67942ee4d19b1ef8a106b93ba69c97045db1cac49a8ddd00a54fa5`. Use the [strict compiler identities](vulkan-frame.md#build-and-inspect-the-shader). The other Windows x64 SHA-256 pins used in that historical engineering baseline are below.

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

### Replay the original bridge

`--dll` publishes the DLL and shader files. Preserve that exact DLL. It does not publish an import library or a self-test executable. For engineering, use the following offline build steps with Blood 0.0.25 as the process owner. Pass arguments directly. SOURCE is the retained Vulkan source directory, INCLUDE the pinned Vulkan include directory, TEMP an empty per-role directory and STAGE its `generated` child. Use SOURCE as the compiler working directory.

1. For R copy the frozen DLL and its module into STAGE. Verify both SHA-256 values before and after the copy. Read its complete export directory. Require thirteen named functions, no forwarding, with names exactly as declared in the historical `pkg/gpu/vulkan/floki_vk_rt.h` header from commit `82871d10bdce25ee7d111f458472677a7d85aed0`. Write ASCII `LIBRARY floki_vk_rt.dll`, then `EXPORTS`, then each unindented name in ascending byte order, each line LF terminated, to `R.def`. Run `llvm-dlltool -m i386:x86-64 -d R.def -D floki_vk_rt.dll -l STAGE/floki_vk_rt.lib`.
2. For S and G copy the exact retained `floki_vk_rt.c` to TEMP and the role's independently compiled module to `STAGE/floki_npr.spv`. Use the common Clang arguments `-std=c23 -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror -O2 -I SOURCE -I INCLUDE` followed by `-shared -DFLOKI_VK_BUILD_DLL TEMP/floki_vk_rt.c -o STAGE/floki_vk_rt.dll -lkernel32 -Xlinker /implib:STAGE/floki_vk_rt.lib`. This preserves the private relative embed. Verify exactly one full occurrence of the expected module bytes inside each actual DLL. Save the offset, byte count and hash of the extracted range.
3. For each role run Clang with `-std=c23 -O2 -DWIN32_LEAN_AND_MEAN -DNOMINMAX -DCOBJMACROS -c ../win/floki_d3d12.c -o STAGE/floki_gpu.obj`. Then use the common Clang arguments followed by `-DFLOKI_VK_USE_DLL vk_rt_selftest.c -DFLOKI_VK_TEST_BRIDGE STAGE/floki_gpu.obj -ld3d12 -ldxgi -ldxguid -ld3dcompiler -lole32 STAGE/floki_vk_rt.lib -lbcrypt -o STAGE/vk_rt_selftest.exe`. Check the executable imports the thirteen exact names from `floki_vk_rt.dll`. Preserve the original self-test. Separately link the same bridge object with `-shared STAGE/floki_gpu.obj -Xlinker /def:H.def -ld3d12 -ldxgi -ldxguid -ld3dcompiler -lole32 -o STAGE/floki_gpu.dll` for guarded replay. Use the same definition-file convention with `floki_gpu.dll` and the sixteen H names in rows 01 to 16. Verify all sixteen exports.
4. Before any authorized run pin the absolute, same-role DLL in `FLOKI_VK_DLL`. Keep the original unchanged harness beside that DLL. Run the harness with its sole argument `--full`, from SOURCE, in its own process. Require exit zero, its success line and no validation errors or synchronization hazards. Execute guarded observations in separate processes, binding the exact H or V DLL by absolute name. Confirm the loaded paths and identities. Never load a mismatched stage.

The engineering link used Clang 23.1.7, MSVC 14.34.31933, Windows SDK 10.0.22621.0, `llvm-dlltool.exe` SHA-256 `b8fa2a32f77f335e86c10dded59eb293423fe3e14a540d2998eeb15d65f381e7` and `lld-link.exe` SHA-256 `cbd86b9e3f9bfe6793e1433b221ecd9c4363d5811148d1c3276041963ade6b24`. All three import libraries matched SHA-256 `85756fb50e2157972eee8f5df5cc08bc8bd10c9264499cf666edbb6c84eb91d2`. Each executable imported all thirteen V names. Each DLL contained its single expected module at byte 107644. These are engineering binary identities, including linker timestamps.

| Role | V DLL bytes | V DLL SHA-256 | Original harness EXE SHA-256 |
| --- | ---: | --- | --- |
| R | 228352 | `314f430191be103b865369ee5c428db0ff931bf1597f60a1b08a69cc688d7fa3` | `184c8f0333fea5a912cbb7d8662f7bad597820335aae9c42b4a98a8350b1e055` |
| S | 232960 | `47d785afb3183d1e2f5f654ddfafad7fa0d6623fbcea7607493a58fa51fbf0b8` | `c464475634941e35337178e84fb44339b74f7aa98f521f3775f3e74637165ff9` |
| G | 232960 | `8fd394743e6e3d479e6088a9cfd9e70e564a23e86debd1ea6227abf4f67eaab8` | `c6cc36b9ef6ea427feb64b0afd2417c167995132c566f7713662f7e4ba08f320` |

The guarded H DLLs exported all sixteen names. Their SHA-256 was `1d84c90e5c8a0a3223c0820dd8d5aec49070e3c8f0d2978641b0c12ed04eb698` for R and S, and `7014fb4d7126aeb915589afa9c54b5908fc81d13716b0806ef901f34e2d0e96c` for G. These offline checks establish neither device execution nor rendered agreement.

## Fixed inputs

Use the archived pre-retirement harness `pkg/gpu/vulkan/vk_rt_selftest.c` at Git blob `51ae49fd3b1a423be0c734d92e7c3dd23b65db09`, SHA-256 `7236dc10aadc66fe8d7db30cdc3dd7501680e54a2d2c478caa4bd599a3266e1b`. Its constructor bodies, data, assignments, call order, loops, comparisons and thresholds are part of this manifest. Preserve every CHECK, including exact comparisons. Evaluate floats as IEEE binary32 with nearest-even rounding per operation, double expressions in binary64, no contraction. Zero unspecified fields. Encode scalar records in declaration order, little-endian, without padding. Store float bits, including signed zeros. Use quiet NaN bits `7fc00000` for invalid controls.

- P is `packet(257,173)`, the eight u32 words `1,257,173,301,1443398741,2,0x913a751b,0x1af37b20`. Its image has 177,844 bytes. E uses 258 by 174 instead. Recompute the packet and camera for each changed extent.
- D is `object(72,0,1.3f,0)` with default scene and surface. Z is a default submission with null objects and zero count. W is the exact two-object `test_extent` receiver and blocker using `scene_for`, `object` and `paint`. L is W plus the single explicit `test_bridge` light. Use the records at the start of each fixture before applying any row's mutations. D, Z, W and L select default, default, scene and lit submission respectively.
- H selects the Windows host, backend 2. V selects a distinct direct library handle. Unless a row says otherwise, create one fresh valid handle at P, use a single owner, execute tokens left to right, then destroy once. For common controls exercise H then V where applicable. Compare every explicit full image result with its counterpart. For rendering controls read the complete result and V centre in the indicated order. Recreate fixtures between separate trials.
- For the separate guarded replay initialize every output payload with `a5` bytes, preceded by 32 bytes of `c3` and followed by 32 bytes of `3c`. Both guards and every unwritten byte must remain intact. Pair outputs use distinct 4,096-byte buffers and three size words `0xa5a5a5a5`. Adapter buffers have 256 bytes. Success is zero except for returned values, handles and void calls. Negative calls write nothing except the explicitly specified paired sizes. Never dereference a rejected pointer or count.

### Materialized arguments

Use [the offline input command](vulkan-frame.md#reproduce-the-calibration-inputs) once per profile. The following SHA-256 values bind 85 successful frame inputs, including repeats. Regenerate and verify these files before replay. Preserve `NAME SPACE SHA256 LF` in the order below as an ASCII index with SHA-256 `b24e793a6549e312a863f79d0e136a70494feefe54aac13a7af3552d9fb66e15`. These files are source material for each transaction. They contain no GPU results or negative calls.

| Profile | Frames | Bytes | SHA-256 |
| --- | ---: | ---: | --- |
| `submits` | 5 | 1252 | `bd0a6ca445be8dca5e469b75bbc02491568d2c7ea3f4e3280cfcf015354fdf28` |
| `barriers` | 3 | 1012 | `f4b2fd433c067243f470bef64af9d8e3e2bb69eadc349b2326cf85c888400a4f` |
| `shadow` | 6 | 2756 | `40e3e6a4a61dd5d348f534541b93c36ec3553296759da0f9872e7924d1de524e` |
| `glass` | 9 | 4324 | `2f5543010a26c86029f6c5e07645bef8ee212256d36ab224501d049fb1eb9adc` |
| `motion` | 6 | 3140 | `b942d3d3aa2ef08f2754255e6223c2dbebe0cd6e7c6c6ab0250bbf36125162d6` |
| `ambient` | 8 | 3332 | `6d97291797c97c2a7d830af990b7da08ac955212d6186893cd0a1a5a4fbcc175` |
| `ink` | 8 | 3844 | `7f4847328fc2ba1709010d968d1a3250d0f7e67d0ff8dcc67d89cbc59ef25248` |
| `clock` | 4 | 1412 | `fad3c09f2fc040c6bddfc464a2d3cd81c68ce532128d4676e30dcd36d3014a22` |
| `meshes` | 17 | 6516 | `2fa27b65254008563613d3b1e3c7afc7ba216fdc5ead3ebc6fa56b0fa0895f33` |
| `falloff` | 6 | 2404 | `6d4d57d7cfe4dbff57a4c46c80f406d79333488a7b030a9dec768299db12e159` |
| `capacity` | 7 | 16779172 | `2d28a187cabacb8d9d248b5976968e57d2002fbe82750039d70e374a7f9d4fb2` |
| `wide` | 3 | 1444 | `f9b04beb8741459d62d8ed90d12c6c77e8d1913df451068adf50ec7e91c62448` |
| `portrait` | 3 | 1444 | `eab4c35d99545448a12877d7e11b1258a9cb2f053f344b6c569c5dd4c925ceab` |

Use zero-based indices. `submits` contains Z, D, the default pair, W and L in that order. `barriers` is W, W, Z. Select the corresponding profile by name for each harness control. For P, D, W and L use the exact packet and sidecars in those records. E uses a freshly prepared packet with width 258, height 174 and the same remaining words. Construct any changed camera with the harness's `scene_for`. For a zero object count use a null pointer. Use exactly the declared array lengths except where the row specifies a rejected argument. Leave unmodified backing bytes in place when shortening a count or substituting a null pointer.

Keep two runs separate. The original harness uses its own initializers, including zero-filled name arrays, and performs its original string comparisons. The additional guarded observer never relies on a terminating byte. Reset each payload and both guards for every output call. Compare exactly the returned UTF-8 bytes and keep all remaining bytes at `a5`, including the byte immediately following the name when capacity allows. For an exact-capacity call retain the full 256-byte backing array.

For each formal case materialize a separate input stream **before execution**. Begin with ASCII `VFC1` and a u64 transaction count. Encode transactions in order using a u64 one-based ordinal, length-prefixed UTF-8 operation including H or V, a u64 logical handle ordinal (zero for null), and u32 argument count. Number handle creations in call order and reuse that ordinal for every later use, including stale calls. A create's destination is its own ordinal. Use the same ordinal for destroy and never recycle it. Record explicit fixture mutation, read, fault, probe and destroy events. Include both roles' exact ordered ABI arguments, independent of how each host implements a call.

Each argument has a length-prefixed UTF-8 ABI name in declaration order, a u8 kind (0 scalar, 1 null, 2 immutable data, 3 output, 4 in-out), u64 backing allocation ordinal, u64 byte offset, u64 declared capacity in bytes, then length-prefixed initial bytes. Use scalar widths from the ABI. Use zero allocation and offset for scalars and nulls. Assign non-null allocation ordinals in first-use order. Preserve aliases. Counts, including rejected counts, are independent scalar arguments. Preserve actual backing length and bytes, including both guards, even if a declared count is longer. Encode the entire caller record including float bits, never a path or a fixture name in place of its bytes. Variable arguments that depend on the adapter or an observed allocation require an independently reviewed preflight and frozen values. Reject any divergence during capture. Use unsigned little-endian lengths of eight bytes throughout. Both roles must use identical materialized input bytes. A recipe hash alone does not qualify.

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
| 21 | `memory-bounds` | Run the fixed heap vectors and the exact test_capacity sequence. After a completed D, deny the first W growth by one byte on its actual heap. | Check size limits and allocation stability. Late budget failure returns -3 then read -5. |
| 22 | `device-loss` | On an authorized fault-injection setup return VK_ERROR_DEVICE_LOST at the first D frame submission and retirement in separate processes. | Record -4, no pixels, ordered cleanup and success for D in a fresh process. Preserve unretired work until process exit. |
| 23 | `barrier-order` | Trace two consecutive W submissions on one queue, then Z. | Require all dispatch dependencies below, primary and secondary traversal and three completed reads. Use row 24 for glass and moving strokes. |
| 24 | `hit-miss` | Run the complete harness and bridge controls below, followed by Z and D. | Every harness assertion, all decoded bytes and centre values. Z misses. D hits 72 at 3.5 m within 0.001 m. |
| 25 | `decoded-wide` | Run the three-frame sequence below at 3870 by 2700. | Three complete independently decoded RGBA8 images in order. |
| 26 | `decoded-portrait` | Run the same sequence at 1080 by 1920. | Three complete independently decoded RGBA8 images in order. |
| 27 | `floki_vk_create` | Use the dimensions and calls of row 01 without a backend argument. | Same token and rejection rules on V. |
| 28 | `floki_vk_submit` | Use the sequence in row 02 on V. | Z has depth 1e8 and zero ID, blocked and ambient counts. D has ID 72. |
| 29 | `floki_vk_submit_scene` | Use row 03 on V, then the invalid-camera and late-surface trials below. | -1 for each invalid input. Check retained and cleared states separately. |
| 30 | `floki_vk_submit_lit` | Use row 04 on V, then the original nine-light rejection, eleven mesh draws, implicit lamp, 1, 2 and 8 explicit lamps and both alpha controls. | Count 9 returns -1 first. Keep each valid draw, measured luminance and bytes. |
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
| 41 | `video-unavailable` | Use the two complete live E trials below, before and after D, then the stale count and separate P open. | Valid E calls return -2, zero engines, unchanged buffers and two zero sizes. P open returns -1. |

### Exact call defaults and lifetimes

Use one fresh handle per trial. Execute the row's explicit order, without implicit read, finish or diagnostic calls between its events. A plain read uses exactly the extent's byte count. A null read still passes that count. Adapter requests use capacity 256 unless specified. After each trial destroy the live handle once unless the row already did so. No stale call changes the live handle used by another trial.

- Rows 01 and 27 keep both valid handles live through all invalid creates. Destroy E then P. Rows 07 to 09 and 34 to 36 use create, query, submit W, finish, query, destroy, stale query. Never insert an extra heap query into the same sample.
- Rows 11 to 15 use E in separate trials. The odd-extent open in row 11 is a separate P trial. Each invalid call varies only the argument named in the table. Use stream 0, codec 0, 24 fps, key 1, non-null 4096-byte outputs, and a distinct three-word size array as defaults. A null output keeps its nominal capacity. Each pair starts with fresh A, B and sizes. Row 12 destroys only after the three live engine counts.
- Row 19 creates P, submits D, finishes and destroys, then creates the replacement P. For the destroyed token and then zero call submit D, finish, read, name and destroy. Finally submit D, finish and read on the replacement. Row 20's additional trials use a single original D record even for rejected oversized counts. Change only the named field. A mismatched width means 258 at a 257-wide handle.
- Row 30 executes row 04 on V first, then uses a new P handle for the entire light and mesh sequence. The first call passes the eight-element array from `test_lights_and_meshes` with the first two lamps initialized and six zero records. Pass count 9 with the original unrotated object transform, mesh 0, material 2, the rotated paint and the explicit eye camera. Require rejection before touching the missing ninth element. Then run all seventeen `meshes` records in order, preserving the repeated default lamp after mesh 10 and the subsequent 1, 2 and 8 explicit lamps.
- Row 41 owns one E handle through both video trials. Within each trial open (stream, codec) in order (0,0), (0,1), (1,0), (1,1) at 24 fps. Exercise the invalid opens of row 11. Query streams 0, 1, 2 while live, then perform rows 13, 14 and 15 in order. Submit D at E, finish, read and repeat the complete trial on the same live handle. Destroy E once and query stream 0 on the stale token. Finally create P, open (0,0) at 24 fps and destroy P. Never reuse row 12's destroyed token as a live handle.

## Submission and failure states

Start each trial with a completed D and keep its bytes. Repeat independently for H and V. First submit a mismatched width, missing sidecar, wrong surface count, null nonempty light list and singular camera (`m11 = 0`) in separate trials. Each returns -1 before invalidation, so readback still yields D. Next try mesh ID 11 and W with the first surface's `size_y` set to the specified NaN. Both fail after invalidation with -1 and readback -5. V centre follows readback availability.

Set W's `eye_valid` to 0.5 in a separate trial. H clears its presentation flag before forwarding to V. V rejects this camera before clearing its own submission flag. Expect -1 then -5 through H and -1 then D on a separate direct V handle. Never conflate these two states. On growth or device failure preserve actual writes, return and retirement status even if no image can be published. A failed comparison stays open.

For loader isolation use reviewed fault injection in a disposable process. The eleven required bridge names are the V table entries except `info` and `center`. Suppress each resolution in turn. Also suppress only those two diagnostic exports and require H to remain usable. Do not alter the system loader. Check per-object creation, map, unmap, release and module lifetimes. On unresolved retirement terminate the process without destroying referenced objects or retrying. Record the process exit and the outstanding ownership separately.

### Fault targets

For row 21 first obtain the real unmodified growth trace. On a fresh P handle submit D, finish and read, then submit W. The first growing allocation is the host-visible transform buffer, from a 64-byte request to a 128-byte request. After release of the old buffer and selection of the new memory type, record that type's actual heap index, outstanding bytes A and `VkMemoryRequirements.size` Q. Freeze the complete tuple, allocation ordinal and usage flags before the trial. A different first growth or measurement invalidates the run. Never substitute 128 for Q or assume the primary heap.

Replay D, finish and read successfully before W on a fresh handle. Leave the initial admission check unchanged. Only for the selected growth check report usage A and budget `T + floor(T / 19)` on its actual heap, where `T = A + Q - 1`. Verify every addition against overflow, Q positive and budget within heap size. With the five percent reserve, exactly Q minus one bytes remain. Require -3 without an allocation there and a following read of -5. Repeat on a new handle with `T = A + Q` for the admissible boundary. Record all other allocations and restores. A preallocated batch that never attempts that growth needs a separate stateful test before this row can pass.

For row 22 use two separately reviewed, disposable trials. Never target creation's mesh upload, submit or wait. Identify the first D frame command buffer by its TLAS build, both dispatches and final copy. In the first trial fail its queue submission with `VK_ERROR_DEVICE_LOST` before acceptance. Require -4, no pending frame and no writes to the guarded read payload. In the second trial allow the identical frame submission to succeed, then return device loss on its first retirement wait during finish. Require -4. Retain the pending state and do not call read or finish again. The retained destructor calls the wait again. Observe and log that second attempt and its actual outcome under controlled teardown. Never force release of work which may still be in use. A missing retirement guarantee requires process isolation and leaves cleanup unproven. The Blood fence path reports device loss separately from uncertain retirement. An uncertain submission requires immediate process exit without retries or teardown. Finally require an independent fresh D process to succeed.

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
3. Bind the real ray-query pipeline and issue phases 0 then 1 with ceil(width / 8) by ceil(height / 8) by 1 groups. Require an intervening compute write to compute read and write dependency. Observe primary, ambient and shadow queries with masks 1, 2 and 2 and committed custom indices. Inspect candidate traversal on row 24 glass draws, including the two orderings, and the atomic maximum on its moving and reversed trails. W, W, Z alone cannot cover either control.
4. Order shader writes before transfer reads. Copy the full image and the 16-byte centre layer at `16 * (floor(height / 2) * width + floor(width / 2))`. Establish transfer-write to host-read visibility and successful retirement before decoding. Retain the native barrier trace even when equivalent dependencies use different calls.

For row 24 execute the exact harness in source order, including `test_errors`, `test_light_radius`, `test_shadow`, `test_ao_and_motion`, `test_ink_groups`, `test_trail_occlusion`, `test_lights_and_meshes`, `test_glass`, `test_clock_and_focus`, `test_capacity`, `test_bridge` and both `test_extent` calls. Require the six falloff measurements, clear, full, partial, non-casting, beyond-light and foreground shadows, ambient contacts, motion, ink, paint, paper, seam controls, reversed and occluded trails, all eleven rotated meshes, light and alpha variations, 1,025 exact tint pixels, reordered and hidden panes, clock wrap, flicker and defocus. Run 32,768 to 1 to 32,768 three times on the same handle. Compare allocations before and after the cycles, and each large image against the first. Compare all three bridge signatures against the direct calls. Apply every original threshold within each run. Cross-build byte comparison remains exact.

## Sequence and independent decode

Rows 25 and 26 each use one handle per boundary per run. Use W at the specified extent with the following changes only. Leave seed words unchanged. Submit, finish, read and save each complete frame before the next submission. Sample V centre after each read.

| Index | Frame | ns_low | ns_high | Blocker tx | Blocker flags |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0 | 301 | 1443398741 | 2 | 1.0 | 0 |
| 1 | 302 | 1485065408 | 2 | 1.3 | 0 |
| 2 | 303 | 1526732074 | 2 | 1.0 | 2 |

Store each frame as straight, display-referred, top-left RGBA8 of pitch `4 * width`. Require opaque alpha. Preserve the raw bytes and one lossless, non-interlaced RGBA8 PNG per index. Decode each stored PNG with [PngCodec](../pkg/interop/png.blood) and independently with the pinned software decoder, FFmpeg SHA-256 `589e50b766d251afdf181dd664d40bd94407e200b019989fd7468c7d118a28d0`. Use the direct argument vector `-v error -nostdin -hwaccel none -threads 1 -i INPUT.png -f rawvideo -pix_fmt rgba pipe:1`. Decode to end of stream with no frame limit. Record exit code, diagnostics, extent, pitch and every decoded byte. Require zero exit status, empty error output, no additional frames or bytes, and exact agreement with the raw readback and the independently decoded reference at each index. A single image or self-roundtrip cannot satisfy either sequence.

## Serialization and volatility

Perform two independent process runs in order R, S, G, C then C, G, S, R. Reset handle ordinals per process. Execute cases in table order. Preserve the complete raw trace of each run, including failed attempts. A missing call, missing capture, unsupported export, unverified device, unapproved fault injection or uncertain retirement leaves its case open.

- Compute `input_sha256` over ASCII `floki-vulkan-v1`, NUL, the 64 lowercase hex characters of the reviewed plan SHA-256, NUL, the 64 lowercase hex characters of this exact UTF-8 LF manifest's SHA-256, NUL, the length-prefixed UTF-8 case name and the length-prefixed complete VFC1 bytes. Regenerate and compare all materialized inputs independently before hashing.
- Preserve the original handle, address, timestamp, heap, allocation, barrier and call records. The normalized stream replaces each nonzero handle with its one-based creation ordinal by resource kind. Encode null as zero and each pointer as owning allocation ordinal plus byte offset. Preserve reuse, stale-token relationships and aliasing. Replace wall-clock readings with event order. Never change authored frame numbers, nanoseconds, seeds, numeric status or image data.
- Encode normalized observations in repetition and call order. Each event contains a u32 repetition, u32 call ordinal, length-prefixed UTF-8 operation name, i64 return value, u64 normalized handle ordinal, then a u32 number of named fields in bytewise name order. Encode each field as length-prefixed UTF-8 name and length-prefixed bytes. All lengths are u64 little-endian. Use little-endian scalar widths from the ABI, signed i64 for differences and one byte for booleans. Reject unrepresentable differences. Retain undefined padding only in the raw trace.

Use the following event-specific rules. No other fields enter normalized events. Each guarded call includes `before` and `after` (the two 32-byte guards) and `untouched` (every unwritten payload byte) per output, prefixed with its ABI argument name and a dot. Keep full raw written bytes as well. Reject a guard or value failure before normalization, even when both roles would agree.

| Operation | Return | Additional normalized fields |
| --- | --- | --- |
| Create | 1 for a live handle, 0 on failure | `extent` and `backend`. Store the normalized token in the handle slot. |
| Submit, scene, lit | Exact signed code | `packet` and `input` (SHA-256 of that transaction's materialized arguments). |
| Finish, destroy, video open and close, engine count | Exact code or count, zero for void | `pending`, `readable` and `live` after the call. |
| Read, centre, name, video encode and pair | Exact code or length | Each written payload as `ARG.written`, including sizes. Successful image reads also include `packet` and `decoded` (full independently decoded bytes for PNG cases). |
| Dedicated bytes | Zero | `dedicated` as u64. |
| Usage, budget | Zero | `live` and the heap fields below on success. A stale query must return zero and has no heap fields. |
| Info | Exact code | On success include `name` through the first NUL, `loader_api`, `device_api` and the heap fields below. Preserve all 296 bytes only in the raw trace. |
| Allocation cycle | Zero | `owned_delta` and `live_delta` relative to the first completed maximum-count frame. |
| Dependency | Zero | `edge` and `frame` as defined below. |
| Build, ABI, fault and terminal checks | Zero | `check` (UTF-8 condition name in manifest order) and `passed`. Keep actual compiler outputs, differing binary identities, injected calls and underlying statuses in the raw trace. |

For a live sample retain all measured budgets, usage, owned bytes, memory requirements and raw returns in the evidence. In the normalized event include only `heap` (u32), `size` (u64), `current_error`, `reserve_error`, `available_error` and `admitted`. Compare the observed values with the values recomputed from **that call's own** underlying sample. Each error is observed minus expected. Expected current and reserve are defined above. Expected available is zero on underflow and otherwise limit minus current minus reserve. Verify the raw scalar return against the same sample and the actual owned sum against the native allocation ledger. Do not mix independent polls. For the fixed integer vectors also preserve all four input values, current, reserve and available. A missing underlying sample is an incomplete observation.

Normalize equivalent barrier implementations to semantic edges in the following fixed order per frame. Use one `Dependency` event per required edge with `edge` equal to the one-based list position and `frame` equal to the zero-based frame ordinal. A single physical dependency may cover multiple edges. Accept implicit host or queue dependencies only with evidence for their exact source and destination ranges, stages, accesses and ordering. Never include a raw barrier call count or a particular API's stage bit pattern in place of that proof.

1. Upload visibility for build input and shader records.
2. Live mesh build writes visible to instance traversal, with independent scratch or ordered scratch reuse.
3. Top-level writes visible to compute traversal.
4. Stroke clear visible to first-phase storage reads and writes.
5. First-phase layer and stroke writes visible to second-phase reads and writes.
6. Final shader writes visible to both image and centre transfers.
7. Transfer writes visible to the host before a verified successful retirement and read.
8. Prior use retired before command, upload and storage reuse. Require this edge only on reuse.

Hash the complete result stream for `result_sha256`. For `trace_sha256` hash the length-prefixed role, backend, case and both length-prefixed raw traces, in order. Retain binaries, manifests, per-frame hashes, validation messages and logs for independent inspection. Separate raw diagnostic S and G traces from both books. The [comparator](../pkg/cli/parity_check.blood) cannot verify completeness. Freeze the reviewed R book and SHA-256 before comparing C. Even a match leaves native retirement subject to a separate review and clean rebuild.
