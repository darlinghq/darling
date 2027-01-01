// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

import AppIntents
import Foundation
import Observation
import PegasusAPI
import SwiftUI
import TipsCore

public enum SearchLocation: String {
	// GUESS: the raw values are the case names.
	case landingPage, allUserGuidesPage, searchResultsPage, tip, userGuide, unknown
}

// No item is ever made: there is no content to make one of.
public class LandingTileItem {
	public enum TileItemType: Equatable, Hashable {
		case tipCollection, userGuide
	}

	public let identifier: String
	public let type: TileItemType
	public let document: TPSDocument
	public let title: String?
	public let text: String?
	public let topicId: String?
	public let bundleId: String?
	public let footnote: String?

	init(identifier: String, type: TileItemType, document: TPSDocument) {
		self.identifier = identifier
		self.type = type
		self.document = document
		title = nil
		text = nil
		topicId = nil
		bundleId = nil
		footnote = nil
	}
}

@Observable
public class SearchResultsModel {
	public internal(set) var searchTerm = ""
	public var searchLocation = SearchLocation.unknown
	public var deviceExpertResult: Apple_Parsec_DeviceExpert_V0alpha_ClientComponent_DeviceExpertResult?
	public private(set) var topics: [UserGuideTopic] = []
	public private(set) var supportArticles: [SupportArticle] = []
	public private(set) var tipsLandingItems: [LandingTileItem] = []
	// No Apple search service is asked.
	public let pegasusBackedSearch = false

	public init() {}
}

private let searchGuess: Void = noteGuess("GUESS: a search over no content completes on the next turn of the main queue")

public class MacHelpContentModel: NSObject {
	public var searchResultsModel = SearchResultsModel()
	public private(set) var featuredAssetViewModel: DocumentAssetViewModel?
	public private(set) var searchTerm = ""
	public private(set) var searchIdentifier: String?
	public private(set) var deviceItems: [LandingTileItem]? = []
	public private(set) var appCategories: [String]? = []
	public private(set) var mainFeaturedItem: LandingTileItem?
	public private(set) var featuredTopicItems: [LandingTileItem]? = []
	public private(set) var tipCollectionItems: [LandingTileItem]? = []
	public let allUserGuideItems: [LandingTileItem]? = []
	public var searchQueryCompleted: (() -> Void)?
	public var collectionEntityHandler: ((TPSCollection) -> any AppEntity)?

	public override init() {
		super.init()
	}

	public final func updateSearchResults(forText text: String, identifier: String?) {
		_ = searchGuess
		searchTerm = text
		searchIdentifier = identifier
		searchResultsModel.searchTerm = text
		// Later, as for contentDidUpdate.
		DispatchQueue.main.async { self.searchQueryCompleted?() }
	}

	public final func tileItems(forCategory category: String) -> [LandingTileItem]? { [] }
	public final func assetsInfo(forItem item: LandingTileItem, colorScheme: ColorScheme) -> TPSAssetsInfo? { nil }
	public final func thumbnailAssetsInfo(forItem item: LandingTileItem, colorScheme: ColorScheme) -> TPSAssetsInfo? { nil }
	public func tip(forCorrelationIdentifier identifier: String?) -> TPSTip? { nil }
	public final func entity(forIdentifier identifier: String) -> (any AppEntity)? { nil }
	// Nothing to reload, and no search results are logged.
	public final func colorSchemeUpdated(_ colorScheme: ColorScheme, shouldReload: Bool) {}
	public final func logTipSearchResult(tip: TPSTip) {}
}
