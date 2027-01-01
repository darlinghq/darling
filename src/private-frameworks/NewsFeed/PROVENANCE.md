# NewsFeed.framework provenance

There is no public documentation. The names come from the import records of applications that use
the framework. No Apple binary was inspected.

| Fact | Status |
|---|---|
| Names of the types, their initializers, methods, and conformances | from the imported names |
| Its place in `/System/iOSSupport` | the applications import it from there |
| Built with library evolution | inferred from the imported `FeedItemDismissalStorageType.clear()` dispatch thunk (`FTj`); same-module concrete conformances (`SportsLiveActivityManager`, `SavedArticleOptionsProvider`) still export their witness tables (`AAWP`) |
| Services that `CookingAssembly` and `Assembly` register | unknown, none: guess |
| Contents of `BundleSession`, `SavedArticleOptionsProvider`, and `AppActivationURLHandler` | unknown, empty: guess |
| Requirements of `BundleSessionManagerType`, `BundleSubscriptionDetectionManagerType`, `SportsLiveActivityManagerType`, `HeadlineServiceType`, `ShareLinkProviderType`, `ArticleOptionsProviderType`, `OpenArticleIntentNavigatorType`, and that they are not class-bound | unknown: guess |
| `FeedItemDismissalStorageType.clear()` | requirement from imported dispatch thunk |
| `FeedAutoRefreshStrategy` cases (`never`, `onAppear`, `periodic`) | raw `String` `Settable` conformance from imported symbols; case names are guesses |
| `OpenArticleIntent` | `AppIntent` conformance from imported symbol; title text and no-op `perform()` are guesses |
| `Double.millisecondsUntilCurrentMediaTime()` | `(CACurrentMediaTime() - self) * 1000.0`, inferred from the name |
| `DispatchQueue.global(qualityOfService:)` | maps `Foundation.QualityOfService` to `DispatchQoS.QoSClass` |
| `UIColor.init(hex:)` | parses `#RGB`, `#RGBA`, `#RRGGBB`, and `#RRGGBBAA` with optional `#`, falling back to opaque black on malformed input (guess) |
| `Settings.NewsFeedModule.*` storage keys and defaults | guess |
| `AppAnalytics.Tracker : TeaUI.CommandTracker` conformance | deferred until `TeaUI.CommandTracker` lands on `master` |
| `NEAssembly` | superclass `NSObject` is a guess; methods unknown, a stub that logs them |
| Other names of the framework | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
