# IMAP.framework Clean-Room Provenance

Minimal LP64 Darling implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 1 `NSString` constant, catch-all forwarding for 2 classes, and `+[IMAPFramework setUserAgent:]` / `userAgent`.

| Fact | Rung | Source |
|---|---|---|
| Framework name `IMAP` | Rung 5 | The SDK's `IMAP.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `IMAP.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`), `MailCore` (superclass `MCConnection`) | Own code | What this stub's source uses |
| Exact 5 exported symbol names (2 classes, 2 metaclasses, 1 `NSString` constant, 0 ivars) | Rung 5 | The names in the SDK's `IMAP.tbd` |
| Value of 1 `NSString` constant | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Direct superclass `NSObject` of 1 class; `MCConnection` of 1 (`include/IMAP/IMAP.h` declares which) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `280` bytes across the 2 classes; 1 class exceeds `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |
| `+[IMAPFramework setUserAgent:]` and `+[IMAPFramework userAgent]` | Rung 4 for `setUserAgent:`; `GUESS` for associated-object class storage and `userAgent` accessor | Observed missing during Mail startup/compose in a Darling guest |

Zero ivars are added; beyond forwarding, only `+[IMAPFramework setUserAgent:]` and `+[IMAPFramework userAgent]` are implemented.
Internal layout, properties, protocols, methods of all 2 classes remain unknown.
The stub has the names that the Mail app imports, not the rest of the `.tbd`.
