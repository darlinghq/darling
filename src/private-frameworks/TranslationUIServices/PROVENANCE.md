# TranslationUIServices.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not macOS runtime semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name, version `A`, `LC_ID_DYLIB` `1.0.0`/`1.0.0` | Rung 5 | Export trie / load command metadata |
| 16 exported symbol names (3 classes, 3 metaclasses, 10 string constants) | Rung 5 | Export trie (names only) |
| `_OBJC_CLASS_$_LTUITranslationViewController` bound by Notes (`Reveal.framework`) | Rung 5 | dyld bind table |
| Direct superclasses: `LTUIExtensionVendorViewController : NSServiceViewController`, `LTUISourceMeta : NSObject`, `LTUITranslationViewController : NSViewController` | Rung 4 | Clean-room guest probe (`G-batch2-consts`) |
| Exact UTF-8 values of all 10 `NSString * const` exports | Rung 4 | Clean-room guest probe (`G-batch2-consts`) |
| Forwarding-stub behaviour (`DarlingStubMethodSignature` / `DarlingStubForwardInvocation`, MRC) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

Notes:
- `PlugInKit.framework` appears in macOS `LC_LOAD_DYLIB` metadata but provides none of the 16 exports or 3 superclasses and is omitted from build dependencies.
- In Darling, `NSServiceViewController` (`ViewBridge.framework`) currently inherits from `NSObject` rather than `NSViewController`; aligning `ViewBridge` is out of scope for this minimal stub.
- No ivars, properties, or selectors beyond forwarding are invented.
