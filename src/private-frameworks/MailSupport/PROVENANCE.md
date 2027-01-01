# MailSupport.framework Clean-Room Provenance

Minimal LP64 Darling forwarding-stub implementation (`version A`, `compatibility_version 1.0.0`, `current_version 1.0.0`). Provides link/load compatibility, 122 `NSString` constants, 1 other symbol, and minimal catch-all forwarding for 22 classes only, not MailSupport functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `MailSupport` | Rung 5 | The SDK's `MailSupport.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Bundle version `A` | Rung 5 | The install name in the SDK's `MailSupport.tbd` |
| Linked libraries: `libSystem` (C library), `libobjc` (class runtime, `NSObject`), `Foundation` (`NSString`, `NSInvocation`, and the class of constant strings through its re-export of `CoreFoundation`) | Own code | What this stub's source uses |
| Exact 167 exported symbol names (22 classes, 22 metaclasses, 122 `NSString` constants, 1 other symbol, 0 ivars) | Rung 5 | The names in the SDK's `MailSupport.tbd`, except those named at the end |
| Values of 117 `NSString` constants | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Text of the other 5 `NSString` constants (`MSSearchFeedbackSectionTitleInstantAnswers`, `MSSearchFeedbackSectionTitleMessages`, `MSSearchFeedbackSectionTitlePriority`, `MSSearchFeedbackSectionTitleSuggestions`, `MSSearchFeedbackSectionTitleTopHits`) | Own text | A user may see these titles, so the stub does not repeat the text of macOS |
| 1 function without known signature (`MSUserNotificationsLog`), returning `NULL` | Rung 4 for the page kind, GUESS for being a function, signature and result | Darling guest black-box runtime probe: executable page |
| Direct superclass `NSObject` of 14 classes; `MSFlagChangeTriageAction` derives from `MSTriageAction`, `MSFlagTriageAction` derives from `MSFlagChangeTriageAction`, `MSJunkTriageAction` derives from `MSMoveTriageAction`, `MSMoveTriageAction` derives from `MSTriageAction`, `MSReadTriageAction` derives from `MSFlagChangeTriageAction`, `MSRemoveFollowUpTriageAction` derives from `MSTriageAction`, `MSRestoreModelCategoryForAllMessagesTriageAction` derives from `MSTriageAction`, `MSSenderBlockingTriageAction` derives from `MSTriageAction` | Rung 4 | Darling guest black-box runtime probe (collected in a Darling guest) |
| Observed LP64 `instanceSize` values (`8` to `136` bytes across the 22 classes; 16 classes exceed `8` bytes) | Rung 4 | Darling guest black-box runtime probe (reference note only; NOT mimicked or padded in this stub; zero-ivar `8`-byte layout is `GUESS`) |
| `+[MSWebKitWebViewConfigurationFactory commonWebViewConfiguration]` returns a new `WKWebViewConfiguration` | Rung 4 for the name, GUESS for the result | A message that Mail sends in a Darling guest; WebKit then raises when Mail makes a `WKWebView` from nil. Which settings macOS changes is not known |
| `+[MSCustomProtocolURLSchemeHandler sharedHandler]` returns a shared handler; `webView:startURLSchemeTask:` fails tasks with `NSURLErrorUnsupportedURL` and `webView:stopURLSchemeTask:` is a no-op | Rung 4 for `sharedHandler`, GUESS for the rest | Mail sends `+[MSCustomProtocolURLSchemeHandler sharedHandler]` during compose in a Darling guest; scheme-handler protocol methods fail cleanly without linking WebKit |
| `+[MSRichLinkGenerator linkGenerator]` returns a shared `MSRichLinkGenerator` | Rung 4 for the name, GUESS for the result | Mail sends `+[MSRichLinkGenerator linkGenerator]` during compose in a Darling guest |
| `MSUserNotificationCenterAnalyticsLogger`: `initWithCoreAnalyticsCollector:` stores the collector (`coreAnalyticsCollector`), and `setGeneratedSummarySupported:` / `isGeneratedSummarySupported` store a `BOOL` flag | Rung 4 for `initWithCoreAnalyticsCollector:` and `setGeneratedSummarySupported:`, GUESS for the rest | Mail sends `initWithCoreAnalyticsCollector:` and `setGeneratedSummarySupported:` during startup in a Darling guest |
| Forwarding-stub behavior: an unknown method is logged and returns zero and keeps `errno`; an unknown initializer returns what `[super init]` returns | Rung 6 / GUESS | Darling repository convention (`<darling-stub-forwarding.h>`) |

Zero ivars, properties, protocols, or methods beyond forwarding and the methods above are fabricated.
The guest probe saw `MSAttachmentInfo` conform to `NSCoding` and `NSSecureCoding`; in this stub it does not.
Internal layout, properties, protocols, methods of all 22 classes (except the methods above), and the meaning of the other symbol remain unknown. The functions return `NULL`, so a caller that expects a floating-point result gets an undefined value.
The stub has the names that the Mail app imports, the superclasses of its classes, and `MSAttachmentInfo`, from which the class `MUIAttachmentInfo` of MailUI derives, not the rest of the `.tbd`. `MSSearchFeedbackProxy` and the five `MSSearchFeedbackSectionTitle` constants are not in the `.tbd`; their names come from the imports of the app, and the guest had them.

## Swift: `MailFeatureFlag`

`swift/MailFeatureFlag.swift` is built when Darling is built with Swift. It adds 13 Swift names to the 167 names above, and links `libswiftCore`.

| Fact | Rung | Source |
|---|---|---|
| Names: the enumeration, its cases `quickReply` and `dropToChangeCategories`, and `isEnabled` | Rung 5 | The imports of the Mail app. All but `dropToChangeCategories` are also in the SDK's `MailSupport.tbd` |
| `isEnabled` is false for both | Own choice | Darling has neither feature. The values on macOS were not looked at |
| Left out: the other cases, `domain`, `feature`, `isGenerativeFeatureEnabled` and the conformance to `FeatureFlagsKey` | Rung 5 | The SDK's `MailSupport.tbd`; Mail does not import them |
