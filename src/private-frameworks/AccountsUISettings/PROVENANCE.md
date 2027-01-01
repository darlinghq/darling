# AccountsUISettings.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and minimal catch-all forwarding for 1 `NSObject` class only, not AccountsUISettings functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `AccountsUISettings` | Rung 5 | The SDK's `AccountsUISettings.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `AccountsUISettings.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`) | Own code | What this stub's source uses |
| Exact 2 exported symbol names (1 class, 1 metaclass, 0 ivars) | Rung 5 | The names in the SDK's `AccountsUISettings.tbd` |
| Direct superclass `NSObject` of the class | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`16` bytes for the 1 class) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, methods of the class remain unknown.
The stub has the names that the Mail app imports, not the rest of the `.tbd`.
