# NewsAds.framework, NewsAnalytics.framework, NewsEngagement.framework, NewsPersonalization.framework, NewsSubscription.framework provenance

There is no public documentation. The names come from the import records of applications that use
the frameworks. No Apple binary was inspected.

| Fact | Status |
|---|---|
| Names of the Objective-C classes | from the imported names |
| Their place in `/System/iOSSupport` | the applications import them from there |
| Objective-C superclass `NSObject`, no protocol conformances | guess |
| Objective-C methods and what the assemblies register | unknown, they are stubs that log every message that `NSObject` does not have |
| `NewsAds`, `NewsEngagement`, `NewsPersonalization`, `NewsSubscription` Swift `Assembly: TeaFoundation.BundleAssemblyType` classes | names and conformance from imported Swift symbols; empty initializers and no registered services are guesses |
| `NewsAds` `BannerAdState`, `BannerAdTraits`, `BannerAdImpressionInfo`, `BannerAdTrackerType`, `TeaSettings.SettingsBundle.ads` | type, property, and protocol method names from imported Swift symbols; enum cases, `OptionSet` representation, and bundle label/groups are guesses |
| `NewsEngagement` `TeaSettings.Settings.Engagement.Presentation.disableAllPresentations` | symbol name and `Setting<Bool>` type from imported Swift symbol; storage key and default value are guesses |
| `NewsSubscription` `TeaSettings.Settings.*`, `SettingsBundle.appLaunchUpsell`, `SettingActions.resetOverrideEntitlement`, `Presets.BundleSubscriptions.*` | symbol names and types from imported Swift symbols; storage keys, default values, action handler, and preset override values are guesses |
| Other names of the frameworks | missing |
| Dylib versions `1.0.0`, 64-bit only | guess |
