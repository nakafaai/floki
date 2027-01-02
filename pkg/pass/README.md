# Compute pass contracts

`floki_pass` owns the [binding and threadgroup contract](contract.blood), [frame roles](frame.blood), [receipt bytes](receipt.blood) and [shader targets](targets.blood) shared by Direct3D and Metal. It depends only on `floki_core`. Validation, receipt hashing and [memory admission](budget.blood) are pure Blood and require no device.

Use `PassSpec.check()` for a single specification and `PassFramePlan.check()` for ordered surfaces. Match the receipt to the exact specification with `PassReceipt.check_for(spec)` before comparing digests. Pass `SlangPaths` (`input`, `reflection`, `output`, optional `entry`) to `ShaderTarget.slang_args` for isolated Slang compiler invocations. The [Metal options](device.blood) default to disabled. The [Metal executor](../metal/README.md) and [Direct3D driver](../gpu/README.md#submit-custom-compute-passes-on-direct3d-12) validate live bindings separately.

Run `blood --frozen test pkg/pass --guard --engine native` to exercise the contract without a GPU.
