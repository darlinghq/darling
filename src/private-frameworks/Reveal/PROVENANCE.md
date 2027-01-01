# Reveal.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not Reveal UI, lookup, data detection, natural language, or translation behavior.

| Fact | Rung | Source |
|---|---|---|
| Framework name `Reveal` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`) | Own code | What this stub's source uses |
| Exact 6 exported symbol names (2 Objective-C classes, 2 metaclasses, 2 version globals, 0 ivars) | Rung 5 | Exported symbol names only |
| Direct superclass `NSObject` for `RVPresenter` and `RVPresentingContext` | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` (`RVPresenter`: `40`, `RVPresentingContext`: `88`) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub) |
| Types and values of `RevealVersionNumber` (`double`, `1.0`) and `RevealVersionString` (`const unsigned char[]` placeholder) | GUESS | Presence observed in Darling guest black-box probe (not dereferenced); exact types/values unknown |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` and `errno`-preserving `forwardInvocation:` on `+` and `-`) | Rung 6 | Darling repository convention |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
Internal layout, properties, protocols, and methods of `RVPresenter` and `RVPresentingContext` remain unknown.
