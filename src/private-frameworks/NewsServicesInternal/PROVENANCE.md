# NewsServicesInternal.framework provenance

There is no public documentation. The names come from the import records of applications that use the framework.
Behavior was observed with `dlsym`, public types and the public Objective-C runtime on macOS 26.7.3 (x86_64, hosted
runner):
[run 52069755725](https://github.com/cristim/darling/actions/runs/52069755725),
[run 52069863918](https://github.com/cristim/darling/actions/runs/52069863918),
[run 52070887191](https://github.com/cristim/darling/actions/runs/52070887191).

| Fact | Status |
|---|---|
| Names and superclasses of the classes | from the imported names, measured |
| Methods of the classes | unknown, they are stubs that log every message that their superclass does not have, except for the next row |
| `NSSUserDefaultsDataDestructionItem` `-initWithUserDefaults:domainName:stickyKeys:` | selector name observed at runtime; it keeps its arguments, guessed from the name |
| `UIApplication` `-key_window` | selector name observed at runtime; its framework on macOS is unknown, and that it is the key window is a guess |
| Texts of `NSSHTTPSURLScheme`, `NSSHTTPURLScheme`, `NSSNewsForYouPathComponent`, `NSSNewsHistoryComponent`, `NSSNewsNotificationsPathComponent`, `NSSNewsSavedComponent`, `NSSNewsTagWidgetBundleID`, `NSSNewsTagWidgetKind`, `NSSNewsTodayWidgetBundleID`, `NSSNewsTodayWidgetKind`, `NSSOpenedFromPathComponent`, `NSSSectionPathComponent`, `NSSSecurityApplicationGroupIdentifier`, `NSSSpotlightFeedDomainIdentifier` | guessed; macOS only told that the guesses are equal, [run 52069863918](https://github.com/cristim/darling/actions/runs/52069863918) |
| Texts of `NSSNewsFavoritePickerComponent`, `NSSNewsWidgetNewsModeCampaignID`, `NSSNotificationAttachmentPublisherLogoCompactKey`, `NSSNotificationAttachmentPublisherLogoKey`, `NSSNotificationAttachmentThumbnailKey`, `NSSSafariSearchCampaignID`, `NSSSpotlightArticleDomainIdentifier` | unknown, 15 and 4 and 31 and 24 and 20 and 4 and 30 characters. They are not equal to our guesses, so here they are the names of the constants |
| `NSSDestroyUserDefaultsDataWithItems` | not called on macOS, as it deletes data. That it does, its argument and that it has no result are guesses from the name |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
