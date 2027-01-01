# PIP.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 1 `NSString` constants, 4 other symbols, and minimal catch-all forwarding for 5 classes only, not PIP functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `PIP` | Rung 5 | The SDK's `PIP.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `PIP.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`), `AppKit` (superclasses `NSViewController`) | Own code | What this stub's source uses |
| Exact 15 exported symbol names (5 classes, 5 metaclasses, 1 `NSString` constants, 4 other symbols, 0 ivars) | Rung 5 | The names in the SDK's `PIP.tbd`, except those named at the end |
| Values of 1 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| 4 functions without known signature (`PIPContentTypeCopyDescription`, `PIPControlStyleCopyDescription`, `PIPPrerollContentTypeCopyDescription`, `_PIPLogError`), returning `NULL` | Rung 4 for the page kind, GUESS for being functions, signatures and results | Darling guest black-box runtime probe: executable page |
| Direct superclass `NSObject` of 3 classes; `NSViewController` of 1; `PIPPlaybackState` of 1 (`include/PIP/PIP.h` declares which) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`24` to `352` bytes across the 5 classes; 5 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
The guest probe saw some of the classes conform to `NSCopying`, `NSCoding` or `NSSecureCoding`; in this stub they do not.
Internal layout, properties, protocols, methods of all 5 classes, and the meaning of the 4 other symbols remain unknown. The functions return `NULL`, so a caller that expects a structure or a floating-point result gets an undefined value.
The 102 Swift names of the `.tbd` are not provided, nor is `PIPFenceHandle`, which the library in the guest did not have. None of the apps that were checked imports one.
