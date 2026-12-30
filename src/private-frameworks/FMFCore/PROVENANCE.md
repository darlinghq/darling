# Provenance: FMFCore.framework

- **Install path**: `/System/Library/PrivateFrameworks/FMFCore.framework/Versions/A/FMFCore` (private Swift framework).
- **Clean-room sources**:
  - Exported Swift symbol list (402 symbols) from uncached dynamic linker demand analysis (rung 5).
  - Public `Foundation`, `Contacts` (`CNContact`, `CNPostalAddress`, `CNKeyDescriptor`), and `CoreLocation` (`CLLocation`, `CLPlacemark`) interfaces (rung 3), plus Darling's merged `FindMyLocate`, `FMCore`, and `FMF` frameworks.
- **Unobserved / inferred details (`GUESS`)**:
  - Internal `FMFCoreShims` header declarations (`FMSystemInfo`, `FMFFence`, and `SPMotionActivityState` raw integer cases) are clean-room shims matching the Objective-C runtime class names and Swift struct ABI (`GUESS`).
  - Preference domain / tab-info string values, default `FMFConfig` / `FMFGlobalConfig` fallback behavior, `FMFDefaultLabel` raw/localized strings, `FMFActionStatus` and `FMFRelationshipType` raw integer values, and `FMWindowStatePrefKeys` / `FMFLocationAlertTriggerType` raw strings are clean-room defaults (`GUESS`).
  - In-memory state handling in `FMFManager`, `FMImageCache`, `FMLocationShifter`, and `FMFContactsDataController` are clean-room local implementations with no remote network or daemon I/O (`GUESS`).
- **Actions**: nothing is sent to a server, so `FMFManager.perform(action:)` completes with `FMFActionStatus.error` and `NSFeatureUnsupportedError` for every action, and changes no state (a choice of this implementation, not observed behaviour).
