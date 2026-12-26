# TranslationUIServices.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not macOS runtime semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name `TranslationUIServices` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`), `CoreFoundation` (the class of constant strings), `AppKit` (superclass `NSViewController`), `ViewBridge` (superclass `NSServiceViewController`) | Own code | What this stub's source uses, with the superclasses from the guest probe |
| 16 exported symbol names (3 classes, 3 metaclasses, 10 string constants) | Rung 5 | Exported symbol names only |
| Direct superclasses: `LTUIExtensionVendorViewController : NSServiceViewController`, `LTUISourceMeta : NSObject`, `LTUITranslationViewController : NSViewController` | Rung 4 | Clean-room guest probe (`G-batch2-consts`) |
| Exact UTF-8 values of all 10 `NSString * const` exports | Rung 4 | Clean-room guest probe (`G-batch2-consts`) |
| Forwarding-stub behaviour (`DarlingStubMethodSignature` / `DarlingStubForwardInvocation`, MRC) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

Notes:
- In Darling, `NSServiceViewController` (`ViewBridge.framework`) currently inherits from `NSObject` rather than `NSViewController`; aligning `ViewBridge` is out of scope for this minimal stub.
- No ivars, properties, or selectors beyond forwarding are invented.
