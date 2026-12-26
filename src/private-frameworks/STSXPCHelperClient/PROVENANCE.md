# STSXPCHelperClient.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not Apple STSXPCHelperClient behavior.

| Fact | Rung | Source |
|---|---|---|
| Framework name `STSXPCHelperClient.framework`, `LC_ID_DYLIB` `1.0.0`/`1.0.0` | Rung 5 | Static Mach-O metadata |
| Bundle version `A` | GUESS | Standard framework layout convention |
| 3 linked deps (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation.framework`); omitted `CBORLibrary`, `CoreFoundation`, `Security`, and `libMobileGestalt.dylib` | Rung 5 / GUESS | 7 load deps listed in static Mach-O metadata (Rung 5); minimal stub omits unused deps (`GUESS`) |
| Exact 35 exported symbol names (12 Objective-C classes, 12 metaclasses, 8 string constants, 3 `*ErrorDescriptions` globals, 0 ivars) | Rung 5 | Static Mach-O metadata (names only) |
| Direct superclass hierarchy (`STSCHAlternativeCarrier` parent of `STSCHBluetoothAlternativeCarrier`, `STSCHNfcAlternativeCarrier`, and `STSCHWiFiAwareAlternativeCarrier`; remaining 9 inherit from `NSObject`) | Rung 4 | Darling guest black-box runtime probe (observed in a Darling guest, not an independent macOS host observation) |
| Observed LP64 `instanceSize` values (reference note only; not mimicked or padded in this stub) | Rung 4 | Darling guest black-box runtime probe |
| 8 exact string constant values (preserving `XCP` spelling in `_STS_XCPHELPER_*`, `XPC` in `@"STSXPCHelperErrorDomain"`, `@"WifiDomain"`, `@"endpointIdentifier"`, `@"ProtocolVersion"`, and `@"sharedSecret"`) | Rung 4 | Darling guest black-box runtime probe |
| `NSString * const` type for the 8 string constant exports | GUESS | Probe reported `CONST` bindings without distinguishing `NSString * const` from `CFStringRef` |
| `_STSBluetoothErrorDescriptions`, `_STSWifiErrorDescriptions`, `_STSXPCHelperErrorDescriptions` as C stubs returning `NULL` with zero logging or side effects | GUESS | Only symbol presence was observed in the Darling guest probe; real kind (function vs data), signature, and contents remain unknown |
| Forwarding-stub behavior (`<darling-stub-forwarding.h>`, MRC, superclass-first `methodSignatureForSelector:` on `+` and `-`, `errno` save/restore around `DarlingStubForwardInvocation`) | Rung 6 | Darling repository convention and stub forwarding contract |

Zero ivars, methods, properties, protocols, or error description tables beyond forwarding and the 3 minimal `NULL`-returning stubs are fabricated.
