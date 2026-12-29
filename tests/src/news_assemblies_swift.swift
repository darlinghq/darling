// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Exercises the Swift APIs of NewsAds, NewsEngagement, NewsPersonalization,
// and NewsSubscription, and verifies all 44 mangled Swift symbols via dlsym.

import CoreGraphics
import Darwin
import Foundation
import NewsAds
import NewsEngagement
import NewsPersonalization
import NewsSubscription
import TeaFoundation
import TeaSettings

var failures = 0

func expect(_ condition: Bool, _ message: String) {
	if !condition {
		fputs("FAIL: \(message)\n", stderr)
		failures += 1
	}
}

func checkSymbols(path: String, symbols: [String]) {
	guard let handle = dlopen(path, RTLD_NOW) else {
		let err = dlerror().map { String(cString: $0) } ?? "unknown error"
		expect(false, "dlopen \(path): \(err)")
		return
	}
	defer { dlclose(handle) }
	for sym in symbols {
		let name = sym.hasPrefix("_") ? String(sym.dropFirst()) : sym
		expect(dlsym(handle, name) != nil, "\(path) exports \(sym)")
	}
}

let iOSPriv = "/System/iOSSupport/System/Library/PrivateFrameworks"

checkSymbols(
	path: "\(iOSPriv)/NewsAds.framework/Versions/A/NewsAds",
	symbols: [
		"_$s11TeaSettings0B6BundleV7NewsAdsE3adsACvgZ",
		"_$s7NewsAds13BannerAdStateOMa",
		"_$s7NewsAds14BannerAdTraitsVMa",
		"_$s7NewsAds19BannerAdTrackerTypeMp",
		"_$s7NewsAds19BannerAdTrackerTypeP05trackcD10Impression4infoyAA0cdH4InfoV_tFTq",
		"_$s7NewsAds22BannerAdImpressionInfoV06bannerD5StateAA0cdH0Ovg",
		"_$s7NewsAds22BannerAdImpressionInfoV19placementIdentifierSSvg",
		"_$s7NewsAds22BannerAdImpressionInfoV4date10Foundation4DateVvg",
		"_$s7NewsAds22BannerAdImpressionInfoV5frameSo6CGRectVvg",
		"_$s7NewsAds22BannerAdImpressionInfoV6traitsAA0cD6TraitsVvg",
		"_$s7NewsAds22BannerAdImpressionInfoV8durationSdvg",
		"_$s7NewsAds22BannerAdImpressionInfoVMa",
		"_$s7NewsAds22BannerAdImpressionInfoVMn",
		"_$s7NewsAds8AssemblyC13TeaFoundation06BundleC4TypeAAMc",
		"_$s7NewsAds8AssemblyCMa",
	]
)

checkSymbols(
	path: "\(iOSPriv)/NewsEngagement.framework/Versions/A/NewsEngagement",
	symbols: [
		"_$s11TeaSettings0B0C14NewsEngagementE0D0V12PresentationV23disableAllPresentationsAA7SettingCySbGvgZ",
		"_$s14NewsEngagement8AssemblyC13TeaFoundation06BundleC4TypeAAMc",
		"_$s14NewsEngagement8AssemblyCMa",
	]
)

checkSymbols(
	path: "\(iOSPriv)/NewsPersonalization.framework/Versions/A/NewsPersonalization",
	symbols: [
		"_$s19NewsPersonalization8AssemblyC13TeaFoundation06BundleC4TypeAAMc",
		"_$s19NewsPersonalization8AssemblyCMa",
	]
)

checkSymbols(
	path: "\(iOSPriv)/NewsSubscription.framework/Versions/A/NewsSubscription",
	symbols: [
		"_$s11TeaSettings0B0C16NewsSubscriptionE12AccessChecksV08simulateE12ToEverythingAA7SettingCySbGvgZ",
		"_$s11TeaSettings0B0C16NewsSubscriptionE12EntitlementsV19simulateAmplifyUserAA7SettingCySbGvgZ",
		"_$s11TeaSettings0B0C16NewsSubscriptionE12EntitlementsV19trialPeriodOverrideAA7SettingCySbGvgZ",
		"_$s11TeaSettings0B0C16NewsSubscriptionE12EntitlementsV20entitlementsOverrideAA7SettingCySSGvgZ",
		"_$s11TeaSettings0B0C16NewsSubscriptionE12EntitlementsV20simulateFamilyMemberAA7SettingCySbGvgZ",
		"_$s11TeaSettings0B0C16NewsSubscriptionE12EntitlementsV22simulateServicesBundleAA7SettingCySbGvgZ",
		"_$s11TeaSettings0B0C16NewsSubscriptionE12EntitlementsV26entitlementsResultOverrideAA7SettingCySiGvgZ",
		"_$s11TeaSettings0B0C16NewsSubscriptionE12EntitlementsV28cacheRecoveryAttemptDurationAA7SettingCySiGvgZ",
		"_$s11TeaSettings0B0C16NewsSubscriptionE12EntitlementsV31simulateEntitlementCacheExpiredAA7SettingCySbGvgZ",
		"_$s11TeaSettings0B0C16NewsSubscriptionE12PurchaseFlowV08simulateeF0AA7SettingCySbGvgZ",
		"_$s11TeaSettings0B0C16NewsSubscriptionE18PaidBundleViaOfferV22mastheadPaywallEnabledAA7SettingCyAA12FeatureStateOGvgZ",
		"_$s11TeaSettings0B0C16NewsSubscriptionE19BundleSubscriptionsV23entitlementsGracePeriodAA7SettingCySiGvgZ",
		"_$s11TeaSettings0B0C16NewsSubscriptionE9AppLaunchV025showPersonalizedAdsOnNextF0AA7SettingCySbGvgZ",
		"_$s11TeaSettings0B0C16NewsSubscriptionE9AppLaunchV07disableeF10OnboardingAA7SettingCySbGvgZ",
		"_$s11TeaSettings0B0C16NewsSubscriptionE9WebAccessV13localServerIPAA7SettingCySSGvgZ",
		"_$s11TeaSettings0B6BundleV16NewsSubscriptionE15appLaunchUpsellACvgZ",
		"_$s11TeaSettings14SettingActionsC16NewsSubscriptionE24resetOverrideEntitlementAA0C6ActionCvgZ",
		"_$s11TeaSettings7PresetsC16NewsSubscriptionE19BundleSubscriptionsV4noneAA6PresetCvgZ",
		"_$s11TeaSettings7PresetsC16NewsSubscriptionE19BundleSubscriptionsV5iTMS5AA6PresetCvgZ",
		"_$s11TeaSettings7PresetsC16NewsSubscriptionE19BundleSubscriptionsV5iTMS6AA6PresetCvgZ",
		"_$s11TeaSettings7PresetsC16NewsSubscriptionE19BundleSubscriptionsV5iTMS7AA6PresetCvgZ",
		"_$s11TeaSettings7PresetsC16NewsSubscriptionE19BundleSubscriptionsV6iTMS11AA6PresetCvgZ",
		"_$s16NewsSubscription8AssemblyC13TeaFoundation06BundleC4TypeAAMc",
		"_$s16NewsSubscription8AssemblyCMa",
	]
)

// BundleAssemblyType conformances across all four modules.
let bundleAssemblies: [any BundleAssemblyType] = [
	NewsAds.Assembly(),
	NewsEngagement.Assembly(),
	NewsPersonalization.Assembly(),
	NewsSubscription.Assembly(),
]
expect(bundleAssemblies.count == 4, "all 4 assemblies conform to BundleAssemblyType")

// NewsAds types, tracker protocol witness dispatch, and SettingsBundle.ads.
final class RecordingBannerTracker: BannerAdTrackerType {
	var recorded: [BannerAdImpressionInfo] = []
	func trackBannerAdImpression(info: BannerAdImpressionInfo) {
		recorded.append(info)
	}
}

let stamp = Date(timeIntervalSince1970: 1_700_000_000)
let rect = CGRect(x: 10, y: 20, width: 320, height: 50)
let traits = BannerAdTraits(rawValue: 0x3)
let info = BannerAdImpressionInfo(
	bannerAdState: .loaded,
	placementIdentifier: "feed-top",
	date: stamp,
	frame: rect,
	traits: traits,
	duration: 2.5
)
let tracker = RecordingBannerTracker()
let existentialTracker: any BannerAdTrackerType = tracker
existentialTracker.trackBannerAdImpression(info: info)
expect(tracker.recorded.count == 1, "BannerAdTrackerType protocol dispatch recorded impression")
if let first = tracker.recorded.first {
	expect(first.bannerAdState == .loaded, "BannerAdImpressionInfo.bannerAdState")
	expect(first.placementIdentifier == "feed-top", "BannerAdImpressionInfo.placementIdentifier")
	expect(first.date == stamp, "BannerAdImpressionInfo.date")
	expect(first.frame == rect, "BannerAdImpressionInfo.frame")
	expect(first.traits == traits, "BannerAdImpressionInfo.traits")
	expect(first.duration == 2.5, "BannerAdImpressionInfo.duration")
}
expect(!SettingsBundle.ads.label.isEmpty, "SettingsBundle.ads has non-empty label")

// NewsEngagement and NewsSubscription TeaSettings round-trip, presets, and actions.
struct TestUpdater: Updatable {}
let updater = TestUpdater()

func checkRoundTrip<T: Settable & Equatable>(
	_ setting: Setting<T>,
	defaultValue: T,
	updated: T,
	_ label: String
) {
	updater.reset(setting: setting)
	expect(updater.setting(setting) == defaultValue, "\(label) default")
	updater.save(setting: setting, value: updated)
	expect(updater.setting(setting) == updated, "\(label) saved")
	updater.reset(setting: setting)
	expect(updater.setting(setting) == defaultValue, "\(label) reset")
}

checkRoundTrip(Settings.Engagement.Presentation.disableAllPresentations, defaultValue: false, updated: true, "disableAllPresentations")
checkRoundTrip(Settings.AccessChecks.simulateAccessToEverything, defaultValue: false, updated: true, "simulateAccessToEverything")
checkRoundTrip(Settings.Entitlements.simulateAmplifyUser, defaultValue: false, updated: true, "simulateAmplifyUser")
checkRoundTrip(Settings.Entitlements.trialPeriodOverride, defaultValue: false, updated: true, "trialPeriodOverride")
checkRoundTrip(Settings.Entitlements.entitlementsOverride, defaultValue: "", updated: "override-token", "entitlementsOverride")
checkRoundTrip(Settings.Entitlements.simulateFamilyMember, defaultValue: false, updated: true, "simulateFamilyMember")
checkRoundTrip(Settings.Entitlements.simulateServicesBundle, defaultValue: false, updated: true, "simulateServicesBundle")
checkRoundTrip(Settings.Entitlements.entitlementsResultOverride, defaultValue: 0, updated: 7, "entitlementsResultOverride")
checkRoundTrip(Settings.Entitlements.cacheRecoveryAttemptDuration, defaultValue: 0, updated: 45, "cacheRecoveryAttemptDuration")
checkRoundTrip(Settings.Entitlements.simulateEntitlementCacheExpired, defaultValue: false, updated: true, "simulateEntitlementCacheExpired")
checkRoundTrip(Settings.PurchaseFlow.simulatePurchaseFlow, defaultValue: false, updated: true, "simulatePurchaseFlow")
checkRoundTrip(Settings.PaidBundleViaOffer.mastheadPaywallEnabled, defaultValue: .default, updated: .enabled, "mastheadPaywallEnabled")
checkRoundTrip(Settings.BundleSubscriptions.entitlementsGracePeriod, defaultValue: 0, updated: 14, "entitlementsGracePeriod")
checkRoundTrip(Settings.AppLaunch.showPersonalizedAdsOnNextLaunch, defaultValue: false, updated: true, "showPersonalizedAdsOnNextLaunch")
checkRoundTrip(Settings.AppLaunch.disableAppLaunchOnboarding, defaultValue: false, updated: true, "disableAppLaunchOnboarding")
checkRoundTrip(Settings.WebAccess.localServerIP, defaultValue: "", updated: "127.0.0.1", "localServerIP")

// Verify all 5 BundleSubscriptions presets apply and clean up UserDefaults afterward.
updater.reset(setting: Settings.Entitlements.entitlementsOverride)
for (preset, expected) in [
	(Presets.BundleSubscriptions.iTMS5, "iTMS5"),
	(Presets.BundleSubscriptions.iTMS6, "iTMS6"),
	(Presets.BundleSubscriptions.iTMS7, "iTMS7"),
	(Presets.BundleSubscriptions.iTMS11, "iTMS11"),
	(Presets.BundleSubscriptions.none, ""),
] {
	updater.apply(preset: preset)
	expect(updater.setting(Settings.Entitlements.entitlementsOverride) == expected, "preset \(expected) applies")
}
updater.reset(setting: Settings.Entitlements.entitlementsOverride)

// Invoke SettingActions.resetOverrideEntitlement handler and verify both override settings reset.
updater.save(setting: Settings.Entitlements.entitlementsOverride, value: "active")
updater.save(setting: Settings.Entitlements.entitlementsResultOverride, value: 3)
let resetAction = SettingActions.resetOverrideEntitlement
let actionHandler = Mirror(reflecting: resetAction).children.first { $0.label == "handler" }?.value as? ((Updatable) -> ())?
expect(actionHandler != nil && actionHandler! != nil, "resetOverrideEntitlement exposes action handler")
if let fn = actionHandler ?? nil {
	fn(updater)
}
expect(updater.setting(Settings.Entitlements.entitlementsOverride).isEmpty, "resetOverrideEntitlement clears entitlementsOverride")
expect(updater.setting(Settings.Entitlements.entitlementsResultOverride) == 0, "resetOverrideEntitlement clears entitlementsResultOverride")
updater.reset(setting: Settings.Entitlements.entitlementsOverride)
updater.reset(setting: Settings.Entitlements.entitlementsResultOverride)

expect(!SettingsBundle.appLaunchUpsell.label.isEmpty, "SettingsBundle.appLaunchUpsell has non-empty label")

if failures != 0 {
	fputs("FAILED (\(failures) failure(s))\n", stderr)
	exit(1)
}
print("PASS news_assemblies_swift")
