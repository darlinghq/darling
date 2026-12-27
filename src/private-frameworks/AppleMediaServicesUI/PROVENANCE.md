# AppleMediaServicesUI.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 3 `NSString` constants, 3 other symbols, and minimal catch-all forwarding for 74 classes only, not AppleMediaServicesUI functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `AppleMediaServicesUI` | Rung 5 | The SDK's `AppleMediaServicesUI.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `AppleMediaServicesUI.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`), `AppKit` (superclasses `NSButton`, `NSCollectionView`, `NSCollectionViewItem`, `NSControl`, `NSImageView`, `NSScreen`, `NSStackView`, `NSTextField`, `NSTextView`, `NSView`, `NSViewController`, `NSVisualEffectView`) | Own code | What this stub's source uses |
| Exact 154 exported symbol names (74 classes, 74 metaclasses, 3 `NSString` constants, 3 other symbols, 0 ivars) | Rung 5 | The names in the SDK's `AppleMediaServicesUI.tbd`, except those named at the end |
| Values of 3 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| 3 functions without known signature (`AMSStringFromSize`, `AMSUIPaymentRemoteHostInterface`, `AMSUIPaymentViewServiceInterface`), returning `NULL` | Rung 4 for the page kind, GUESS for being functions, signatures and results | Darling guest black-box runtime probe: executable page |
| Direct superclass `NSObject` of 33 classes; `AMSUIAppearance` of 5; `AMSUIBaseMessageViewController` of 5; `AMSUICommonView` of 2; `AMSUICommonViewController` of 7; `AMSUIDynamicViewController` of 2; `AMSUIWebViewController` of 1; `NSButton` of 1; `NSCollectionView` of 1; `NSCollectionViewItem` of 1; `NSControl` of 1; `NSImageView` of 1; `NSScreen` of 1; `NSStackView` of 1; `NSTextField` of 1; `NSTextView` of 1; `NSView` of 1; `NSViewController` of 8; `NSVisualEffectView` of 1 (`include/AppleMediaServicesUI/AppleMediaServicesUI.h` declares which) | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `1392` bytes across the 67 classes that the guest had; 57 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| Forwarding-stub behavior: an unknown method is logged and returns zero, and `errno` is kept | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding are fabricated.
The guest probe saw some of the classes conform to `NSCopying`, `NSCoding` or `NSSecureCoding`; in this stub they do not.
Internal layout, properties, protocols, methods of all 74 classes, and the meaning of the 3 other symbols remain unknown. The functions return `NULL`, so a caller that expects a structure or a floating-point result gets an undefined value.
The Swift names and Swift classes of the `.tbd` are not provided, except the ones that the App Store imports for its review window (next section). No other app that was checked imports one.
`AMSUIAlertDialogTask`, `AMSUIAuthenticateTask`, `AMSUIEngagementTask`, `AMSUIMessageRequest` and `AMSUIPurchaseTask` are provided because apps import them. The runtime in the guest did not have them, so their superclass, `NSObject`, is a GUESS.
`AMSUIOnboardingFeature` and `AMSUIOnboardingViewController` are not in the `.tbd`; their names are from the imports of Podcasts, and their superclasses, `NSObject` and `NSViewController`, are a GUESS.
Not provided: `AMSUIMessageGroup`, whose superclass `IAMMessageGroup` Darling does not have, and 12 more classes that the runtime in the guest did not have. None of the apps that were checked imports one.
The subclasses of AppKit classes inherit the working methods of those classes; calls to these are not logged.

## The review window of the App Store

`swift/Review.swift` is built when Darling is built with Swift. Darling has no service that takes a review, so `ReviewCoordinator.presentReviewComposer` returns `ReviewResult.failure` with `CocoaError.featureUnsupported`, and no window is shown. It adds its Swift names to the 154 names above, and links the Swift libraries `libswiftCore`, `libswift_Concurrency` and `libswiftFoundation`.

| Fact | Source |
|---|---|
| The 10 names with their argument and result types: the initializers of `ReviewContext`, `ReviewCoordinator` and `ReviewLockupDetails`, `presentReviewComposer`, and the types | The App Store's imports, demangled |
| The classes `ReviewData` and `ReviewLockupStyle`, the properties, the cases of `ReviewResult` and their order | Names in the SDK's `AppleMediaServicesUI.tbd`; that `success` and `failure` have a labelled value follows from the form of their names; the labels `data` and `error` and the order of the cases are a GUESS |
| `AMSMediaTaskType` is a C structure or option set of 8 bytes | The kind is in the App Store's import; the size is from a guest probe that called the exported `ReviewContext` initializer with both layouts and read back the strings it had passed |
| `ReviewContext` and the other data classes derive from `NSObject` | GUESS from the `supportsSecureCoding` and `init(coder:)` names in the `.tbd`; the stub does not implement coding |
| Returning `.failure` instead of throwing | GUESS |
