// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Guest test for StocksCore, StocksAnalytics and StocksPersonalization. The frameworks have no public
// documentation, so this checks what Darling decided.
#if !STOCKS_TEST
#error("build with -D STOCKS_TEST and the module paths of the three frameworks")
#endif

import AppAnalytics
import AppIntents
import Combine
import Foundation
import NewsAds
import StocksAnalytics
import StocksCore
import StocksPersonalization
import TeaFoundation
import TeaSettings
#if STOCKS_TEAUI
import TeaUI
#endif

var failures = 0

func expect(_ condition: Bool, _ what: String) {
	if !condition {
		print("FAIL \(what)")
		failures += 1
	}
}

struct Client: Updatable {}

final class Observer: WatchlistManagerObserver {
	var changes = 0

	func watchlistManager(_ manager: any WatchlistManagerType, observedChanges: WatchlistDiff, in watchlist: Watchlist) {
		changes += 1
	}
}

struct Manager: WatchlistManagerType {
	func addObserver(_ observer: any WatchlistManagerObserver) {
		observer.watchlistManagerWatchlistsDidChange(self)
	}
}

let client = Client()

// A stored value wins over the default, and a reset removes it.
let freeze = Settings.MarketData.freezeQuotes
client.reset(setting: freeze)
expect(!client.setting(freeze), "freezeQuotes default")
client.save(setting: freeze, value: true)
expect(client.setting(Settings.MarketData.freezeQuotes), "freezeQuotes stored")
client.reset(setting: freeze)

let environment = Settings.News.appleNewsEnvironment
client.reset(setting: environment)
expect(client.setting(environment) == NewsEnvironment.production, "environment default")
expect(client.setting(Settings.Widget.entryInterval) == 900, "entry interval")
expect(!Settings.AppConfiguration.enableSegmentationOverrides.isEnabled, "segmentation overrides")
expect(client.setting(Settings.Analytics2.Debugging.disableAnalytics), "analytics disabled")
expect(client.setting(Settings.Analytics2.Instrumentation.ads) == .disabled, "no ad instrumentation")
expect(!client.setting(Settings.UserEventHistory.verboseLoggingEnabled), "event history logging")

expect(Account.storefrontID.isEmpty, "no storefront")
expect(Caches.Charts.location != Caches.Shared.location, "cache directories differ")
var isDirectory: ObjCBool = false
expect(FileManager.default.fileExists(atPath: StocksCore.AppGroup.stocks.containerURL.path, isDirectory: &isDirectory)
	&& isDirectory.boolValue, "group container")

// The watchlist never changes, and the default observer method does nothing.
let observer = Observer()
let manager = Manager()
manager.addObserver(observer)
var received = 0
let subscription = manager.activeWatchlistChanges.sink { _ in received += 1 }
expect(received == 0 && observer.changes == 0, "no watchlist changes")
subscription.cancel()

var ran = false
backgroundTask(withName: "test", timeout: 1) { done in
	ran = true
	done()
}
expect(ran, "background task ran at once")

do {
	let size = try AdSizeData(width: 3, height: 4).toDict(timestampGranularity: .hour)
	expect(size["width"] as? Int == 3 && size["height"] as? Int == 4, "ad size")
	let end = try ViewEndData(endReason: .forceQuit).toDict(timestampGranularity: .hour)
	expect(end["endReason"] as? String == "forceQuit", "end reason")
} catch {
	expect(false, "data events encode: \(error)")
}
_ = AppSessionResignEvent()

// An intent that runs fails.
let done = DispatchSemaphore(value: 0)
var threw = false
Task.detached {
	do {
		_ = try await OpenSymbolIntent().perform()
	} catch {
		threw = true
	}
	done.signal()
}
expect(done.wait(timeout: .now() + 10) == .success && threw, "intent fails")

// Dependency injection: the assemblies register what resolve() finds.
// Applications hold them as bundle assemblies, so load(in:) has to be reachable through a cast.
let bundles: [any BundleAssemblyType] = [StocksCore.Assembly(), StocksAnalytics.Assembly(), StocksPersonalization.Assembly()]
let assemblies = bundles.compactMap { $0 as? any AssemblyType }
expect(assemblies.count == bundles.count, "bundle assemblies can be loaded")
let container = Container(assemblies: assemblies)
let resolver = container.resolver

let configuration = resolver.resolve((any AppConfigurationManagerType).self)?.appConfiguration
expect(configuration?.analyticsDenylistDescriptorsPublic.isEmpty == true, "configuration manager")
expect(resolver.resolve((any StockMetadataManagerType).self) != nil, "metadata manager")
expect(resolver.resolve((any WatchlistManagerType).self) != nil, "watchlist manager")
expect(resolver.resolve((any StockPriceDataManagerType).self) != nil, "price data manager")

var polled = false
resolver.resolve((any PrivateDataPollingServiceType).self)?.pollForChangesIfNeeded().then(on: zalgo) { polled = true }
expect(polled, "polling promise is fulfilled")

expect(resolver.resolve((any TrackerConfigurationType).self)?.adInstrumentationEnabled == false, "tracker configuration")
expect(resolver.resolve((any HeartbeatEventServiceType).self) != nil, "heartbeat service")
expect(resolver.resolve((any AppIntentExecutionTypeProviderType).self) != nil, "intent type provider")
let session: StocksAnalytics.SessionObserver? = resolver.resolve(StocksAnalytics.SessionObserver.self)
let again: StocksAnalytics.SessionObserver? = resolver.resolve(StocksAnalytics.SessionObserver.self)
expect(session != nil && session === again, "one session observer")
expect(resolver.resolve((any AgreedToTermsAndConditionsProvider).self) == nil, "no agreement provider")

// Not written at the top level, where the closure could be bound to the main thread that waits below.
func provide(_ resolver: any ResolverType) -> () async -> any ResolverType {
	{ resolver }
}

// A dependency that was not registered would stop the program here.
let dependencies = AppDependencyManager()
dependencies.addStocksDependencies(using: provide(resolver))
let watchlists = AppDependency<any WatchlistManagerType>(manager: dependencies)
watchlists.wrappedValue.addObserver(observer)
let metadata = AppDependency<any StockMetadataManagerType>(manager: dependencies)
_ = metadata.wrappedValue
let prices = AppDependency<any StockPriceDataManagerType>(manager: dependencies)
_ = prices.wrappedValue

expect(AdState(bannerState: .unloaded) == .unloaded && AdState(bannerState: .loaded) == .loaded, "ad state of a banner")
func encoded(_ data: BannerAdData) -> String {
	(try? JSONEncoder().encode(data)).map { String(decoding: $0, as: UTF8.self) } ?? ""
}
expect(encoded(BannerAdData(traits: BannerAdTraits(rawValue: 3))) == #"{"traits":3}"#, "banner traits")
expect(encoded(BannerAdData(traits: nil)) == "{}", "banner without traits")

#if STOCKS_TEAUI
expect("value".denylistDescriptorValueDebugItem.label == "Denylist Descriptor", "row of a denylisted value")
expect(DenylistDescriptor(value: "value").debugItem.label == "Denylist Descriptor", "row of a descriptor")
#endif

if failures == 0 {
	print("PASS stocks_swift")
}
exit(failures == 0 ? 0 : 1)
