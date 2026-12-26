# MediaStream.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 860.0.170`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not full MediaStream behavior.

| Fact | Rung | Source |
|---|---|---|
| Framework name ending in `"/MediaStream"`, `LC_ID_DYLIB` `1.0.0`/`860.0.170` | Rung 5 | Static Mach-O export, version, and load command metadata |
| Bundle version `A` | GUESS | Standard framework layout convention |
| 3 linked `LC_LOAD_DYLIB` deps (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation.framework`) | Rung 5 / GUESS | Subset of the 7 reference load commands (`Accounts.framework`, `CoreFoundation.framework`, `CoreMediaStream.framework`, `Foundation.framework`, `IOKit.framework`, `libSystem.B.dylib`, `libobjc.A.dylib`); omitted 4 are unused by the minimal forwarding stub |
| Exact 69 exported symbol names (21 Objective-C classes, 21 metaclasses, 17 resolved `NSString * const` constants, 2 unresolved constant candidates, 8 presence-only global/function symbols, 0 ivars) | Rung 5 | Static Mach-O export metadata (names only) |
| Direct superclass `NSObject` for all 21 classes | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Exact values of the 17 resolved `NSString * const` symbols, including `kMSCServerSideConfigurationDidChangeNotification` (`@"MSCServerSideConfigurationDidChangeNotification"`) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| LP64 `instanceSize` values observed for the 21 classes | Rung 4 | Darling guest black-box runtime probe (informational only; NOT replicated with synthetic ivars or padding) |
| 2 unresolved constant candidates (`kMSServerSideConfigurationDidChangeNotification`, `kXPCSequenceKey`) as `NULL` stub slots | Rung 5 / GUESS | Names from static metadata; Darling guest probe markers `NON_OBJC_OR_FAULT` and `TAGGED_OR_NON_OBJC`; true types and values unknown (`GUESS`) |
| 8 presence-only global/function symbols (`MSAlbumSharingInitialize`, `MSMSLocalizedString`, `MSMediaStreamInitialize`, `XPCSetLogBlocks`, `_MSASSetDaemon`, `_MSSetDaemon`, `_XPCLog`, `_XPCShouldLog`) returning `NULL`/`0` with no side effects | Rung 5 / GUESS | Names from static metadata; Darling guest probe marker `PRESENT`; true signatures and behaviors unknown (`GUESS`) |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` on `+` and `-`, `errno` save/restore around `DarlingStubForwardInvocation`) | Rung 6 | Darling repository convention and stub specification |

No Apple private headers, disassembly, decompilation, or class dumps were consulted.
Zero ivars, methods, properties, or protocols beyond forwarding are fabricated.
Internal ivar layouts, method/property/protocol surfaces, the 2 unresolved constant candidates, and the 8 function signatures/behaviors remain unknown (`GUESS`).
