# Internal Metal device operations

The [pass executor](../../metal/README.md) and [platform driver](../../gpu/README.md) share these typed calls. Blood limits dependencies on this directory to packages in the same repository and revision. External applications grant this dependency through the executor.

[Device ownership](device.blood) covers selector checks, autorelease pools, queue ownership and completion. [Pipelines](pipeline.blood) own compiler diagnostics, math policy and primitive builds. [Memory admission](memory.blood) accounts for both live usage and owned allocations. The [allowlist](package.blood) links the Objective-C runtime, Foundation and Metal on macOS. This package has no callback, indirect-call or host capability grants.

Use `MTL_DEBUG_LAYER=1 blood --frozen test pkg/metal --engine native --guard --tag hardware` on an authorized Apple silicon device. The caller must bound all kernel indices. No handle or borrowed device memory leaves the public pass API.
