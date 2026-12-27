# MobileBluetooth.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 9 placeholder global data symbols, and 286 errno-preserving `stderr`-logging C stubs only, not macOS Bluetooth or daemon semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name `MobileBluetooth` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Linked library: `libSystem` (C library) | Own code | What this stub's source uses |
| 295 exported symbol names (0 ObjC classes, 0 ObjC metaclasses, 0 exported string constants) | Rung 5 | Exported symbol names only |
| 9 global data symbols (`_MBFLogComponent` plus 8 `_gBT*`/`_gFWSessionList` symbols) reported `PRESENT` as `GLOBAL` (`rc=0`) | Rung 4 | Darling guest probe `06b` (ran in a Darling guest, not on a bare macOS host) |
| Bundle version `A` and framework install-name suffix `"/MobileBluetooth.framework/Versions/A/MobileBluetooth"` | GUESS | Standard private-framework bundle layout |
| 9 global data symbols defined as zero-initialized `void *` placeholders | GUESS | Exact C types, sizes, alignments, and initial values unknown |
| Remaining 286 exported names classified as C functions (`void *(void)` stubs saving/restoring thread-local `errno`, logging to `stderr`, returning `NULL`/`0`) | GUESS | By elimination from the exported symbol names only (not probed; e.g. `MBFLogInitOnce` could theoretically be data); exact signatures, parameter lists, return types, and behavior unknown. Returning `0` may look like success to callers checking status codes (such as `BTSessionAttachWithQueue`, `BTLocalDeviceGetDefault`) without populating out-parameters |

No Objective-C classes, methods, properties, protocols, ivars, or public C prototypes are fabricated.
