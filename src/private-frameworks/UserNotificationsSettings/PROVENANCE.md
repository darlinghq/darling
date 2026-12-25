# UserNotificationsSettings.framework Clean-Room Provenance

Minimal Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility and `<darling-stub-forwarding.h>` forwarding only, not macOS notification settings or XPC service semantics.

| Fact | Rung | Source |
|---|---|---|
| Framework name, version `A`, `LC_ID_DYLIB` `1.0.0`/`1.0.0`, 6 load deps (`CoreServices`, `Foundation`, `UserNotifications`, `libobjc.A.dylib`, `libSystem.B.dylib`, `CoreFoundation`) | Rung 5 | Export trie / load command metadata |
| 46 exported symbol names (12 classes, 12 metaclasses, 12 `_OBJC_IVAR_$_UNNotificationSystemSettings.*` ivars, 8 string constants, 2 version symbols) | Rung 5 | Export trie (names only) |
| `_OBJC_CLASS_$_UNNotificationSettingsCenter` bound by `AppPredictionClient.framework` | Rung 5 | dyld bind table |
| Direct superclasses (`UNMutableNotificationSystemSettings : UNNotificationSystemSettings`, `UNNotificationSourceMuteAssertion : UNNotificationMuteAssertion`, `UNNotificationThreadsMuteAssertion : UNNotificationMuteAssertion`, other 9 `: NSObject`), 64-bit `instanceSize` values, and exact UTF-8 values of 8 string constants | Rung 4 | Clean-room guest probe (`dlopen`, Objective-C runtime class metadata, and `dlsym` string values) |
| 12 `UNNotificationSystemSettings` ivar types (`id`, 8 bytes on LP64), declaration order, ownership, nullability, and `@protected` access modifier | GUESS | Names from Rung 5; 64-bit `instanceSize` `104` (`8 + 12 * 8`) from Rung 4 |
| Omission of unexported private ivars on 8 classes whose probed 64-bit `instanceSize` exceeds their superclass size with zero exported ivars | GUESS | Private layouts are unknown; zero extra ivar symbols exported |
| Declared type of 8 string constants (`NSString * const`), preserving single vs double leading underscores and the observed value asymmetry on `_UNNotificationSourceFilterAll` and `_UNNotificationSourceFilterForwardingCapable` | GUESS | Exact values from Rung 4 probe (`dlsym` string values); declared C type unverified |
| `_UserNotificationsSettingsVersionNumber` (`const double`, `1.0`) and `_UserNotificationsSettingsVersionString` (`const unsigned char[]`, `"UserNotificationsSettings-1.0"`) | GUESS | Symbol names from Rung 5 only; exact macOS types and values unknown |
| Forwarding-stub behavior (`DarlingStubMethodSignature` / `DarlingStubForwardInvocation`, MRC) | Rung 6 | Darling contract (`src/include/darling-stub-forwarding.h`) |

Zero methods, properties, or protocols beyond forwarding are fabricated.
