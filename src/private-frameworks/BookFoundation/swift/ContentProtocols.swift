// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import BookFoundationShim
import CoreGraphics
@preconcurrency import Foundation

// MARK: - ContentInfo, AssetInfo & SeriesInfo Protocols

public protocol ContentInfo {
	associatedtype LibraryType: LibraryContentInfo
	associatedtype StoreType: MResource

	var dataSource: ContentDataSource<LibraryType, StoreType> { get }
	init(dataSource: ContentDataSource<LibraryType, StoreType>)
}

public extension ContentInfo {
	var libraryData: LibraryType? { dataSource.libraryData }
	var storeData: StoreType? { dataSource.storeData }

	var id: String {
		libraryData?.id ?? storeData?.id ?? ""
	}

	var title: String {
		if let t = libraryData?.title, !t.isEmpty {
			return t
		}
		if let asset = storeData as? MAsset {
			return asset.name
		}
		if let series = storeData as? MSeries {
			return series.name
		}
		return ""
	}

	var genres: [GenreInfo]? {
		if let store = storeData, let mGenres: [MGenre] = store.resources(for: .genres), !mGenres.isEmpty {
			return mGenres.map { GenreInfo(id: $0.id, name: $0.name) }
		}
		if let names = libraryData?.genreNames {
			return names.map { GenreInfo(id: nil, name: $0) }
		}
		return nil
	}

	func topLevelPrimaryGenre(withExtraRootWithID extraRootID: String? = nil) -> GenreInfo? {
		guard let list = genres, !list.isEmpty else { return nil }
		if let extraRootID {
			if let match = list.first(where: { $0.id != extraRootID }) {
				return match
			}
		}
		return list.first
	}

	func enrichingDataSource(with storeData: StoreType) -> Self {
		if let lib = libraryData {
			return Self(dataSource: .libraryAndStore(lib, storeData))
		}
		return Self(dataSource: .store(storeData))
	}
}

public protocol AssetInfo: ContentInfo where LibraryType: LibraryAssetInfo, StoreType: MAsset {
	var contentKind: ContentKind { get }
	var assetType: AssetType { get }
}

private func commonAssetInfo(from libraryData: Any?) -> CommonLibraryAssetInfo? {
	(libraryData as? any CommonLibraryAssetInfoEmbedding)?.commonInfo
}

public extension AssetInfo {
	var title: String {
		if let t = libraryData?.title, !t.isEmpty { return t }
		return storeData?.name ?? ""
	}

	var author: String {
		if let a = libraryData?.author, !a.isEmpty { return a }
		return storeData?.artistName ?? ""
	}

	var authors: [AssetArtistInfo]? {
		if let list = storeData?.authors, !list.isEmpty {
			return list.map { AssetArtistInfo(id: $0.id, name: $0.name) }
		}
		return nil
	}

	var isExplicit: Bool {
		if let lib = libraryData { return lib.isExplicit }
		return (storeData?.attributes["contentRating"] as? String) == "explicit"
	}

	var isFinished: Bool? { libraryData?.isFinished }
	var isPreorder: Bool { libraryData?.isPreorder ?? ((storeData?.attributes["isPreorder"] as? Bool) ?? false) }
	var isInSamples: Bool? { libraryData?.isInSamples }
	var isPurchased: Bool? { libraryData?.isPurchased }
	var isSideloaded: Bool? { libraryData?.isSideloaded }
	var isFree: Bool? {
		if let p = price { return p == 0 }
		return nil
	}

	var releaseDate: Date? { libraryData?.releaseDate }
	var expectedDate: Date? { libraryData?.releaseDate }
	var dateFinished: Date? { libraryData?.dateFinished }
	var hasSpecifiedFinishedDate: Bool? { libraryData?.hasSpecifiedFinishedDate }
	var finishedDateKind: FinishedDateKind? { commonAssetInfo(from: libraryData)?.finishedDateKind }
	var lastEngagedDate: Date? { commonAssetInfo(from: libraryData)?.lastEngagedDate }
	var readingProgress: Double { commonAssetInfo(from: libraryData)?.readingProgress ?? 0.0 }

	var coverURLString: String? {
		commonAssetInfo(from: libraryData)?.coverURLString
			?? (storeData?.artwork["url"] as? String)
	}

	var defaultCoverAspectRatio: CGFloat {
		assetType == .audiobook ? 1.0 : (2.0 / 3.0)
	}

	var coverAspectRatio: CGFloat {
		if let ratio = commonAssetInfo(from: libraryData)?.coverAspectRatio, ratio.isFinite, ratio > 0 {
			return CGFloat(ratio)
		}
		if let w = storeData?.width, let h = storeData?.height, w.isFinite, h.isFinite, w > 0, h > 0 {
			return w / h
		}
		return defaultCoverAspectRatio
	}

	var standardDescription: String? {
		libraryData?.description ?? (storeData?.attributes["description"] as? String)
	}

	var publisherName: String? { storeData?.publisherName }
	var editionKind: String? { storeData?.attributes["editionKind"] as? String }
	var bookWorkTitle: String? { storeData?.attributes["workName"] as? String }
	var seriesName: String? { libraryData?.seriesInfo?.title ?? storeData?.seriesResource?.name }
	var sequenceLabel: String? { commonAssetInfo(from: libraryData)?.sequenceLabel }
	var sequenceNumber: Decimal? { commonAssetInfo(from: libraryData)?.sequenceNumber ?? storeData?.sequenceNumber }
	var seriesSortKey: Int? { commonAssetInfo(from: libraryData)?.seriesSortKey }
	var isPartOfSeries: Bool? { commonAssetInfo(from: libraryData)?.isPartOfSeries ?? (storeData?.seriesResource != nil ? true : nil) }

	var seriesOrdering: SeriesOrdering {
		if let s = libraryData?.seriesInfo {
			return s.isOrdered ? .orderedSeries : .unorderedSeries
		}
		if let s = storeData?.seriesResource {
			return s.isOrdered ? .orderedSeries : .unorderedSeries
		}
		return (isPartOfSeries == true) ? .notAvailable : .nonSeries
	}

	var previewURL: URL? {
		(storeData?.attributes["previewUrl"] as? String).flatMap(URL.init(string:))
	}

	var sharableURL: URL? {
		libraryData?.url ?? storeData?.url
	}

	var bookSampleDownloadURL: URL? {
		(storeData?.attributes["sampleUrl"] as? String).flatMap(URL.init(string:))
	}

	var serverData: [AnyHashable: Any]? {
		storeData?.underlyingJSON
	}

	var price: Double? {
		(storeData?.attributes["price"] as? NSNumber)?.doubleValue
	}

	var priceFormatted: String? {
		storeData?.attributes["priceFormatted"] as? String
	}

	var featuredEditions: [any AssetInfo]? {
		storeData?.featuredEditions?.compactMap { ContentInfoUtilities.assetInfo(storeAsset: $0) }
	}

	var supportsUnifiedProductPage: Bool {
		assetType != .pdf
	}

	func enrich(with seriesInfo: any SeriesInfo) -> any AssetInfo {
		_ = seriesInfo
		return self
	}
}

public protocol SeriesInfo: ContentInfo where LibraryType: LibrarySeriesInfo, StoreType: MSeries {
	associatedtype AssetType: AssetInfo

	var seriesType: SeriesType { get }
	var contentKind: ContentKind { get }
	var additionalStoreAssetsForEnrichment: [MAsset]? { get }
}

internal func buildArtistInfo(
	type: SeriesArtistInfo.ArtistType,
	names: [String]?,
	count: Int?,
	hasTooMany: Bool?
) -> SeriesArtistInfo? {
	let tooMany = hasTooMany ?? false
	let resolvedCount = count ?? names?.count ?? 0
	guard tooMany || resolvedCount > 0 || (names?.isEmpty == false) else {
		return nil
	}
	let plurality: SeriesArtistInfo.ArtistPlurality
	if tooMany {
		plurality = .variousArtists
	} else {
		switch resolvedCount {
		case ...1: plurality = .oneArtist
		case 2: plurality = .twoArtists
		case 3: plurality = .threeArtists
		default: plurality = .fourOrMoreArtists
		}
	}
	return SeriesArtistInfo(
		artistType: type,
		artistPlurality: plurality,
		names: names,
		totalArtistCount: resolvedCount
	)
}

public extension SeriesInfo {
	var isOrdered: Bool {
		libraryData?.isOrdered ?? storeData?.isOrdered ?? false
	}

	var isExplicit: Bool {
		if let lib = libraryData as? LibraryBookSeriesInfo { return lib.commonInfo.isExplicit }
		if let lib = libraryData as? LibraryAudiobookSeriesInfo { return lib.commonInfo.isExplicit }
		return (storeData?.attributes["contentRating"] as? String) == "explicit"
	}

	var url: URL {
		libraryData?.url
			?? storeData?.url
			?? URL(string: "https://example.invalid/series/id\(id)")
			?? URL(fileURLWithPath: "/")
	}

	var authorInfo: SeriesArtistInfo? {
		if let authors = storeData?.authors, !authors.isEmpty {
			let names = authors.map(\.name)
			return buildArtistInfo(type: .author, names: names, count: names.count, hasTooMany: false)
		}
		if let lib = libraryData as? LibraryBookSeriesInfo {
			return buildArtistInfo(
				type: .author,
				names: lib.commonInfo.authorNames,
				count: lib.commonInfo.authorCount,
				hasTooMany: lib.commonInfo.hasTooManyAuthors
			)
		}
		if let lib = libraryData as? LibraryAudiobookSeriesInfo {
			return buildArtistInfo(
				type: .author,
				names: lib.commonInfo.authorNames,
				count: lib.commonInfo.authorCount,
				hasTooMany: lib.commonInfo.hasTooManyAuthors
			)
		}
		return nil
	}

	var mappedSeriesInfo: MappedSeriesInfo? {
		if let lib = libraryData as? LibraryBookSeriesInfo, let mapped = lib.commonInfo.mappedSeriesInfo {
			return mapped
		}
		if let lib = libraryData as? LibraryAudiobookSeriesInfo, let mapped = lib.commonInfo.mappedSeriesInfo {
			return mapped
		}
		if let sparse = storeData?.mappedSeries {
			let kind: ContentKind = sparse.type == .audiobookSeries ? .audiobook : .regularBook
			return MappedSeriesInfo(id: sparse.id, contentKind: kind)
		}
		return nil
	}

	var assets: [AssetType] {
		var result: [AssetType] = []
		if let lib = libraryData as? LibraryBookSeriesInfo, let items = lib.commonInfo.assets {
			for item in items {
				if let typed = BookInfo(dataSource: .library(item)) as? AssetType {
					result.append(typed)
				}
			}
		} else if let lib = libraryData as? LibraryAudiobookSeriesInfo, let items = lib.commonInfo.assets {
			for item in items {
				if let typed = AudiobookInfo(dataSource: .library(item)) as? AssetType {
					result.append(typed)
				}
			}
		}
		if result.isEmpty {
			let storeList = storeData?.assets
			let fallback = (storeList?.isEmpty == false) ? storeList : additionalStoreAssetsForEnrichment
			if let storeAssets = fallback {
				for item in storeAssets {
					if let info = ContentInfoUtilities.assetInfo(storeAsset: item) as? AssetType {
						result.append(info)
					}
				}
			}
		}
		return result
	}

	var assetCount: Int? {
		storeData?.itemCountForDisplay ?? (assets.isEmpty ? nil : assets.count)
	}

	var assetMinimumCount: Int? {
		let count = assets.count
		return count > 0 ? count : assetCount
	}

	var contentsForArtwork: [any AssetInfo]? {
		let list: [any AssetInfo] = assets
		if !list.isEmpty { return list }
		return storeData?.contentsForArtwork?.compactMap { ContentInfoUtilities.assetInfo(storeAsset: $0) }
	}

	var currentSortOrder: SeriesListSortOrder {
		isOrdered ? .ascending : .releaseDate
	}

	var nextHref: String? {
		storeData?.attributes["next"] as? String
	}
}
