// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import BookFoundationShim
import FeatureFlags
@preconcurrency import Foundation

// MARK: - Feature Flags

public protocol StaticFeatureFlagsDomain {
	static var domain: StaticString { get }
}

public enum FeatureFlagsDomain {
	public enum Books: StaticFeatureFlagsDomain {
		public static var domain: StaticString { "Books" }
	}

	public enum BooksUIKit: StaticFeatureFlagsDomain {
		public static var domain: StaticString { "BooksUIKit" }
	}

	public enum BooksAppleAccount: StaticFeatureFlagsDomain {
		public static var domain: StaticString { "BooksAppleAccount" }
	}
}

public struct StaticFeatureFlagsKey<Domain: StaticFeatureFlagsDomain>: FeatureFlagsKey {
	public var domain: StaticString { Domain.domain }
	public let feature: StaticString

	public init(_ feature: StaticString) {
		self.feature = feature
	}
}

public protocol DynamicFeatureFlagsKey: FeatureFlagsKey {
	associatedtype Domain: StaticFeatureFlagsDomain
	init?(key: String)
}

public extension DynamicFeatureFlagsKey {
	static var domain: StaticString {
		Domain.domain
	}
}

public extension RawRepresentable where RawValue: FeatureFlagsKey {
	var isEnabled: Bool {
		FeatureFlags.isFeatureEnabled(rawValue)
	}
}

// GUESS: catalog and reader feature flags.
public enum BooksFeatureFlag: String, CaseIterable, Equatable, Hashable, Sendable, DynamicFeatureFlagsKey {
	public typealias Domain = FeatureFlagsDomain.Books

	case quoteSharing
	case readingLoupe
	case coverEffectV2
	case fuzzyFinishedDate
	case unifiedProductPage
	case iveReadThisFullFlow

	public var domain: StaticString { Domain.domain }

	public var feature: StaticString {
		switch self {
		case .quoteSharing: return "quoteSharing"
		case .readingLoupe: return "readingLoupe"
		case .coverEffectV2: return "coverEffectV2"
		case .fuzzyFinishedDate: return "fuzzyFinishedDate"
		case .unifiedProductPage: return "unifiedProductPage"
		case .iveReadThisFullFlow: return "iveReadThisFullFlow"
		}
	}

	public init?(key: String) {
		self.init(rawValue: key)
	}
}

public enum BooksUIKitFeatureFlag: String, CaseIterable, Equatable, Hashable, Sendable, DynamicFeatureFlagsKey {
	public typealias Domain = FeatureFlagsDomain.BooksUIKit

	case floatingTabBar
	case fluidTransitions
	case floatingTabBarOnly

	public var domain: StaticString { Domain.domain }

	public var feature: StaticString {
		switch self {
		case .floatingTabBar: return "floatingTabBar"
		case .fluidTransitions: return "fluidTransitions"
		case .floatingTabBarOnly: return "floatingTabBarOnly"
		}
	}

	public init?(key: String) {
		self.init(rawValue: key)
	}
}

public enum BooksAppleAccountFeatureFlag: String, CaseIterable, Equatable, Hashable, Sendable, DynamicFeatureFlagsKey {
	public typealias Domain = FeatureFlagsDomain.BooksAppleAccount

	case branding

	public var domain: StaticString { Domain.domain }

	public var feature: StaticString {
		switch self {
		case .branding: return "branding"
		}
	}

	public init?(key: String) {
		self.init(rawValue: key)
	}
}

public func isFeatureEnabled(_ flag: BooksFeatureFlag) -> Bool {
	FeatureFlags.isFeatureEnabled(flag)
}

public func isFeatureEnabled(_ flag: BooksUIKitFeatureFlag) -> Bool {
	FeatureFlags.isFeatureEnabled(flag)
}

public func isFeatureEnabled(_ flag: BooksAppleAccountFeatureFlag) -> Bool {
	FeatureFlags.isFeatureEnabled(flag)
}

// MARK: - Core Enums & Value Models

public enum ContentKind: Equatable, Hashable, Sendable {
	case regularBook
	case manga
	case audiobook
	case pdf
	case unknownBook
}

public enum AssetType: String, Decodable, Equatable, Hashable, Sendable {
	case book
	case audiobook
	case pdf
	case unknown
}

public enum SeriesType: String, Decodable, Equatable, Hashable, Sendable {
	case book
	case audiobook
}

public enum SeriesOrdering: Equatable, Hashable, Sendable {
	case nonSeries
	case orderedSeries
	case unorderedSeries
	case notAvailable
}

public enum FinishedDateKind: Equatable, Hashable, Sendable {
	case fullDate
	case yearOnly
}

public enum SeriesListSortOrder: String, Equatable, Hashable, Sendable {
	case ascending
	case descending
	case releaseDate
	case title
	case popular

	public var index: Int {
		switch self {
		case .ascending: return 0
		case .descending: return 1
		case .releaseDate: return 2
		case .title: return 3
		case .popular: return 4
		}
	}

	public func sortedAssets(for assets: [any AssetInfo]) -> [any AssetInfo] {
		switch self {
		case .ascending:
			return assets.sorted { ($0.seriesSortKey ?? Int.max) < ($1.seriesSortKey ?? Int.max) }
		case .descending:
			return assets.sorted { ($0.seriesSortKey ?? Int.min) > ($1.seriesSortKey ?? Int.min) }
		case .releaseDate:
			return assets.sorted {
				($0.releaseDate ?? .distantPast) < ($1.releaseDate ?? .distantPast)
			}
		case .title:
			return assets.sorted {
				$0.title.localizedStandardCompare($1.title) == .orderedAscending
			}
		case .popular:
			return assets
		}
	}
}

public struct GenreInfo: Equatable, Hashable, Sendable {
	public let id: String?
	public let name: String

	public init(id: String?, name: String) {
		self.id = id
		self.name = name
	}
}

public struct AssetArtistInfo: Equatable, Hashable, Sendable {
	public let id: String
	public let name: String

	public init(id: String, name: String) {
		self.id = id
		self.name = name
	}
}

public struct SeriesArtistInfo: Equatable, Hashable, Sendable {
	public enum ArtistType: Equatable, Hashable, Sendable {
		case author
		case narrator
	}

	public enum ArtistPlurality: Equatable, Hashable, Sendable {
		case oneArtist
		case twoArtists
		case threeArtists
		case fourOrMoreArtists
		case variousArtists
	}

	public let artistType: ArtistType
	public let artistPlurality: ArtistPlurality
	public let names: [String]?
	public let totalArtistCount: Int?

	public init(
		artistType: ArtistType,
		artistPlurality: ArtistPlurality,
		names: [String]?,
		totalArtistCount: Int?
	) {
		self.artistType = artistType
		self.artistPlurality = artistPlurality
		self.names = names
		self.totalArtistCount = totalArtistCount
	}
}

public struct MappedSeriesInfo: Equatable, Hashable, Sendable {
	public let id: String
	public let contentKind: ContentKind

	public init(id: String, contentKind: ContentKind) {
		self.id = id
		self.contentKind = contentKind
	}
}

public enum MClientIdentifier: String, Equatable, Hashable, Sendable {
	case booksX
}

public enum MResourceType: Equatable, Hashable, Sendable {
	case books
	case audiobooks
	case bookSeries
	case audiobookSeries
	case authors
	case genres
	case unknown

	public init(_ bfmType: BFMResourceType) {
		switch bfmType {
		case BFMResourceTypeBooks: self = .books
		case BFMResourceTypeAudiobooks: self = .audiobooks
		case BFMResourceTypeBookSeries: self = .bookSeries
		case BFMResourceTypeAudiobookSeries: self = .audiobookSeries
		case BFMResourceTypeAuthors: self = .authors
		case BFMResourceTypeGenres: self = .genres
		default: self = .unknown
		}
	}

	public var bfmType: BFMResourceType {
		switch self {
		case .books: return BFMResourceTypeBooks
		case .audiobooks: return BFMResourceTypeAudiobooks
		case .bookSeries: return BFMResourceTypeBookSeries
		case .audiobookSeries: return BFMResourceTypeAudiobookSeries
		case .authors: return BFMResourceTypeAuthors
		case .genres: return BFMResourceTypeGenres
		case .unknown: return BFMResourceTypeUnknown
		}
	}

	public var name: String {
		switch self {
		case .books: return "books"
		case .audiobooks: return "audiobooks"
		case .bookSeries: return "book-series"
		case .audiobookSeries: return "audiobook-series"
		case .authors: return "authors"
		case .genres: return "genres"
		case .unknown: return "unknown"
		}
	}

	public static func classType(for name: String) -> MResource.Type? {
		switch name {
		case "books": return MBook.self
		case "audiobooks": return MAudiobook.self
		case "book-series": return MBookSeries.self
		case "audiobook-series": return MAudiobookSeries.self
		case "authors": return MAuthor.self
		case "genres": return MGenre.self
		default: return nil
		}
	}
}
