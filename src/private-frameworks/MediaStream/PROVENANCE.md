# MediaStream.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not full MediaStream behavior.

| Fact | Rung | Source |
|---|---|---|
| Framework name `MediaStream` | Rung 5 | The image whose exported symbol names are listed below |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | GUESS | Standard framework layout convention |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime), `Foundation` (`NSObject`, `NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`) | Own code | What this stub's source uses |
| Exact 69 exported symbol names (21 Objective-C classes, 21 metaclasses, 17 resolved `NSString * const` constants, 2 unresolved constant candidates, 8 presence-only global/function symbols, 0 ivars) | Rung 5 | Exported symbol names only |
| Direct superclass `NSObject` for all 21 classes | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Exact values of the 17 resolved `NSString * const` symbols, including `kMSCServerSideConfigurationDidChangeNotification` (`@"MSCServerSideConfigurationDidChangeNotification"`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| LP64 `instanceSize` values observed for the 21 classes | Rung 4 | Darling guest black-box runtime probe (informational only; NOT replicated with synthetic ivars or padding) |
| 2 unresolved constant candidates (`kMSServerSideConfigurationDidChangeNotification`, `kXPCSequenceKey`) as `NULL` stub slots | Rung 5 / GUESS | Exported symbol names; Darling guest probe markers `NON_OBJC_OR_FAULT` and `TAGGED_OR_NON_OBJC`; true types and values unknown (`GUESS`) |
| 8 presence-only global/function symbols (`MSAlbumSharingInitialize`, `MSMSLocalizedString`, `MSMediaStreamInitialize`, `XPCSetLogBlocks`, `_MSASSetDaemon`, `_MSSetDaemon`, `_XPCLog`, `_XPCShouldLog`) returning `NULL`/`0` with no side effects | Rung 5 / GUESS | Exported symbol names; Darling guest probe marker `PRESENT`; true signatures and behaviors unknown (`GUESS`) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` on `+` and `-`, `errno` save/restore around `DarlingStubForwardInvocation`) | Rung 6 | Darling repository convention and stub specification |

No Apple private headers, disassembly, decompilation, or class dumps were consulted.
Zero ivars, methods, properties, or protocols beyond forwarding are fabricated.
Internal ivar layouts, method/property/protocol surfaces, the 2 unresolved constant candidates, and the 8 function signatures/behaviors remain unknown (`GUESS`).
