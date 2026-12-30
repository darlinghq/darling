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
| Other names of the framework, some of which FaceTime imports | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
