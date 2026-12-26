# ContactsDonation.framework Clean-Room Provenance

Minimal Darling forwarding stub for `ContactsDonation.framework` (version `A`, `compatibility_version 1.0.0`, `current_version 0.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding with `errno` preservation, not real contacts donation behavior.

| Fact | Rung | Source |
| --- | --- | --- |
| `LC_ID_DYLIB` versions (`compatibility_version 1.0.0`, `current_version 0.0.0`) | Rung 5 | Reference Mach-O metadata (`metadata.txt`) |
| Minimal link dependencies (`Foundation.framework`, `libobjc.A.dylib`, `libSystem.B.dylib`) via `-Wl,-no_implicit_dylibs` | Rung 6 / Rung 5 | Darling stub convention; `NSExtensionContext` is exported by Darling `Foundation.framework` |
| Omitted load dependencies (`Contacts.framework`, `ContactsFoundation.framework`, `CoreFoundation.framework`, `CoreTelephony.framework`) | Rung 5 / GUESS | Listed in reference metadata; omitted because the forwarding stub makes no calls into them |
| Exact `110` LP64 exported symbol names (`31` classes, `31` metaclasses, `5` `CNDonationOrigin` ivars, `39` string constants, `4` presence-only globals) | Rung 5 | Reference Mach-O export metadata (`metadata.txt`, names only) |
| `i386` ObjC1 fragile-runtime exports (`74` symbols in compiled `i386` object: `31` `.objc_class_name_*`, `39` string constants, `4` globals; zero `_OBJC_IVAR_$` and zero `_OBJC_METACLASS_$_` symbols) | Rung 6 | Verified by `llvm-nm -gU` on compiled `i386` object (ObjC1 ABI differs from ObjC2 LP64) |
| Superclass hierarchy for all `31` classes (`22` direct `NSObject`, `CNMutableDonationOrigin` -> `CNDonationOrigin`, `5` `CNDonationValue` subclasses, `NSExtensionContext` -> `_CNDExtensionContext` -> `_CNDHostExtensionContext`/`_CNDRemoteExtensionContext`) | Rung 4 | Black-box probe run in a Darling guest (not macOS) |
| Observed LP64 `instanceSize` values for all `31` classes (matching `48` for `CNDonationOrigin` and `CNMutableDonationOrigin` only; no synthetic padding added to other classes) | Rung 4 | Black-box probe run in a Darling guest (not macOS) |
| `5` `@public void *` ivars on `CNDonationOrigin` (`_bundleIdentifier`, `_clusterIdentifier`, `_donationDate`, `_donationIdentifier`, `_expirationDate`) | Rung 5 / GUESS | Names from reference metadata; `void *` types are `GUESS`, mirroring `InertiaCam.framework` |
| Exact values of all `39` `NSString * const` constants (including both `CNDDonationsEnabledNotificationName` and `CNDDonationsEnabledPreferencesKey` equal to `"CNDDonationsEnabledPreferencesKey"`) | Rung 4 | Black-box probe run in a Darling guest (not macOS) |
| `CNDSIMCardItemIdentifierTransform`, `CNDSIMCardItemValueTransform`, `ContactsDonationVersionNumber`, `ContactsDonationVersionString` (`NULL`, `NULL`, `0.0`, empty `{ 0 }`) | Rung 5 / Rung 4 / GUESS | Presence confirmed by metadata and Darling guest probe; exact types, signatures, and values are `GUESS` |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, `errno` save/restore around `DarlingStubForwardInvocation`) | Rung 6 | Darling repository convention |

No disassembly, decompilation, class dumps, or restricted Apple source were used. Methods, properties, protocols, ivar offsets, and ObjC type encodings remain unknown.
