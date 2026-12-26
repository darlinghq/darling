# ToneLibrary.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`compatibility_version 1.0.0`, `current_version 1.0.0`, bundle version `A` marked `GUESS`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not macOS alert playback, haptics, tone management, preferences, or XPC daemon semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name, `LC_ID_DYLIB` `1.0.0`/`1.0.0`, 8 upstream `LC_LOAD_DYLIB` deps (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation`, `CoreFoundation`, `AudioToolbox`, `SoftLinking`, `AVFoundation`, `IOKit`) | Rung 5 | Export trie / load command metadata |
| Bundle version letter `A` | GUESS | Darling stub packaging convention; not recorded in Rung 5 metadata |
| Stub links 4 core deps (`libSystem.B.dylib`, `libobjc.A.dylib`, `Foundation`, `CoreFoundation`) and omits `AudioToolbox`, `SoftLinking`, `AVFoundation`, `IOKit` | GUESS | Minimal forwarding-stub scope only; real macOS dependency call sites unknown |
| 165 exported symbol names (29 classes, 29 metaclasses, 0 `_OBJC_IVAR_$_*`, 90 `NSString * const` constants, 2 `kSystemSoundID_*` constants, 15 unprobed C/data exports; no `ToneLibraryVersionNumber` or `ToneLibraryVersionString`) | Rung 5 | Export trie (names only) |
| 5 static client bindings: `ActivityKit` (`_OBJC_CLASS_$_TLAlertConfiguration`), `IMDPersistence` (`_OBJC_CLASS_$_TLToneManager`, `_TLToneIdentifierNone`), `PhotoLibraryServices` (`_TLAlertTopicPhotosNotificationMemory`, `_TLAlertTopicPhotosNotificationSharingPost`) | Rung 5 | dyld bind table |
| Direct superclass `NSObject` for all 29 classes (LP64 `instanceSize` not emulated) and verbatim values of all 90 `NSString * const` exports | Rung 4 | Clean-room guest probe (`dlopen`, Objective-C runtime metadata, and `dlsym` string values) |
| `_kSystemSoundID_InvalidTone` (`4294967295` / `0xffffffffU`) and `_kSystemSoundID_NoneTone` (`0U`) exported as `const uint32_t` | Rung 4 | Darling guest 32-bit value probe (`dlsym` read); exact type/width/signedness not verified |
| 15 unprobed C/data exports (`NSStringFromTLAlert*`, `TLAlert*FromString`, `TLLocalized*`, `TLLog*`, `_TLAlert*GetHumanReadableDescription`, `_TLAlertTypeValidateConsistencyOfEnumeration`) emitted as errno-preserving, `stderr`-logging C stubs returning `NULL` | GUESS | Export trie names only; symbol kind (especially `TLLog*`), parameter lists, variadic conventions, and return types unknown |
| Forwarding-stub behavior (`DarlingStubMethodSignature` / `DarlingStubForwardInvocation`, MRC `-fno-objc-arc`, `[super methodSignatureForSelector:]` first) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

NOT VERIFIED: real macOS `ToneLibrary.framework` behavior, runtime semantics, method signatures, ivar layouts, enum types and values, `kSystemSoundID_*` exact C type/width/signedness, the 15 unprobed C/data export signatures and kinds, audio playback, haptics, notifications, preferences, and XPC daemon IPC are NOT VERIFIED. Zero ivars, methods, properties, or protocols beyond forwarding are fabricated.
