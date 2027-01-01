# TipsCore.framework Clean-Room Provenance

The names that Apple's Tips app imports from TipsCore, the initialisers, setters, enum cases and the video, product and version getters of those types, and no others. `TipsCore.tbd` of the macOS SDK gives the names, not the behaviour.

| Fact | Source |
|---|---|
| The 27 imported symbol names | The imports of the Tips app's own executable, demangled with `swift-demangle` |
| The enum cases and its `Hashable` conformance; `TPSAssetsInfo`, `LinkedDocument` (`TPSLinkedDocument`) and `UserGuideTopic` (`TPSUserGuideTopic`) are Objective-C classes, `SupportArticle` is not; initialisers, setters and which members are final; 64-bit only | `TipsCore.tbd` |
| Left out: `init?(coder:)`, `supportsSecureCoding`, `UserGuideTopic(searchableItemUniqueIdentifier:)` and the other names of `TipsCore.tbd` | Nothing here needs them |
| `hasQueryParams` is true when every given item is in the URL | GUESS from the name |
| `TipsLog` messages go to `os.Logger`'s log, public; `logDebug` uses the debug level, which Darling records only with `OS_ACTIVITY_MODE=debug` | Own code |
| `URL.action` returns `.unknown` for every URL | GUESS |
| `appendingSupportArticleQueryParam` returns the URL unchanged | GUESS |
| `headerlessDisplayMode` is `headerlessDisplayMode=true` | GUESS |
| The content classes hold only what their caller gives them | Own code |
| Superclass `NSObject` of the Objective-C classes; text of `TPSAnalyticsLaunchTypeAppShortcuts` (its own name) | GUESS |
| Unknown messages to the Objective-C classes are logged and answer nil or zero | `<darling-stub-class.h>` |
| Bundle version `A` | The install name in `TipsCore.tbd` |
| Versions `1.0.0` | Darling's default; a known difference, `TipsCore.tbd` has current version `822.2.8` |
