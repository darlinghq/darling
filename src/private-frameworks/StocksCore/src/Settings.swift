// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import TeaSettings

// GUESS: all keys (the names of the properties) and defaults: off, empty or zero, except where noted.
// The enums have the one case that a default needs, as no name of a case is imported.

public enum StocksDataServiceEnablement: String, Settable {
	case `default`
}

public enum NewsProvider: String, Settable {
	case `default`
}

public enum NewsEnvironment: String, Settable {
	case production
}

public enum KVSCleanupPermission: String, Settable {
	case `default`
}

public enum AppConfigurationSource: String, Settable {
	case `default`
}

private func value<A: Settable>(_ key: String, _ defaultValue: A) -> Setting<A> {
	Setting(key, defaultValue: defaultValue, domain: .standard, access: .public)
}

extension Settings {
	public struct DataSource {
		public static var stocksDataServiceEnabled: Setting<StocksDataServiceEnablement> { value("stocksDataServiceEnabled", StocksDataServiceEnablement.default) }
	}

	public struct MarketData {
		public static var simulatePremarketData: Setting<Bool> { value("simulatePremarketData", false) }
		public static var freezeCharts: Setting<Bool> { value("freezeCharts", false) }
		public static var freezeQuotes: Setting<Bool> { value("freezeQuotes", false) }
		public static var freezeSparklines: Setting<Bool> { value("freezeSparklines", false) }
		public static var freezeQuoteDetails: Setting<Bool> { value("freezeQuoteDetails", false) }
	}

	public struct PrivateData {
		public static var simulateNewsSyncingEnabled: Setting<Bool> { value("simulateNewsSyncingEnabled", false) }
	}

	public struct ArticleScoring {
		public static var useOnlyComputationalGraphScore: Setting<Bool> { value("useOnlyComputationalGraphScore", false) }
	}

	public struct Identification {
		public static var adIdentifierRotation: Setting<Double> { value("adIdentifierRotation", 0) }
	}

	public struct AppConfiguration {
		public static var ignoreCache: Setting<Bool> { value("ignoreCache", false) }
		public static var overrideUserID: Setting<String> { value("overrideUserID", "") }
		public static var disableABTesting: Setting<Bool> { value("disableABTesting", false) }
		public static var overrideSegmentSetIDs: Setting<String> { value("overrideSegmentSetIDs", "") }
		public static var additionalSegmentSetIDs: Setting<String> { value("additionalSegmentSetIDs", "") }
		public static var enableSegmentationOverrides: SettingGroup {
			SettingGroup(key: "enableSegmentationOverrides", defaultValue: false, access: .public)
		}
		public static var source: Setting<AppConfigurationSource> { value("appConfigurationSource", AppConfigurationSource.default) }
	}

	public struct News {
		public static var appleNewsEnvironment: Setting<NewsEnvironment> { value("appleNewsEnvironment", NewsEnvironment.production) }
		public static var newsProvider: Setting<NewsProvider> { value("newsProvider", NewsProvider.default) }
		public static var disableTopStories: Setting<Bool> { value("disableTopStories", false) }
		public static var disableEdgeCachedFeeds: Setting<Bool> { value("disableEdgeCachedFeeds", false) }
		public static var forYouGroupSizeOverride: Setting<Int> { value("forYouGroupSizeOverride", 0) }
		public static var disableEdgeCachedTopStories: Setting<Bool> { value("disableEdgeCachedTopStories", false) }
		public static var enableForYouGroupSizeOverride: Setting<Bool> { value("enableForYouGroupSizeOverride", false) }
		public static var overrideWidgetSectionConfigID: Setting<String> { value("overrideWidgetSectionConfigID", "") }
	}

	public struct Widget {
		public static var dumpEntries: Setting<Bool> { value("dumpEntries", false) }
		// GUESS: a quarter of an hour, so that a widget does not reload without pause.
		public static var entryInterval: Setting<Double> { value("entryInterval", 900) }
		public static var demoMode: Setting<Bool> { value("demoMode", false) }
	}

	public struct Features {
		public static var cipActivation: Setting<FeatureState> { value("cipActivation", FeatureState.default) }
		public static var appReviewPrompt: Setting<FeatureState> { value("appReviewPrompt", FeatureState.default) }
		public static var symbolsInArticles: Setting<FeatureState> { value("symbolsInArticles", FeatureState.default) }
		public static var configurableOffers: Setting<FeatureState> { value("configurableOffers", FeatureState.default) }
		public static var newsFreeExperience: Setting<FeatureState> { value("newsFreeExperience", FeatureState.default) }
		public static var paidBundleViaOffer: Setting<FeatureState> { value("paidBundleViaOffer", FeatureState.default) }
		public static var widgetNewsCuration: Setting<FeatureState> { value("widgetNewsCuration", FeatureState.default) }
		public static var enableAIAttribution: Setting<FeatureState> { value("enableAIAttribution", FeatureState.default) }
		public static var widgetSpecificConfig: Setting<FeatureState> { value("widgetSpecificConfig", FeatureState.default) }
		public static var displayPreMarketQuote: Setting<FeatureState> { value("displayPreMarketQuote", FeatureState.default) }
		public static var forYouFeedConfigRequests: Setting<FeatureState> { value("forYouFeedConfigRequests", FeatureState.default) }
		public static var showYahooNewsAttribution: Setting<FeatureState> { value("showYahooNewsAttribution", FeatureState.default) }
		public static var userEventHistoryCollection: Setting<FeatureState> { value("userEventHistoryCollection", FeatureState.default) }
	}

	public struct Watchlist {
		public static var kvsCleanupPermission: Setting<KVSCleanupPermission> { value("kvsCleanupPermission", KVSCleanupPermission.default) }
	}
}
