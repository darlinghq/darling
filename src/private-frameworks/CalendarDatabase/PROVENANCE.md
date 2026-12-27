# CalendarDatabase.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 3 `NSString` constants, 2 other symbols, and minimal catch-all forwarding for 1 `NSObject` class only, not CalendarDatabase functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `CalendarDatabase` | Rung 5 | The SDK's `CalendarDatabase.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `CalendarDatabase.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`) | Own code | What this stub's source uses |
| Exact 7 exported symbol names (1 class, 1 metaclass, 3 `NSString` constants, 2 other symbols, 0 ivars) | Rung 5 | The names in the SDK's `CalendarDatabase.tbd`, except those named at the end |
| Values of 3 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| 2 placeholder data symbols (`kDefaultLocalStoreFlags`, `kDefaultLocalStoreFlags2`) | Rung 4 for the page kind, GUESS for being data (where the page is executable), type and value | Darling guest black-box runtime probe: a data page without a string, or an executable page, which also holds constants, and a name that reads like a constant's. The placeholders are zero unless the end of this file says otherwise |
| Direct superclass `NSObject` of the class | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`16` bytes for the 1 class) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, methods of the class, and the meaning of the 2 other symbols remain unknown.
A guest probe read `kDefaultLocalStoreFlags` as 0x10000001 and `kDefaultLocalStoreFlags2` as 0x8082, as 32-bit integers.
Only the six names that Calendar imports are here. Left out are the other 41 classes, 504 string constants, 2,489 other symbols and 17 instance variable offsets of the `.tbd`; no app that was checked imports them.
