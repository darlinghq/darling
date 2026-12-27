# EasyConfig.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 9 `NSString` constants, and minimal catch-all forwarding for 1 `NSObject` class only, not EasyConfig functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `EasyConfig` | Rung 5 | Import record of the application AirPort Utility |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`) | Own code | What this stub's source uses |
| 11 symbol names (1 class, 1 metaclass, 9 `NSString` constants) | Rung 5 | Import record of the application AirPort Utility for the class and the constants; the metaclass comes with defining the class. macOS may export more |
| Values of 9 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Direct superclass `NSObject` of the class | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` of the class (`504` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
The layout, properties, protocols and methods of the class remain unknown.
