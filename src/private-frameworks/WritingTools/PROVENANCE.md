# WritingTools.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not macOS Writing Tools behavior.

| Fact | Rung | Source |
|---|---|---|
| Framework name ending in `"/WritingTools"`, `LC_ID_DYLIB` `1.0.0`/`1.0.0` | Rung 5 | Reference export trie / load command metadata |
| Bundle version `A` | GUESS | Standard framework layout convention (unrecorded in reference metadata) |
| 4 linked `LC_LOAD_DYLIB` deps (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation.framework`, `CoreFoundation.framework`) | Rung 5 | Reference load command list |
| Omitted `BaseBoard`, `TextInput`, `libswiftCore.dylib`, and 7 weak Swift dylibs (`0` `LC_LOAD_WEAK_DYLIB`) | Rung 5 / GUESS | Presence in reference metadata and `0` Swift exports (Rung 5); omission rationale for minimal stub (`GUESS`) |
| Exact 18 exported symbol names (6 Objective-C classes, 6 metaclasses, 4 `NSString * const` keys, 2 version globals, 0 ivars, 0 Swift symbols) | Rung 5 | Reference export trie (names only) |
| Direct superclass `NSObject` for all 6 classes, 4 exact `NSString * const` values (`WTWritingToolsPreservedAttributeName` is `@"WTWritingToolsPreserved"`), and presence of version globals | Rung 4 | Darling guest probe `06b` (collected in a Darling guest, not on a bare macOS host) |
| Observed LP64 `instanceSize` values (`WTAvailability`=8, `WTBSCompatibleAttributedString`=16, `WTContext`=48, `WTSession`=40, `WTSmartReplyConfiguration`=32, `WTTextSuggestion`=72) | Rung 4 | Darling guest probe `06b` (reference note only; NOT mimicked or padded in this stub) |
| `_WritingToolsVersionNumber` (`double`, `1.0`) and `_WritingToolsVersionString` (`const unsigned char[]`, `"1.0.0"`) | GUESS | Presence observed in Darling guest probe `06b`; exact reference values/format unrecorded |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, methods, properties, or protocols beyond forwarding are fabricated.
Metaclass runtime details, ivar layouts, and method/property/protocol surfaces remain unknown.
Zero static bindings do not rule out dynamic `objc_msgSend`, `NSClassFromString`, `dlopen`, or `dlsym` callers.
