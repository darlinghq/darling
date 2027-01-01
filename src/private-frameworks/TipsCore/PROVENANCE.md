# TipsCore.framework Clean-Room Provenance

The names that Apple's Tips app imports from TipsCore, and no others. No TipsCore `.tbd` was available.

| Fact | Source |
|---|---|
| The 27 symbol names, and that the getters ending in `Tj` belong to members that are not final | The imports of the Tips app's own executable, demangled with `swift-demangle` |
| `hasQueryParams` is true when every given item is in the URL | GUESS from the name |
| `TipsLog` messages go to `os.Logger`'s log, public; `logDebug` uses the info level so Darling does not drop the text | Own code |
| `URL.action` returns `.open(nil, nil, nil)` for every URL; the enum has only the case the app imports | GUESS |
| `appendingSupportArticleQueryParam` returns the URL unchanged | GUESS |
| `headerlessDisplayMode` is `headerlessDisplayMode=true` | GUESS |
| The Swift classes are empty: no initialiser, no content | Own code |
| Superclass `NSObject` of the Objective-C classes; value of `TPSAnalyticsLaunchTypeAppShortcuts` | GUESS |
| Unknown messages to the Objective-C classes are logged and answer nil or zero | `<darling-stub-class.h>` |
| Bundle version `A`, versions `1.0.0`, 64-bit only | GUESS / Darling's default |
