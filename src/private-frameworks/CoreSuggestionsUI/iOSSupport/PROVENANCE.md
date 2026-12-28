# CoreSuggestionsUI for Mac Catalyst: provenance

| What | Source |
| --- | --- |
| The 2 class names | The imports of Weather, which link `/System/iOSSupport/System/Library/PrivateFrameworks/CoreSuggestionsUI.framework` |
| Superclass `NSObject` of `SGSuggestionAction` | The macOS framework of Darling has the same; its `PROVENANCE.md` has the sources. That it is the same here is a GUESS |
| Superclass `UIView` of `SGBannerView` | GUESS: the UIKit class for the AppKit class that the macOS framework has |
| Unknown messages are logged and return zero; an unknown initializer returns what `initWithFrame:` of `UIView` or `init` of `NSObject` returns | GUESS, with `darling-stub-forwarding.h` |

The other names of the framework are not provided. None of the applications that were checked imports one.
