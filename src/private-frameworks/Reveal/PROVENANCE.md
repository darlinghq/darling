# Reveal.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not Reveal UI, lookup, data detection, natural language, or translation behavior.

| Fact | Rung | Source |
|---|---|---|
| Framework name `Reveal`, `LC_ID_DYLIB` `compatibility_version 1.0.0`, `current_version 1.0.0` | Rung 5 | Reference Mach-O metadata |
| Bundle version `A` | GUESS | Standard framework layout convention (unrecorded in reference metadata) |
| Linked `LC_LOAD_DYLIB` deps (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation.framework`) | Rung 5 | Reference Mach-O load command list (minimized subset for stub scope) |
| Omitted `AppKit`, `CoreFoundation`, `DataDetectors`, `DataDetectorsCore`, `Lookup`, `NaturalLanguage`, and `TranslationUIServices` direct load deps | Rung 5 / GUESS | Presence in reference metadata (Rung 5); omission rationale for minimal stub (`GUESS`) |
| Exact 6 exported symbol names (2 Objective-C classes, 2 metaclasses, 2 version globals, 0 ivars) | Rung 5 | Reference Mach-O export metadata (names only) |
| Direct superclass `NSObject` for `RVPresenter` and `RVPresentingContext` | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` (`RVPresenter`: `40`, `RVPresentingContext`: `88`) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Types and values of `RevealVersionNumber` (`double`, `1.0`) and `RevealVersionString` (`const unsigned char[]` placeholder) | GUESS | Presence observed in Darling guest black-box probe (not dereferenced); exact types/values unknown |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of `RVPresenter` and `RVPresentingContext` remain unknown.
