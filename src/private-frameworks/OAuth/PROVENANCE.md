# OAuth.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 25.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not macOS OAuth 1.0 signing or credential semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name, version `A`, `LC_ID_DYLIB` `1.0.0`/`25.0.0`, 4 load deps (`Foundation`, `libobjc.A.dylib`, `libSystem.B.dylib`, `CoreFoundation`) | Rung 5 | Export trie / load command metadata |
| 22 exported symbol names (4 classes, 4 metaclasses, 6 `_OBJC_IVAR_$_*` ivars, 7 string constants, `_oauth_version`) | Rung 5 | Export trie (names only) |
| `_OBJC_CLASS_$_OACredential` and `_OBJC_CLASS_$_OAURLRequestSigner` bound by `AccountsDaemon.framework`; `_OBJC_CLASS_$_OAURLRequestSigner` only bound by `Social.framework` | Rung 5 | dyld bind table |
| Direct superclass `NSObject`, 64-bit `instanceSize` (`40`, `8`, `8`, `24`), and exact UTF-8 values of 7 string constants | Rung 4 | Clean-room guest probe (`dlopen`, Objective-C runtime class metadata, and `dlsym` string values) |
| Ivar types (`id`), declaration order, ownership, nullability, and `@protected` access modifier | GUESS | Names from Rung 5; 64-bit slot budget from Rung 4 |
| Declared type of 7 string constants (`NSString * const`) | GUESS | Probe reported `CONST` and quoted values only |
| `_oauth_version` (`const double`, value `0.0`) | GUESS | Symbol name from Rung 5 only; revisit if bound or called |
| Forwarding-stub behavior (`DarlingStubMethodSignature` / `DarlingStubForwardInvocation`, MRC) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

Zero methods, properties, or protocols beyond forwarding are fabricated.
