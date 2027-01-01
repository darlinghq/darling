// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@preconcurrency import Foundation

// MARK: - Content Data Source

public enum ContentDataSource<LibraryType, StoreType> {
	case library(LibraryType)
	case store(StoreType)
	case libraryAndStore(LibraryType, StoreType)

	public var libraryData: LibraryType? {
		switch self {
		case .library(let l), .libraryAndStore(let l, _): return l
		case .store: return nil
		}
	}

	public var storeData: StoreType? {
		switch self {
		case .store(let s), .libraryAndStore(_, let s): return s
		case .library: return nil
		}
	}
}

// MARK: - Library Content Protocols

public protocol LibraryContentInfo {
	var id: String { get }
	var title: String { get }
	var storeID: String? { get }
	var url: URL? { get }
	var genreNames: [String]? { get }
	var collectionMemberships: [String]? { get }
}

public protocol LibraryAssetInfo: LibraryContentInfo {
	var author: String { get }
	var description: String? { get }
	var filePath: String? { get }
	var language: String? { get }
	var releaseDate: Date? { get }
	var dateFinished: Date? { get }
	var hasSpecifiedFinishedDate: Bool { get }
	var rating: Int64? { get }
	var versionNumber: Float? { get }
	var isExplicit: Bool { get }
	var isFinished: Bool { get }
	var isPreorder: Bool { get }
	var isInSamples: Bool { get }
	var isPurchased: Bool { get }
	var isSideloaded: Bool { get }
	var isDownloading: Bool { get }
	var isLocal: Bool { get }
	var isManaged: Bool { get }
	var seriesInfo: (any LibrarySeriesInfo)? { get }
}

public protocol LibrarySeriesInfo: LibraryContentInfo {
	var isOrdered: Bool { get }
}

// MARK: - Common Library Structs & Embedding

public struct CommonLibraryAssetInfo {
	public let assetLogID: String
	public let collectionMemberships: [String]?
	public let id: String
	public let sortTitle: String
	public let storeID: String?
	public let title: String
	public let url: URL?
	public let author: String
	public let coverAspectRatio: Double?
	public let coverURLString: String?
	public let dateFinished: Date?
	public let description: String?
	public let filePath: String?
	public let finishedDateKind: FinishedDateKind?
	public let genreNames: [String]?
	public let hasSpecifiedFinishedDate: Bool
	public let isDownloading: Bool
	public let isExplicit: Bool
	public let isFinished: Bool
	public let isInSamples: Bool
	public let isLocal: Bool
	public let isManaged: Bool
	public let isPartOfSeries: Bool
	public let isPreorder: Bool
	public let isPurchased: Bool
	public let isSideloaded: Bool
	public let language: String?
	public let lastEngagedDate: Date?
	public let rating: Int64?
	public let readingProgress: Double
	public let releaseDate: Date?
	public let sequenceLabel: String?
	public let sequenceNumber: Decimal?
	public let seriesSortKey: Int?
	public let versionNumber: Float?

	public init(
		assetLogID: String,
		collectionMemberships: [String]?,
		id: String,
		sortTitle: String,
		storeID: String?,
		title: String,
		url: URL?,
		author: String,
		coverAspectRatio: Double?,
		coverURLString: String?,
		dateFinished: Date?,
		description: String?,
		filePath: String?,
		finishedDateKind: FinishedDateKind?,
		genreNames: [String]?,
		hasSpecifiedFinishedDate: Bool,
		isDownloading: Bool,
		isExplicit: Bool,
		isFinished: Bool,
		isInSamples: Bool,
		isLocal: Bool,
		isManaged: Bool,
		isPartOfSeries: Bool,
		isPreorder: Bool,
		isPurchased: Bool,
		isSideloaded: Bool,
		language: String?,
		lastEngagedDate: Date?,
		rating: Int64?,
		readingProgress: Double,
		releaseDate: Date?,
		sequenceLabel: String?,
		sequenceNumber: Decimal?,
		seriesSortKey: Int?,
		versionNumber: Float?
	) {
		self.assetLogID = assetLogID
		self.collectionMemberships = collectionMemberships
		self.id = id
		self.sortTitle = sortTitle
		self.storeID = storeID
		self.title = title
		self.url = url
		self.author = author
		self.coverAspectRatio = coverAspectRatio
		self.coverURLString = coverURLString
		self.dateFinished = dateFinished
		self.description = description
		self.filePath = filePath
		self.finishedDateKind = finishedDateKind
		self.genreNames = genreNames
		self.hasSpecifiedFinishedDate = hasSpecifiedFinishedDate
		self.isDownloading = isDownloading
		self.isExplicit = isExplicit
		self.isFinished = isFinished
		self.isInSamples = isInSamples
		self.isLocal = isLocal
		self.isManaged = isManaged
		self.isPartOfSeries = isPartOfSeries
		self.isPreorder = isPreorder
		self.isPurchased = isPurchased
		self.isSideloaded = isSideloaded
		self.language = language
		self.lastEngagedDate = lastEngagedDate
		self.rating = rating
		self.readingProgress = readingProgress
		self.releaseDate = releaseDate
		self.sequenceLabel = sequenceLabel
		self.sequenceNumber = sequenceNumber
		self.seriesSortKey = seriesSortKey
		self.versionNumber = versionNumber
	}
}

public protocol CommonLibraryAssetInfoEmbedding {
	var commonInfo: CommonLibraryAssetInfo { get }
}

public extension CommonLibraryAssetInfoEmbedding {
	var assetLogID: String { commonInfo.assetLogID }
	var id: String { commonInfo.id }
	var title: String { commonInfo.title }
	var storeID: String? { commonInfo.storeID }
	var url: URL? { commonInfo.url }
	var genreNames: [String]? { commonInfo.genreNames }
	var collectionMemberships: [String]? { commonInfo.collectionMemberships }
	var author: String { commonInfo.author }
	var description: String? { commonInfo.description }
	var filePath: String? { commonInfo.filePath }
	var language: String? { commonInfo.language }
	var releaseDate: Date? { commonInfo.releaseDate }
	var dateFinished: Date? { commonInfo.dateFinished }
	var hasSpecifiedFinishedDate: Bool { commonInfo.hasSpecifiedFinishedDate }
	var rating: Int64? { commonInfo.rating }
	var versionNumber: Float? { commonInfo.versionNumber }
	var isExplicit: Bool { commonInfo.isExplicit }
	var isFinished: Bool { commonInfo.isFinished }
	var isPreorder: Bool { commonInfo.isPreorder }
	var isInSamples: Bool { commonInfo.isInSamples }
	var isPurchased: Bool { commonInfo.isPurchased }
	var isSideloaded: Bool { commonInfo.isSideloaded }
	var isDownloading: Bool { commonInfo.isDownloading }
	var isLocal: Bool { commonInfo.isLocal }
	var isManaged: Bool { commonInfo.isManaged }
}

public struct CommonLibrarySeriesInfo<Asset> {
	public let assetLogID: String
	public let collectionMemberships: [String]?
	public let id: String
	public let sortTitle: String
	public let storeID: String?
	public let title: String
	public let url: URL?
	public let assets: [Asset]?
	public let authorCount: Int?
	public let authorNames: [String]?
	public let hasTooManyAuthors: Bool?
	public let isExplicit: Bool
	public let isOrdered: Bool
	public let genreNames: [String]?
	public let mappedSeriesInfo: MappedSeriesInfo?
	public let narratorCount: Int?
	public let narratorNames: [String]?
	public let hasTooManyNarrators: Bool?

	public init(
		assetLogID: String,
		collectionMemberships: [String]?,
		id: String,
		sortTitle: String,
		storeID: String?,
		title: String,
		url: URL?,
		assets: [Asset]?,
		authorCount: Int?,
		authorNames: [String]?,
		hasTooManyAuthors: Bool?,
		isExplicit: Bool,
		isOrdered: Bool,
		genreNames: [String]?,
		mappedSeriesInfo: MappedSeriesInfo?,
		narratorCount: Int?,
		narratorNames: [String]?,
		hasTooManyNarrators: Bool?
	) {
		self.assetLogID = assetLogID
		self.collectionMemberships = collectionMemberships
		self.id = id
		self.sortTitle = sortTitle
		self.storeID = storeID
		self.title = title
		self.url = url
		self.assets = assets
		self.authorCount = authorCount
		self.authorNames = authorNames
		self.hasTooManyAuthors = hasTooManyAuthors
		self.isExplicit = isExplicit
		self.isOrdered = isOrdered
		self.genreNames = genreNames
		self.mappedSeriesInfo = mappedSeriesInfo
		self.narratorCount = narratorCount
		self.narratorNames = narratorNames
		self.hasTooManyNarrators = hasTooManyNarrators
	}
}

// MARK: - Concrete Library Info Structs

public struct LibraryPDFInfo: CommonLibraryAssetInfoEmbedding, LibraryAssetInfo {
	public let commonInfo: CommonLibraryAssetInfo
	public var seriesInfo: (any LibrarySeriesInfo)? { nil }

	public init(commonInfo: CommonLibraryAssetInfo) {
		self.commonInfo = commonInfo
	}
}

public struct LibraryBookInfo: CommonLibraryAssetInfoEmbedding, LibraryAssetInfo {
	public enum BookType: Equatable, Hashable, Sendable {
		case epub(version: String?)
		case iba
		case unknown
	}

	public let commonInfo: CommonLibraryAssetInfo
	public let seriesInfo: (any LibrarySeriesInfo)?
	public let kind: ContentKind
	public let type: BookType

	public init(
		commonInfo: CommonLibraryAssetInfo,
		seriesInfo: (any LibrarySeriesInfo)?,
		kind: ContentKind,
		type: BookType
	) {
		self.commonInfo = commonInfo
		self.seriesInfo = seriesInfo
		self.kind = kind
		self.type = type
	}
}

public struct LibraryAudiobookInfo: CommonLibraryAssetInfoEmbedding, LibraryAssetInfo {
	public let commonInfo: CommonLibraryAssetInfo
	public let seriesInfo: (any LibrarySeriesInfo)?
	public let isSG: Bool
	public let supplementalContents: [LibraryPDFInfo]?

	public init(
		commonInfo: CommonLibraryAssetInfo,
		seriesInfo: (any LibrarySeriesInfo)?,
		isSG: Bool,
		supplementalContents: [LibraryPDFInfo]?
	) {
		self.commonInfo = commonInfo
		self.seriesInfo = seriesInfo
		self.isSG = isSG
		self.supplementalContents = supplementalContents
	}
}

public struct LibraryBookSeriesInfo: LibrarySeriesInfo {
	public let commonInfo: CommonLibrarySeriesInfo<LibraryBookInfo>
	public let kind: ContentKind

	public init(commonInfo: CommonLibrarySeriesInfo<LibraryBookInfo>, kind: ContentKind) {
		self.commonInfo = commonInfo
		self.kind = kind
	}

	public var id: String { commonInfo.id }
	public var title: String { commonInfo.title }
	public var storeID: String? { commonInfo.storeID }
	public var url: URL? { commonInfo.url }
	public var genreNames: [String]? { commonInfo.genreNames }
	public var collectionMemberships: [String]? { commonInfo.collectionMemberships }
	public var isOrdered: Bool { commonInfo.isOrdered }
}

public struct LibraryAudiobookSeriesInfo: LibrarySeriesInfo {
	public let commonInfo: CommonLibrarySeriesInfo<LibraryAudiobookInfo>

	public init(commonInfo: CommonLibrarySeriesInfo<LibraryAudiobookInfo>) {
		self.commonInfo = commonInfo
	}

	public var id: String { commonInfo.id }
	public var title: String { commonInfo.title }
	public var storeID: String? { commonInfo.storeID }
	public var url: URL? { commonInfo.url }
	public var genreNames: [String]? { commonInfo.genreNames }
	public var collectionMemberships: [String]? { commonInfo.collectionMemberships }
	public var isOrdered: Bool { commonInfo.isOrdered }
}
