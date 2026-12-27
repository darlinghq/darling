# AppleMediaServicesUI for Mac Catalyst: provenance

| What | Source |
| --- | --- |
| The 8 class names | The imports of Books and Podcasts, which link `/System/iOSSupport/System/Library/PrivateFrameworks/AppleMediaServicesUI.framework` |
| Superclass `NSObject` of `AMSUIAlertDialogTask`, `AMSUIAuthenticateTask`, `AMSUIEngagementTask`, `AMSUIMessageRequest`, `AMSUIOnboardingFeature` | The macOS framework of Darling has the same; its `PROVENANCE.md` has the sources. That it is the same here is a GUESS |
| Superclass `UIViewController` of `AMSUIDynamicViewController`, `AMSUIEngagementTaskViewController`, `AMSUIOnboardingViewController` | GUESS: the UIKit class for the AppKit class that the macOS framework has |
| Unknown messages are logged and return zero | `darling-stub-forwarding.h`, as in the macOS framework |

The other names of the framework are not provided. None of the applications that were checked imports one.
