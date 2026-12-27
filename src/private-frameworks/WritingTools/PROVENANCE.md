# WritingTools.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not macOS Writing Tools behavior.

| Fact | Rung | Source |
|---|---|---|
| Framework name `WritingTools` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`), `CoreFoundation` (the class of constant strings) | Own code | What this stub's source uses |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Exact 18 exported symbol names (6 Objective-C classes, 6 metaclasses, 4 `NSString * const` keys, 2 version globals, 0 ivars, 0 Swift symbols) | Rung 5 | Exported symbol names only |
| Direct superclass `NSObject` for all 6 classes, 4 exact `NSString * const` values (`WTWritingToolsPreservedAttributeName` is `@"WTWritingToolsPreserved"`), and presence of version globals | Rung 4 | Darling guest probe `06b` (collected in a Darling guest, not on a bare macOS host) |
| Observed LP64 `instanceSize` values (`WTAvailability`=8, `WTBSCompatibleAttributedString`=16, `WTContext`=48, `WTSession`=40, `WTSmartReplyConfiguration`=32, `WTTextSuggestion`=72) | Rung 4 | Darling guest probe `06b` (reference note only; NOT mimicked or padded in this stub) |
| `_WritingToolsVersionNumber` (`double`, `1.0`) and `_WritingToolsVersionString` (`const unsigned char[]`, `"1.0.0"`) | GUESS | Presence observed in Darling guest probe `06b`; exact reference values/format unrecorded |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, methods, properties, or protocols beyond forwarding are fabricated.
Metaclass runtime details, ivar layouts, and method/property/protocol surfaces remain unknown.
Which clients use the exports, and how, is unknown.
