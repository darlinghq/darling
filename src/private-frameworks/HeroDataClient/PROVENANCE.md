# HeroDataClient.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, probed string constants, placeholder constants/C stubs, and `<darling-stub-forwarding.h>` forwarding only, not macOS Hero App prediction or XPC semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name `HeroDataClient` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`), `CoreFoundation` (the class of constant strings), `ProtocolBuffer` (superclass `PBCodable`) | Own code | What this stub's source uses, with the superclass from the guest probe |
| 35 exported symbol names (3 classes, 3 metaclasses, 15 `ATXPBHeroAppPrediction` ivars, 10 `kATX*` constants, 2 C functions, 2 version symbols) | Rung 5 | Exported symbol names only |
| Superclasses (`NSObject`, `NSObject`, `PBCodable`), probed `instanceSize` (`120`, `16`, `120` bytes, recorded as provenance only), exact UTF-8 values of 3 string constants, and probe class tags of 7 non-string `kATX*` constants | Rung 4 | Clean-room guest probe (`G-batch4-consts 05e`) |
| 15 `@protected` ivars on `ATXPBHeroAppPrediction` (`id` placeholders; types, order, sizes, offsets unknown) | GUESS | Names from Rung 5 |
| Declared type of 3 string constants (`NSString * const`) | GUESS | Probe reported constant string values only |
| 7 non-string `kATX*` constants (`const int`, value `0`) | GUESS | Probe tags (`NIL`, `TAGGED_OR_NON_OBJC`, `NON_OBJC_OR_FAULT`); zero placeholders do not represent observed non-zero macOS values |
| 2 C functions (`void *(void)`, errno-preserving `stderr` logging, returning `NULL`/`0`) | GUESS | Exported symbol names only; signatures and behavior unknown |
| Version symbols (`HeroDataClientVersionNumber` = `1.0`, `HeroDataClientVersionString` = `"HeroDataClient-1.0.0"`) | GUESS | Exported symbol names only; not probed |
| Forwarding-stub behavior (`DarlingStubMethodSignature` superclass-first fallback, `+`/`-`-tagged `NSLog` forwarding returning `nil`/`0`, MRC) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

Zero methods, properties, or protocols beyond forwarding are fabricated.
