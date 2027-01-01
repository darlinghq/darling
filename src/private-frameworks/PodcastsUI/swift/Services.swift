// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The services of the Podcasts app. There is no server, account, library or player behind any of them.

import Foundation
import JetEngine
import PodcastsFoundation
import PodcastsUIShims

public struct PodcastsIntentDispatcher: IntentDispatcher {
	public init(
		asPartOf graph: BaseObjectGraph, intentDispatcher: IntentDispatcher, timeout: IntentDispatchTimeout,
		instrumentation: PageIntentInstrumentation
	) {
		logStub("PodcastsIntentDispatcher")
	}
}

public final class LazyJSStack: IntentDispatcher {}

public struct AssetCaches {
	public static var shared: AssetCaches { AssetCaches() }

	public var artwork: CacheDomain<ArtworkRequest> {
		logStub("AssetCaches.artwork")
		return CacheDomain()
	}
}

public protocol ImageProvider {
	func prefetch(artwork: ArtworkRequest)
}

extension ImageProvider {
	public func prefetch(artwork: ArtworkRequest) {
		logStub("ImageProvider.prefetch(artwork:)")
	}

	public func prefetching(artwork: ArtworkRequest) async {
		logStub("ImageProvider.prefetching(artwork:)")
	}
}

public struct LibraryImageProvider: ImageProvider {
	public static var background: LibraryImageProvider { LibraryImageProvider() }
}

public protocol ImageStore {}

extension MTImageStore: ImageStore {}

public class LegacyArtworkLoaderConfig {
	// No artwork is loaded, so there is no address.
	public var url: URL? {
		logStub("LegacyArtworkLoaderConfig.url")
		return nil
	}
}

public final class GlobalSettingsDeepLinkState {
	public enum Destination {
		case unspecified
	}
}

public protocol SettingsBridge {
	func open(destination: GlobalSettingsDeepLinkState.Destination?)
}

public protocol RecommendationsMetadataProviderProtocol {}

public final class PageRenderController {}

public actor DownloadRemovalObserver {
	public func beginObserving() {
		logStub("DownloadRemovalObserver.beginObserving")
	}
}

public class StoreReviewPromptController {
	public static let shared = StoreReviewPromptController()

	public func didFollowShow() {
		logStub("StoreReviewPromptController.didFollowShow")
	}

	public func prepareToTrackBecomeActive() {
		logStub("StoreReviewPromptController.prepareToTrackBecomeActive")
	}
}

public final class UIPurchaseDelegate: StorePurchaseDelegate {}

public final class UIStoreResponseDelegate {}

public struct UnownedImageIssueIdentifier: DownloadedAssetIssueIdentifier {
	let directory: URL

	public init(directory: URL) {
		self.directory = directory
	}
}

// NSObject is a guess: the app imports the initializer that runs after the caller has allocated the object.
public class ForegroundSessionPreconnecter: NSObject {
	public override init() {
		super.init()
	}

	public final func preconnect(objectGraph: BaseObjectGraph) {
		logStub("ForegroundSessionPreconnecter.preconnect(objectGraph:)")
	}
}
