# ConversationKit.framework provenance

There is no public documentation. The names come from the import records of FaceTime and Phone. Everything measured was
measured by name with public runtime functions and programs of our own on macOS 26 (x86_64, hosted runner, Mac Catalyst).

| Fact | Status |
|---|---|
| `PowerSaverManaging` is limited to classes, `PowerSaverObserver` is not | [measured](https://github.com/cristim/darling/actions/runs/52210446898) |
| `update(with:)` of `PowerSaverObserver` | from the imported names |
| `ReportSpamManager` is a Swift class without a superclass, 56 bytes large | [measured](https://github.com/cristim/darling/actions/runs/52211948496) |
| The field of `ReportSpamManager`, requirements of `PowerSaverManaging` and `SpamModelable` | guess |
| `reportFaceTimeCallSpam(call:)` reports nothing | known difference, logged |
| Text of the notification name `showAddPeople` | guess, our own |
| `RecentsListSuggestionFetcher` (`shared`, `startLoading()`) | names and signatures from demangled import records (`swift-demangle`); `final` class with no `NSObject` superclass and stub doing nothing and logging are `guess`, not yet measured on macOS 26 |
| `Features` (`shared`, `lvmEverywhereEnabled`, `isFaceTimeLaunchPageEnabled`) | names and signatures from demangled import records (`swift-demangle`); `final` class with no `NSObject` superclass and flags returning `false` are `guess`, not yet measured on macOS 26 |
| `CNKFeatures` | Objective-C class name from import records; keeping it separate from `Features` (vs `@objc(CNKFeatures)`), `NSObject` superclass, and forwarding stub behavior are `guess`, not yet measured on macOS 26 |
| `VideoStatusProviding`, `VideoStatusProvider`, `CallControlsFullScreenStatusViewing`, `CallControlsFullScreenStatusView`, `CallControlsFullScreenStatusViewModel`, `ButtonsStackViewController` | names and signatures from demangled import records (`swift-demangle`); `final`/`open` modifiers, superclasses (`NSObject`/`UIView`/`UIViewController`), class-bound protocol constraints, weak `view` property, and stub behavior doing nothing and logging are `guess`, not yet measured on macOS 26 |
| Recents list and call-item API (`ConversationLink`, `RecentOngoingConversationMetadata`, `RecentsCallHandleType`, `RecentsCallHandle`, `RecentCallRecentItemMetadata`, `RecentsCallItemType`, `ParticipantList`, `RecentsCallItem`, `LinkDetailHeader`, `WeaklyHoldable`, `HistoryItemProtocol`, `RecentCallProviderDelegate`, `RecentCallProviding`, `RecentsControllable`, `RecentCallDetailControllerFactoryProtocol`, `RecentsListViewControllerMacCatalystDelegate`, `RecentsListViewController` + `VoicemailDetailBuilding`, `DetailsViewPopoverConstants`, `CHRecentCall: SpamModelable`, `CNMutableContact.init(handle:)`, `TUVideoDeviceController.updateCurrentVideoOrientation(_:)`, 113 imported Swift symbols) | names, signatures, and protocol conformances from demangled application import records (`swift-demangle`); `CHRecentCallMediaType`/`CNKDeviceOrientation` underlying width (`NSInteger` vs 4-byte C `enum`) and values, `DetailsViewPopoverConstants` values (`16`/`320`), `WeaklyHoldable: AnyObject` vs non-class-bound protocol constraints (16B vs 40B existential layout), strong `macCatalystDelegate` storage, `recentCallsCount` default `0`, `RecentsListViewController: UIViewController` superclass and `UICollectionViewFlowLayout` layout, `RecentsCallItem` initializer behavior, and logging no-op methods are `guess`, not yet measured on macOS 26 |
| `CNMutableContact.init(handle:)` puts the handle's value into `emailAddresses` or `phoneNumbers` | guess |
| `RecentsListViewController` sidebar UI (`Recents` title, attached `UICollectionView`, `"No Recents"` empty state) | guess, Darling's own UI; known difference: `init` ignores `recentCallProvider`, `detailControllerFactory`, and `contactStore` because dispatching through unmeasured `RecentCallProviding`/`RecentsControllable` protocol witness tables crashes `FaceTime.app` |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
