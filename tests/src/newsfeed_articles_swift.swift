// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Exercises the expanded Swift APIs of NewsArticles and NewsFeed, including
// UIColor(hex:), DispatchQueue.global(qualityOfService:), Double media-time
// deltas, OpenArticleIntent, FeedAutoRefreshStrategy, and TeaSettings entries.

import AppIntents
import CoreGraphics
import Darwin
import Dispatch
import Foundation
import NewsArticles
import NewsFeed
import QuartzCore
import TeaFoundation
import TeaSettings
import UIKit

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
	path: "\(iOSPriv)/NewsArticles.framework/Versions/A/NewsArticles",
	symbols: [
		"_$s11TeaSettings0B0C12NewsArticlesE0cD7ModulesV16EndOfArticleFeedV15configOverridesAH06ConfigK0CvgZ",
		"_$s11TeaSettings0B0C12NewsArticlesE0cD7ModulesV16EndOfArticleFeedV15ConfigOverridesC3urlAA7SettingCySSGvgZ",
		"_$s11TeaSettings0B0C12NewsArticlesE0cD7ModulesV16EndOfArticleFeedV15ConfigOverridesCMa",
		"_$s12NewsArticles20NowPlayingPresentingMp",
		"_$s12NewsArticles27HeadlineProviderFactoryTypeMp",
		"_$s12NewsArticles8AssemblyC13TeaFoundation06BundleC4TypeAAMc",
		"_$s12NewsArticles8AssemblyCMa",
	]
)

checkSymbols(
	path: "\(iOSPriv)/NewsFeed.framework/Versions/A/NewsFeed",
	symbols: [
		"_$s11TeaSettings0B0C8NewsFeedE0cD6ModuleV5DebugV6FormatV4hostAA7SettingCySSGvgZ",
		"_$s11TeaSettings0B0C8NewsFeedE0cD6ModuleV5DebugV6FormatV4portAA7SettingCySSGvgZ",
		"_$s11TeaSettings0B0C8NewsFeedE0cD6ModuleV6FormatV18ignorePackageCacheAA7SettingCySbGvgZ",
		"_$s11TeaSettings0B0C8NewsFeedE0cD6ModuleV6FormatV19prefetchWebArchivesAA7SettingCySbGvgZ",
		"_$s11TeaSettings0B0C8NewsFeedE0cD6ModuleV6FormatV21prefetchDataResourcesAA7SettingCySbGvgZ",
		"_$s11TeaSettings0B0C8NewsFeedE0cD6ModuleV6FormatV34loadPackagesFromDebugServerDropboxAA7SettingCySbGvgZ",
		"_$s11TeaSettings0B0C8NewsFeedE0cD6ModuleV6LayoutV18enableLogDebuggingAA7SettingCySbGvgZ",
		"_$s11TeaSettings0B0C8NewsFeedE0cD6ModuleV6LayoutV21enableVisualDebuggingAA7SettingCySbGvgZ",
		"_$s8NewsFeed0B19AutoRefreshStrategyO11TeaSettings8SettableAAMc",
		"_$s8NewsFeed0B19AutoRefreshStrategyOMa",
		"_$s8NewsFeed0B19AutoRefreshStrategyOSYAAMc",
		"_$s8NewsFeed0B24ItemDismissalStorageTypeMp",
		"_$s8NewsFeed0B24ItemDismissalStorageTypeP5clearyyFTj",
		"_$s8NewsFeed17OpenArticleIntentV10AppIntents0fE0AAMc",
		"_$s8NewsFeed17OpenArticleIntentVMa",
		"_$s8NewsFeed19HeadlineServiceTypeMp",
		"_$s8NewsFeed21ShareLinkProviderTypeMp",
		"_$s8NewsFeed23AppActivationURLHandlerCACycfc",
		"_$s8NewsFeed23AppActivationURLHandlerCMa",
		"_$s8NewsFeed26ArticleOptionsProviderTypeMp",
		"_$s8NewsFeed27SavedArticleOptionsProviderVAA0deF4TypeAAWP",
		"_$s8NewsFeed27SavedArticleOptionsProviderVMa",
		"_$s8NewsFeed30OpenArticleIntentNavigatorTypeMp",
		"_$s8NewsFeed8AssemblyC13TeaFoundation06BundleC4TypeAAMc",
		"_$s8NewsFeed8AssemblyCMa",
		"_$sSd8NewsFeedE33millisecondsUntilCurrentMediaTimeSdyF",
		"_$sSo17OS_dispatch_queueC8NewsFeedE6global16qualityOfServiceABSo09NSQualityhI0V_tFZ",
		"_$sSo7UIColorC8NewsFeedE3hexABSS_tcfC",
	]
)

// Bundle assemblies, handler, options provider, and dismissal storage protocol dispatch.
let bundleAssemblies: [any BundleAssemblyType] = [
	NewsArticles.Assembly(),
	NewsFeed.Assembly(),
]
expect(
	bundleAssemblies.count == 2 && bundleAssemblies[0] is NewsArticles.Assembly && bundleAssemblies[1] is NewsFeed.Assembly,
	"NewsArticles and NewsFeed assemblies conform to BundleAssemblyType"
)

let urlHandler1 = AppActivationURLHandler()
let urlHandler2 = AppActivationURLHandler()
expect(urlHandler1 !== urlHandler2, "AppActivationURLHandler allocates distinct instances")

let optionsProvider: any ArticleOptionsProviderType = SavedArticleOptionsProvider()
expect(optionsProvider is SavedArticleOptionsProvider, "SavedArticleOptionsProvider conforms to ArticleOptionsProviderType")

final class RecordingDismissalStorage: FeedItemDismissalStorageType {
	var clearedCount = 0
	func clear() { clearedCount += 1 }
}
let dismissal = RecordingDismissalStorage()
let dismissalExistential: any FeedItemDismissalStorageType = dismissal
dismissalExistential.clear()
expect(dismissal.clearedCount == 1, "FeedItemDismissalStorageType.clear() witness dispatch")

// OpenArticleIntent: AppIntent conformance and title.
let intent: any AppIntent = OpenArticleIntent()
expect(intent is OpenArticleIntent, "OpenArticleIntent conforms to AppIntent")
expect(!String(describing: OpenArticleIntent.title).isEmpty, "OpenArticleIntent.title is non-empty")

// FeedAutoRefreshStrategy: RawRepresentable + Settable.
expect(FeedAutoRefreshStrategy(rawValue: "never") == .never, "FeedAutoRefreshStrategy rawValue never")
expect(FeedAutoRefreshStrategy(rawValue: "onAppear") == .onAppear, "FeedAutoRefreshStrategy rawValue onAppear")
expect(FeedAutoRefreshStrategy(rawValue: "periodic") == .periodic, "FeedAutoRefreshStrategy rawValue periodic")
expect(FeedAutoRefreshStrategy(rawValue: "unknown") == nil, "FeedAutoRefreshStrategy invalid rawValue")
let refreshSetting = Setting<FeedAutoRefreshStrategy>(
	"newsfeed.test.autoRefreshStrategy",
	defaultValue: .never,
	domain: .standard,
	access: .public
)

// Double.millisecondsUntilCurrentMediaTime()
let earlier = CACurrentMediaTime() - 0.25
let elapsedMs = earlier.millisecondsUntilCurrentMediaTime()
expect(elapsedMs >= 200.0 && elapsedMs < 5000.0, "millisecondsUntilCurrentMediaTime positive delta (got \(elapsedMs))")
let future = CACurrentMediaTime() + 10.0
expect(future.millisecondsUntilCurrentMediaTime() < 0.0, "millisecondsUntilCurrentMediaTime negative for future timestamp")
expect(Double.nan.millisecondsUntilCurrentMediaTime().isNaN, "millisecondsUntilCurrentMediaTime preserves NaN")

// DispatchQueue.global(qualityOfService:)
let qosCases: [(NSQualityOfService, DispatchQoS.QoSClass)] = [
	(.userInteractive, .userInteractive),
	(.userInitiated, .userInitiated),
	(.utility, .utility),
	(.background, .background),
	(.default, .default),
]
for (qos, expectedClass) in qosCases {
	let q = DispatchQueue.global(qualityOfService: qos)
	expect(q === DispatchQueue.global(qos: expectedClass), "DispatchQueue.global(qualityOfService: \(qos.rawValue)) maps to expected QoS queue")
	let sem = DispatchSemaphore(value: 0)
	var ran = false
	q.async {
		ran = true
		sem.signal()
	}
	let waited = sem.wait(timeout: .now() + .seconds(5))
	expect(waited == .success && ran, "DispatchQueue.global(qualityOfService: \(qos.rawValue)) runs block")
}

// UIColor(hex:)
func checkColor(_ hex: String, _ er: CGFloat, _ eg: CGFloat, _ eb: CGFloat, _ ea: CGFloat, _ label: String) {
	let c = UIColor(hex: hex)
	var r: CGFloat = -1
	var g: CGFloat = -1
	var b: CGFloat = -1
	var a: CGFloat = -1
	let ok = c.getRed(&r, green: &g, blue: &b, alpha: &a)
	let eps: CGFloat = 0.005
	expect(
		ok && abs(r - er) < eps && abs(g - eg) < eps && abs(b - eb) < eps && abs(a - ea) < eps,
		"UIColor(hex: \"\(hex)\") \(label) got (\(r), \(g), \(b), \(a))"
	)
}
checkColor("#FF8000", 1.0, 128.0 / 255.0, 0.0, 1.0, "6-digit with #")
checkColor("00ff80", 0.0, 1.0, 128.0 / 255.0, 1.0, "6-digit lowercase without #")
checkColor("  #12345680 \n", 0x12 / 255.0, 0x34 / 255.0, 0x56 / 255.0, 0x80 / 255.0, "8-digit RGBA with whitespace")
checkColor("#F0A", 1.0, 0.0, 0xAA / 255.0, 1.0, "3-digit shorthand")
checkColor("#0F08", 0.0, 1.0, 0.0, 0x88 / 255.0, "4-digit RGBA shorthand")
checkColor("not-a-color", 0.0, 0.0, 0.0, 1.0, "invalid fallback to opaque black")
checkColor("#12345", 0.0, 0.0, 0.0, 1.0, "wrong length fallback to opaque black")
checkColor("+FF", 0.0, 0.0, 0.0, 1.0, "leading + rejected in 3-char string")
checkColor("+000", 0.0, 0.0, 0.0, 1.0, "leading + rejected in 4-char string")
checkColor("#+12345", 0.0, 0.0, 0.0, 1.0, "leading + after # rejected")
checkColor("-FF", 0.0, 0.0, 0.0, 1.0, "leading - rejected")
checkColor("", 0.0, 0.0, 0.0, 1.0, "empty string fallback")
checkColor("#", 0.0, 0.0, 0.0, 1.0, "hash-only fallback")
checkColor("##FF0000", 0.0, 0.0, 0.0, 1.0, "double-hash rejected")

// TeaSettings round-trips for NewsArticles and NewsFeed.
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

let _ = Settings.NewsArticlesModules.EndOfArticleFeed.configOverrides
checkRoundTrip(Settings.NewsArticlesModules.EndOfArticleFeed.ConfigOverrides.url, defaultValue: "", updated: "https://example.test/cfg", "EndOfArticleFeed.url")
checkRoundTrip(refreshSetting, defaultValue: .never, updated: .periodic, "FeedAutoRefreshStrategy")
checkRoundTrip(Settings.NewsFeedModule.Debug.Format.host, defaultValue: "", updated: "localhost", "Debug.Format.host")
checkRoundTrip(Settings.NewsFeedModule.Debug.Format.port, defaultValue: "", updated: "8080", "Debug.Format.port")
checkRoundTrip(Settings.NewsFeedModule.Format.ignorePackageCache, defaultValue: false, updated: true, "Format.ignorePackageCache")
checkRoundTrip(Settings.NewsFeedModule.Format.prefetchWebArchives, defaultValue: false, updated: true, "Format.prefetchWebArchives")
checkRoundTrip(Settings.NewsFeedModule.Format.prefetchDataResources, defaultValue: false, updated: true, "Format.prefetchDataResources")
checkRoundTrip(Settings.NewsFeedModule.Format.loadPackagesFromDebugServerDropbox, defaultValue: false, updated: true, "Format.loadPackagesFromDebugServerDropbox")
checkRoundTrip(Settings.NewsFeedModule.Layout.enableLogDebugging, defaultValue: false, updated: true, "Layout.enableLogDebugging")
checkRoundTrip(Settings.NewsFeedModule.Layout.enableVisualDebugging, defaultValue: false, updated: true, "Layout.enableVisualDebugging")

if failures != 0 {
	fputs("FAILED (\(failures) failure(s))\n", stderr)
	exit(1)
}
print("PASS newsfeed_articles_swift")
