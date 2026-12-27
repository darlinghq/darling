# AMPDevices.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 138 `NSString` constants, 1 other symbol, and minimal catch-all forwarding for 25 classes only, not AMPDevices functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `AMPDevices` | Rung 5 | The SDK's `AMPDevices.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `AMPDevices.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`), `AppKit` (superclasses `NSView`, `NSViewController`) | Own code | What this stub's source uses |
| Exact 189 exported symbol names (25 classes, 25 metaclasses, 138 `NSString` constants, 1 other symbol, 0 ivars) | Rung 5 | All names in the SDK's `AMPDevices.tbd` |
| Values of 138 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| 1 function without known signature (`GetNSImageForDeviceProperties`), returning `NULL` | Rung 4 for the page kind, GUESS for being a function, signature and result | Darling guest black-box runtime probe: executable page |
| Direct superclass `NSObject` of 11 classes; `NSView` of 1; `NSViewController` of 2; `PlaceholderView` of 11 (`include/AMPDevices/AMPDevices.h` declares which) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`24` to `840` bytes across the 25 classes; 25 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
The subclasses of `NSView` and `NSViewController` inherit the working methods of AppKit; these calls are not logged.
The guest probe saw some of the classes conform to `NSCopying`, `NSCoding` or `NSSecureCoding`; in this stub they do not.
Internal layout, properties, protocols, methods of all 25 classes, and the meaning of the 1 other symbol remain unknown.
