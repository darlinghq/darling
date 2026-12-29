# OAuth.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not macOS OAuth 1.0 signing or credential semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name `OAuth` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`), `CoreFoundation` (the class of constant strings) | Own code | What this stub's source uses |
| 22 exported symbol names (4 classes, 4 metaclasses, 6 `_OBJC_IVAR_$_*` ivars, 7 string constants, `_oauth_version`) | Rung 5 | Exported symbol names only |
| Direct superclass `NSObject`, 64-bit `instanceSize` (`40`, `8`, `8`, `24`), and exact UTF-8 values of 7 string constants | Rung 4 | Clean-room guest probe (`dlopen`, Objective-C runtime class metadata, and `dlsym` string values) |
| Ivar types (`id`), declaration order, ownership, nullability, and `@protected` access modifier | GUESS | Names from Rung 5; 64-bit slot budget from Rung 4 |
| Declared type of 7 string constants (`NSString * const`) | GUESS | Probe reported `CONST` and quoted values only |
| `_oauth_version` (`const double`, value `0.0`) | GUESS | Symbol name from Rung 5 only; revisit if bound or called |
| Forwarding-stub behavior (`DarlingStubMethodSignature` / `DarlingStubForwardInvocation`, MRC) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

Zero methods, properties, or protocols beyond forwarding are fabricated.
