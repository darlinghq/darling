# ReminderKitInternal.framework Provenance (Wave 1A)

- **Origin**: Clean-room Darling implementation of `ReminderKitInternal.framework` Wave 1A.
- **Inputs**: Required dynamic symbol names observed from missing symbol link/load demand (`_rdi_os_crash` plus 358 Swift ABI symbols). No disassembly, decompilation, Apple SDK headers, or `.swiftinterface` files were inspected.
- **Behavior**: Standard Swift/Foundation/Combine semantics for `Promise`, `DeferredPromise`, `OrderedSet`, `InitiallyEmptyCurrentValueSubject`, `Publisher` helpers, `REMNavigationSpecifier` / `REMiCloudSharedItemSpecifier` URL round-tripping, `REMHashtagLabelSpecifier` / `REMHashtagLabelCollection` set algebra, `REMAsyncOperationManager` single-flight execution, `REMGroceryLanguage` / `REMGroceryDummyModel`, `REMFeatureFlags`, `REMTimeOfDay`, `RDUserNotificationType`, and standard library / Foundation / CoreLocation / Accounts / ReminderKit extensions.
- **Header additions**: `REMLocalizedTimeOfDay` and `REMErrorCode` plain C enum typedefs added to `src/private-frameworks/ReminderKit/include/ReminderKit/ReminderKit.h` (compile-time only, zero ABI change to `ReminderKit.dylib`).
- **License**: GPL-3.0-only.
