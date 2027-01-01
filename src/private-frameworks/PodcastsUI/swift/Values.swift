// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Value types and enumerations. The names give neither raw values nor the order of cases: those are ours.

import Foundation
import JetEngine
import JetUI
import PodcastsFoundation

// Our own format: name[attribute=value,...]
public struct ShelfIDBuilder {
	private let name: String
	private var attributes: [String] = []

	public init(named name: String) {
		self.name = name
	}

	public func addingAttribute(_ value: String, named: String) -> ShelfIDBuilder {
		var builder = self
		builder.attributes.append("\(named)=\(value)")
		return builder
	}

	public func build() -> String {
		attributes.isEmpty ? name : "\(name)[\(attributes.joined(separator: ","))]"
	}
}

// The symbols of some cases show that their one value is labelled, not the label: flag and item are ours.
public enum PageRenderActivity {
	case resourceFetchFailed(Error, Bool)
	case resourceFetchStarted(flag: Bool)
	case primaryDataFetchFailed(Error)
	case resourceFetchCompleted(flag: Bool)
	case primaryDataFetchStarted(flag: Bool)
	case primaryDataFetchCompleted(PageMetrics)
}

public enum PageRenderEvent {
	case activity(PageRenderActivity)
}

public struct PageRenderContentTypes: OptionSet {
	public let rawValue: UInt8

	public init(rawValue: UInt8) {
		self.rawValue = rawValue
	}

	public static var unspecified: PageRenderContentTypes { PageRenderContentTypes(rawValue: 0) }
	public static var primaryData: PageRenderContentTypes { PageRenderContentTypes(rawValue: 1) }
	public static var resource: PageRenderContentTypes { PageRenderContentTypes(rawValue: 2) }
}

// No case of Page, View or EpisodeCellType is imported: unspecified is ours, and nothing here makes another context.
public struct InteractionContext {
	public enum EpisodeCellType {
		case unspecified

		public var showsEpisodeControls: Bool { false }
	}

	public enum Page {
		case unspecified

		public var isEpisodeDetailTranscriptsPage: Bool { false }
		public var isShowPage: Bool { false }
		public var isEpisodePage: Bool { false }
		public var isUpNextSeeAll: Bool { false }
		public var isTranscriptView: Bool { false }
		public var isUnfollowedLibraryShow: Bool { false }
		public var episodeListSettings: EpisodeListSettings? { nil }
		public var adamID: AdamID? { nil }
	}

	public enum View: Equatable {
		case unspecified

		public static func == (lhs: View, rhs: View) -> Bool { true }
	}

	public enum Origin: Equatable {
		case local
		case store

		public static func == (lhs: Origin, rhs: Origin) -> Bool {
			switch (lhs, rhs) {
			case (.local, .local), (.store, .store): return true
			default: return false
			}
		}
	}

	public let page: Page
	public let view: View
	public let origin: Origin

	public static var none: InteractionContext { InteractionContext(page: .unspecified, view: .unspecified, origin: .local) }
}

public struct SearchResultsGroupID: Hashable {
	private let rawValue: String

	public static var topResults: SearchResultsGroupID { SearchResultsGroupID(rawValue: "topResults") }
	public static var categories: SearchResultsGroupID { SearchResultsGroupID(rawValue: "categories") }
	public static var shows: SearchResultsGroupID { SearchResultsGroupID(rawValue: "shows") }
	public static var channels: SearchResultsGroupID { SearchResultsGroupID(rawValue: "channels") }
	public static var episodes: SearchResultsGroupID { SearchResultsGroupID(rawValue: "episodes") }
}

public enum NowPlayingPlayerStyle {
	case mini
}

public struct MetricsDataConfiguration {
	let name: String

	public static var search: MetricsDataConfiguration { MetricsDataConfiguration(name: "search") }
	public static var `default`: MetricsDataConfiguration { MetricsDataConfiguration(name: "default") }
}

public struct LazyDate {
	public let value: Date?
}

public struct LibraryEpisodeContextItem {
	let summary: String?
	let cachedDescription: NSAttributedString?
	let description: String?
	let descriptionWithoutHTML: String?
	let descriptionHasHTML: Bool
	let episodeShareURL: URL?

	public init(
		summary: String?, cachedDescription: NSAttributedString?, description: String?, descriptionWithoutHTML: String?,
		descriptionHasHTML: Bool, episodeShareURL: URL?
	) {
		self.summary = summary
		self.cachedDescription = cachedDescription
		self.description = description
		self.descriptionWithoutHTML = descriptionWithoutHTML
		self.descriptionHasHTML = descriptionHasHTML
		self.episodeShareURL = episodeShareURL
	}

	// The order of preference is ours. Text with markup is never handed out as plain text.
	var plainNotes: String? {
		descriptionWithoutHTML ?? cachedDescription?.string ?? (descriptionHasHTML ? nil : description) ?? summary
	}
}

public enum EpisodeTextInfoContext {
	case library(item: LibraryEpisodeContextItem)
}

public struct EpisodeTextInfoDetail {
	public let notes: LanguageAwareString?
}

public protocol EpisodeTextInfoProviderProtocol {
	func textInfoDetailForContext(_ context: EpisodeTextInfoContext) -> EpisodeTextInfoDetail
}

public struct EpisodeTextInfoProvider: EpisodeTextInfoProviderProtocol {
	public init() {}

	public func textInfoDetailForContext(_ context: EpisodeTextInfoContext) -> EpisodeTextInfoDetail {
		switch context {
		case .library(let item):
			return EpisodeTextInfoDetail(notes: item.plainNotes.map { LanguageAwareString(string: $0, languageCode: nil) })
		}
	}
}
