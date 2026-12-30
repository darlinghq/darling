// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@preconcurrency import Foundation

// MARK: - Concrete Content Info Structs & Utilities

public struct BookInfo: AssetInfo {
	public typealias LibraryType = LibraryBookInfo
	public typealias StoreType = MBook

	public let dataSource: ContentDataSource<LibraryBookInfo, MBook>

	public init(dataSource: ContentDataSource<LibraryBookInfo, MBook>) {
		self.dataSource = dataSource
	}

	public var contentKind: ContentKind { libraryData?.kind ?? .regularBook }
	public var assetType: AssetType { .book }
	public var isIBA: Bool { libraryData?.type == .iba }
	public var isRTL: Bool {
		(storeData?.attributes["isRTL"] as? Bool) ?? (contentKind == .manga)
	}
	public var pageCount: Int? {
		(storeData?.attributes["pageCount"] as? NSNumber)?.integerValue
	}
}

public struct AudiobookInfo: AssetInfo {
	public typealias LibraryType = LibraryAudiobookInfo
	public typealias StoreType = MAudiobook

	public let dataSource: ContentDataSource<LibraryAudiobookInfo, MAudiobook>

	public init(dataSource: ContentDataSource<LibraryAudiobookInfo, MAudiobook>) {
		self.dataSource = dataSource
	}

	public var contentKind: ContentKind { .audiobook }
	public var assetType: AssetType { .audiobook }
	public var isSG: Bool { libraryData?.isSG ?? false }
	public var duration: Int64? { (storeData?.attributes["trackTimeMillis"] as? NSNumber)?.longLongValue }
	public var narrator: String? { storeData?.narrator }
}

public struct PDFInfo: AssetInfo {
	public typealias LibraryType = LibraryPDFInfo
	public typealias StoreType = MAsset

	public let dataSource: ContentDataSource<LibraryPDFInfo, MAsset>

	public init(dataSource: ContentDataSource<LibraryPDFInfo, MAsset>) {
		self.dataSource = dataSource
	}

	public var contentKind: ContentKind { .pdf }
	public var assetType: AssetType { .pdf }
}

public struct BookSeriesInfo: SeriesInfo {
	public typealias LibraryType = LibraryBookSeriesInfo
	public typealias StoreType = MBookSeries
	public typealias AssetType = BookInfo

	public let dataSource: ContentDataSource<LibraryBookSeriesInfo, MBookSeries>
	public let additionalStoreAssetsForEnrichment: [MAsset]?

	public init(dataSource: ContentDataSource<LibraryBookSeriesInfo, MBookSeries>) {
		self.dataSource = dataSource
		self.additionalStoreAssetsForEnrichment = nil
	}

	internal init(
		dataSource: ContentDataSource<LibraryBookSeriesInfo, MBookSeries>,
		additionalStoreAssetsForEnrichment: [MAsset]?
	) {
		self.dataSource = dataSource
		self.additionalStoreAssetsForEnrichment = additionalStoreAssetsForEnrichment
	}

	public var seriesType: SeriesType { .book }
	public var contentKind: ContentKind { libraryData?.kind ?? .regularBook }
}

public struct AudiobookSeriesInfo: SeriesInfo {
	public typealias LibraryType = LibraryAudiobookSeriesInfo
	public typealias StoreType = MAudiobookSeries
	public typealias AssetType = AudiobookInfo

	public let dataSource: ContentDataSource<LibraryAudiobookSeriesInfo, MAudiobookSeries>
	public let additionalStoreAssetsForEnrichment: [MAsset]?

	public init(dataSource: ContentDataSource<LibraryAudiobookSeriesInfo, MAudiobookSeries>) {
		self.dataSource = dataSource
		self.additionalStoreAssetsForEnrichment = nil
	}

	internal init(
		dataSource: ContentDataSource<LibraryAudiobookSeriesInfo, MAudiobookSeries>,
		additionalStoreAssetsForEnrichment: [MAsset]?
	) {
		self.dataSource = dataSource
		self.additionalStoreAssetsForEnrichment = additionalStoreAssetsForEnrichment
	}

	public var seriesType: SeriesType { .audiobook }
	public var contentKind: ContentKind { .audiobook }

	public var narratorInfo: SeriesArtistInfo? {
		if let names = storeData?.narratorNames, !names.isEmpty {
			return buildArtistInfo(
				type: .narrator,
				names: names,
				count: storeData?.narratorCount ?? names.count,
				hasTooMany: false
			)
		}
		if let lib = libraryData {
			return buildArtistInfo(
				type: .narrator,
				names: lib.commonInfo.narratorNames,
				count: lib.commonInfo.narratorCount,
				hasTooMany: lib.commonInfo.hasTooManyNarrators
			)
		}
		return nil
	}
}

public enum ContentInfoUtilities {
	public static func assetInfo(libraryAssetInfo: any LibraryAssetInfo) -> (any AssetInfo)? {
		assetInfo(libraryAssetInfo: libraryAssetInfo, storeAsset: nil)
	}

	public static func assetInfo(storeAsset: MAsset) -> (any AssetInfo)? {
		assetInfo(libraryAssetInfo: nil, storeAsset: storeAsset)
	}

	public static func assetInfo(
		libraryAssetInfo: (any LibraryAssetInfo)?,
		storeAsset: MAsset?
	) -> (any AssetInfo)? {
		if let lib = libraryAssetInfo as? LibraryBookInfo {
			if let store = storeAsset as? MBook {
				return BookInfo(dataSource: .libraryAndStore(lib, store))
			}
			return BookInfo(dataSource: .library(lib))
		}
		if let lib = libraryAssetInfo as? LibraryAudiobookInfo {
			if let store = storeAsset as? MAudiobook {
				return AudiobookInfo(dataSource: .libraryAndStore(lib, store))
			}
			return AudiobookInfo(dataSource: .library(lib))
		}
		if let lib = libraryAssetInfo as? LibraryPDFInfo {
			if let store = storeAsset {
				return PDFInfo(dataSource: .libraryAndStore(lib, store))
			}
			return PDFInfo(dataSource: .library(lib))
		}
		if let store = storeAsset as? MBook {
			return BookInfo(dataSource: .store(store))
		}
		if let store = storeAsset as? MAudiobook {
			return AudiobookInfo(dataSource: .store(store))
		}
		return nil
	}

	public static func seriesInfo(librarySeries: any LibrarySeriesInfo) -> (any SeriesInfo)? {
		seriesInfo(librarySeries: librarySeries, storeSeries: nil, additionalStoreAssetsForEnrichment: nil)
	}

	public static func seriesInfo(storeSeries: MSeries) -> (any SeriesInfo)? {
		seriesInfo(librarySeries: nil, storeSeries: storeSeries, additionalStoreAssetsForEnrichment: nil)
	}

	public static func seriesInfo(
		librarySeries: (any LibrarySeriesInfo)?,
		storeSeries: MSeries?
	) -> (any SeriesInfo)? {
		seriesInfo(librarySeries: librarySeries, storeSeries: storeSeries, additionalStoreAssetsForEnrichment: nil)
	}

	public static func seriesInfo(
		librarySeries: (any LibrarySeriesInfo)?,
		storeSeries: MSeries?,
		additionalStoreAssetsForEnrichment: [MAsset]?
	) -> (any SeriesInfo)? {
		if let lib = librarySeries as? LibraryBookSeriesInfo {
			if let store = storeSeries as? MBookSeries {
				return BookSeriesInfo(dataSource: .libraryAndStore(lib, store), additionalStoreAssetsForEnrichment: additionalStoreAssetsForEnrichment)
			}
			return BookSeriesInfo(dataSource: .library(lib), additionalStoreAssetsForEnrichment: additionalStoreAssetsForEnrichment)
		}
		if let lib = librarySeries as? LibraryAudiobookSeriesInfo {
			if let store = storeSeries as? MAudiobookSeries {
				return AudiobookSeriesInfo(dataSource: .libraryAndStore(lib, store), additionalStoreAssetsForEnrichment: additionalStoreAssetsForEnrichment)
			}
			return AudiobookSeriesInfo(dataSource: .library(lib), additionalStoreAssetsForEnrichment: additionalStoreAssetsForEnrichment)
		}
		if let store = storeSeries as? MBookSeries {
			return BookSeriesInfo(dataSource: .store(store), additionalStoreAssetsForEnrichment: additionalStoreAssetsForEnrichment)
		}
		if let store = storeSeries as? MAudiobookSeries {
			return AudiobookSeriesInfo(dataSource: .store(store), additionalStoreAssetsForEnrichment: additionalStoreAssetsForEnrichment)
		}
		return nil
	}
}
