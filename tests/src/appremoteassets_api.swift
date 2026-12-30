// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppRemoteAssets
import CoreGraphics
import Darwin
import Foundation
import UniformTypeIdentifiers

private var passed = 0
private var failures = 0

private func check(_ condition: Bool, _ label: String) {
	if condition {
		passed += 1
	} else {
		fputs("FAIL: \(label)\n", stderr)
		failures += 1
	}
}

private actor StatusRecorder {
	var collected: [DownloadStatus] = []
	func record(_ updates: DownloadStatusUpdates) async {
		for await status in updates {
			collected.append(status)
		}
	}
}

@main
struct AppRemoteAssetsAPITest {
	static func main() async {
		do { try await runAll() } catch {
			fputs("FAIL: unexpected error: \(error)\n", stderr)
			failures += 1
		}
		if failures == 0 {
			print("PASS: appremoteassets_api (\(passed)/\(passed) checks)")
			exit(0)
		} else {
			fputs("FAIL: appremoteassets_api (\(passed) passed, \(failures) failed)\n", stderr)
			exit(1)
		}
	}

	static func runAll() async throws {
		// 1. FrameworkSecurityMode, DeprecationError, DownloadPriority, CacheOptions
		let origMode = FrameworkSecurityMode.shared
		defer { FrameworkSecurityMode.shared = origMode }
		FrameworkSecurityMode.shared = .debug
		check(FrameworkSecurityMode.shared == .debug, "FrameworkSecurityMode.shared setter/getter")
		FrameworkSecurityMode.shared = .standard
		let depErr: Error = DeprecationError(message: "old")
		check(depErr is DeprecationError, "DeprecationError conforms to Error")
		check(DownloadPriority.high != DownloadPriority.medium, "DownloadPriority presets distinct")
		let cacheOpts = ArtifactCacheOptions(retrieval: .cachedIfAvailable, storage: .cachedAsLongAsPossible)
		check(cacheOpts.retrieval == .cachedIfAvailable && cacheOpts.storage == .cachedAsLongAsPossible, "ArtifactCacheOptions")

		// 2. Models, Metadata, AssetReference, AssetFeed, AssetCollection
		let primaryRef = Reference<Artifact>(identifier: "art-1", url: URL(fileURLWithPath: "/tmp/art1.png"))
		let thumbRef = Reference<Artifact>(identifier: "thumb-1")
		let primaryArt = Artifact(fileType: .png, reference: primaryRef)
		let thumbArt = Artifact(fileType: .jpeg, reference: thumbRef)
		let artifacts = AssetArtifacts(primary: primaryArt, thumbnail: thumbArt)
		let thumb = AssetThumbnail(dimensions: CGSize(width: 120, height: 80), backgroundAppearance: .light, reference: thumbRef)
		check(thumb.dimensions.width == 120 && thumb.backgroundAppearance == .light && thumb.reference == thumbRef, "AssetThumbnail properties")
		check(AssetThumbnail.BackgroundAppearance.dark != .light, "BackgroundAppearance cases distinct")
		check(ImageAssetMetadata(dimensions: CGSize(width: 640, height: 480)).dimensions.width == 640, "ImageAssetMetadata")
		check(VideoAssetMetadata(dimensions: CGSize(width: 1920, height: 1080)).dimensions.height == 1080, "VideoAssetMetadata")
		check(VectorImageAssetMetadata(dimensions: CGSize(width: 256, height: 256)).dimensions.width == 256, "VectorImageAssetMetadata")

		let id1 = Asset.ID(id: UUID())
		let id2 = Asset.ID(id: UUID())
		check(id1 == Asset.ID(id: id1.id) && id1 != id2 && id1.description == id1.id.uuidString, "Asset.ID Equatable/Hashable/CustomStringConvertible")
		let tagShape = Asset.Tag(rawValue: "shape")
		let tagPhoto = Asset.Tag(rawValue: "photo")
		check(tagShape.rawValue == "shape" && AssetFeed.Tag.placeholder.rawValue == "placeholder", "Asset.Tag and AssetFeed.Tag")

		let asset1 = Asset(
			id: id1, isPaid: false, accessibilityLabel: "Golden Star", displayDescription: "Star icon",
			tags: [tagShape], keywords: [AssetKeyword(displayName: "Starburst"), AssetKeyword(displayName: "Geometry")],
			metadata: VectorImageAssetMetadata(dimensions: CGSize(width: 100, height: 100)),
			artifacts: artifacts, thumbnail: thumb, similarAssets: []
		)
		let asset2 = Asset(
			id: id2, isPaid: true, accessibilityLabel: "Mountain View", displayDescription: "Alpine photo",
			tags: [tagPhoto], keywords: [AssetKeyword(displayName: "Mountain"), AssetKeyword(displayName: "starburst")],
			metadata: ImageAssetMetadata(dimensions: CGSize(width: 800, height: 600)),
			artifacts: artifacts, thumbnail: thumb, similarAssets: [AssetReference(asset1)]
		)
		let ref1 = AssetReference(asset1)
		let ref2 = AssetReference(asset2)
		check(ref1.id == id1 && ref1.primaryArtifactFileType == .png && !ref1.isPaid && ref1.tags == [tagShape], "AssetReference(Asset)")
		check(asset2.similarAssets == [ref1] && asset1.keywords[0].displayName == "Starburst", "Asset properties")

		// 3. Dedicated AssetService: feeds, collections, pagination, asset lookup, notFound errors
		let service = AssetService()
		_ = AssetService.shared
		let defaultFeed = try await service.feed()
		check(defaultFeed.collections.isEmpty, "Empty AssetService.feed() returns empty feed")

		let colRef = AssetCollectionReference(id: AssetCollection.ID(rawValue: "col-shapes"), displayName: "Starry Shapes", layoutKind: 2)
		let feedID = AssetFeed.ID(rawValue: "feed-main")
		let feedRef = AssetFeedReference(
			id: feedID, displayName: "Featured", iconName: "sparkles",
			tags: [.placeholder], associatedCategorySearchTag: tagShape
		)
		service.registerAsset(asset1)
		service.registerAsset(asset2)
		service.registerCollection(AssetCollectionReference(id: colRef.id, displayName: "Old Name"), assets: [ref1])
		service.registerCollection(colRef, assets: [ref1, ref2])
		service.registerFeed(AssetFeed(id: feedID, collections: []), reference: AssetFeedReference(id: feedID, displayName: "Old"))
		service.registerFeed(AssetFeed(id: feedID, collections: [colRef]), reference: feedRef)

		let feedList = try await service.feedList()
		check(feedList.feeds == [feedRef] && feedRef.iconName == "sparkles" && feedRef.associatedCategorySearchTag == tagShape, "AssetService.feedList() overwrites cleanly")
		check((try await service.feed()).collections == [colRef], "Non-empty AssetService.feed() returns registered feed")
		let fetchedFeed = try await service.feed(for: feedRef)
		check(fetchedFeed.collections == [colRef] && colRef.id.description == "col-shapes" && colRef.layoutKind == 2, "AssetService.feed(for:)")
		let fetchedA1 = try await service.asset(for: ref1)
		let fetchedA2 = try await service.asset(for: id2)
		check(fetchedA1.id == id1 && fetchedA2.isPaid, "AssetService.asset(for:)")

		let col = try await service.collection(for: colRef, assetPageLimit: 0)
		var colPages: [[AssetReference]] = []
		for try await page in col.assetPages { colPages.append(page.items) }
		check(colPages.count == 2 && colPages[0] == [ref1] && colPages[1] == [ref2], "assetPageLimit <= 0 clamps to page size 1")
		let colMax = AsyncPaginated(items: [ref1, ref2], pageSize: Int.max)
		var maxCount = 0
		for try await p in colMax { maxCount += p.items.count }
		check(maxCount == 2, "AsyncPaginated Int.max pageSize avoids overflow")

		do { _ = try await service.asset(for: Asset.ID(id: UUID())); check(false, "missing asset throws") }
		catch AppRemoteAssetsError.notFound { check(true, "missing asset throws AppRemoteAssetsError.notFound") }
		do { _ = try await service.feed(for: AssetFeedReference(id: AssetFeed.ID(rawValue: "missing"), displayName: "X")); check(false, "missing feed throws") }
		catch AppRemoteAssetsError.notFound { check(true, "missing feed throws AppRemoteAssetsError.notFound") }
		do { _ = try await service.collection(for: AssetCollectionReference(id: AssetCollection.ID(rawValue: "missing"), displayName: "X"), assetPageLimit: 1); check(false, "missing col throws") }
		catch AppRemoteAssetsError.notFound { check(true, "missing collection throws AppRemoteAssetsError.notFound") }

		// 4. AssetSearchService: search edge cases + suggestions (empty, tag filter, case dedup, exact highlight)
		let searchSvc = AssetSearchService(assetService: service)
		_ = AssetSearchService()
		let req4 = SearchRequest(query: "star", filters: SearchFilters(assetTags: ["shape"]), pageLimit: 1, collectionLimit: 1)
		let req3 = SearchRequest(query: "star", filters: SearchFilters(assetTags: []), pageLimit: 10)
		check(req3.collectionLimit == nil && req4.collectionLimit == 1, "SearchRequest 3-arg and 4-arg inits")

		let searchRes = try await searchSvc.search(request: req4)
		var searchItems: [SearchResultItem] = []
		for try await page in searchRes.resultPages { searchItems.append(contentsOf: page.items) }
		check(searchItems == [.collection(colRef), .asset(ref1)], "AssetSearchService filters by query and assetTags")

		let noColReq = SearchRequest(query: nil, filters: SearchFilters(assetTags: []), pageLimit: 0, collectionLimit: 0)
		var noColItems: [SearchResultItem] = []
		for try await page in (try await searchSvc.search(request: noColReq)).resultPages { noColItems.append(contentsOf: page.items) }
		check(noColItems == [.asset(ref1), .asset(ref2)], "collectionLimit: 0 excludes collections and nil query returns all assets deterministically")

		check((try await searchSvc.suggestions(for: SearchRequest(query: "   ", filters: SearchFilters(assetTags: []), pageLimit: nil))).isEmpty, "Whitespace query yields empty suggestions")
		let suggestionsAll = try await searchSvc.suggestions(for: req3)
		check(suggestionsAll.count == 1 && suggestionsAll[0].query == "Starburst", "Suggestions deduplicate case-insensitively across assets")
		let suggestionsPhoto = try await searchSvc.suggestions(for: SearchRequest(query: "star", filters: SearchFilters(assetTags: ["photo"]), pageLimit: nil))
		check(suggestionsPhoto.count == 1 && suggestionsPhoto[0].query == "starburst", "Suggestions honor request.filters.assetTags")
		let runs = Array(suggestionsAll[0].attributedQuery.runs)
		let matchedSubstr = runs.filter { $0[SearchQueryMatchAttribute.self] == true }.map { String(suggestionsAll[0].attributedQuery[$0.range].characters) }.joined()
		let unmatchedSubstr = runs.filter { $0[SearchQueryMatchAttribute.self] == nil }.map { String(suggestionsAll[0].attributedQuery[$0.range].characters) }.joined()
		check(matchedSubstr == "Star" && unmatchedSubstr == "burst", "SearchQueryMatchAttribute highlights only matched prefix")

		// 5. ArtifactDownloader: registered file, fileURL fallback, missing failure, cancellation
		let downloader = ArtifactDownloader(label: "test-dl")
		let registeredFile = ArtifactFile(fileURL: URL(fileURLWithPath: "/tmp/thumb1.jpg"))
		downloader.registerArtifact(registeredFile, for: thumbRef)

		let recOK = StatusRecorder()
		let dl1 = try await downloader.download(artifactAt: thumbRef, priority: .high, cache: cacheOpts) { updates in
			await recOK.record(updates)
		}
		let statusesOK = await recOK.collected
		check(dl1.fileURL == registeredFile.fileURL && statusesOK == [.enqueued, .downloading(progress: 1.0), .downloaded],
			"ArtifactDownloader returns registered file and streams statuses")

		let dl2 = try await downloader.download(artifactAt: primaryRef, priority: .medium, cache: cacheOpts, handleStatusUpdates: nil)
		check(dl2.fileURL == primaryRef.url, "ArtifactDownloader returns local fileURL reference")

		let recFail = StatusRecorder()
		do {
			let remoteRef = Reference<Artifact>(identifier: "remote", url: URL(string: "https://example.invalid/art.png"))
			_ = try await downloader.download(artifactAt: remoteRef, priority: .medium, cache: cacheOpts) { updates in
				await recFail.record(updates)
			}
			check(false, "non-file remote artifact throws")
		} catch AppRemoteAssetsError.notFound {
			let failStatuses = await recFail.collected
			check(failStatuses == [.enqueued, .failed], "non-file artifact streams .failed and throws .notFound")
		}

		let cancelOK: Bool = await {
			let recCancel = StatusRecorder()
			let t = Task { () -> Bool in
				while !Task.isCancelled { try? await Task.sleep(nanoseconds: 1_000_000) }
				var iter = col.assetPages.makeAsyncIterator()
				let pagCancelled: Bool
				do { _ = try await iter.next(); pagCancelled = false } catch is CancellationError { pagCancelled = true } catch { pagCancelled = false }
				do {
					_ = try await downloader.download(artifactAt: thumbRef, priority: .high, cache: cacheOpts) { updates in
						await recCancel.record(updates)
					}
					return false
				} catch is CancellationError {
					let cancelStatuses = await recCancel.collected
					return pagCancelled && cancelStatuses == [.cancelled]
				} catch {
					return false
				}
			}
			t.cancel()
			return await t.value
		}()
		check(cancelOK, "AsyncPaginated and ArtifactDownloader honor Task cancellation")

		// 6. Verify all 169 exported target symbols on the loaded AppRemoteAssets image via dlsym
		let fwPath = "/System/Library/PrivateFrameworks/AppRemoteAssets.framework/Versions/A/AppRemoteAssets"
		let handle = dlopen(fwPath, RTLD_NOW)
		check(handle != nil, "dlopen(AppRemoteAssets) succeeded")
		if let handle {
			let requiredSymbols: [String] = [
				"$s15AppRemoteAssets12ArtifactFileV7fileURL10Foundation0G0Vvg", "$s15AppRemoteAssets12ArtifactFileVMa",
				"$s15AppRemoteAssets12ArtifactFileVMn", "$s15AppRemoteAssets12AssetKeywordV11displayNameSSvg",
				"$s15AppRemoteAssets12AssetKeywordVMa", "$s15AppRemoteAssets12AssetServiceC10collection3for14assetPageLimitAA0D10CollectionVAA0dK9ReferenceV_SitYaKF",
				"$s15AppRemoteAssets12AssetServiceC10collection3for14assetPageLimitAA0D10CollectionVAA0dK9ReferenceV_SitYaKFTu", "$s15AppRemoteAssets12AssetServiceC4feed3forAA0D4FeedVAA0dH9ReferenceV_tYaKF",
				"$s15AppRemoteAssets12AssetServiceC4feed3forAA0D4FeedVAA0dH9ReferenceV_tYaKFTu", "$s15AppRemoteAssets12AssetServiceC4feedAA0D4FeedVyYaKF",
				"$s15AppRemoteAssets12AssetServiceC4feedAA0D4FeedVyYaKFTu", "$s15AppRemoteAssets12AssetServiceC5asset3forAA0D0VAA0D9ReferenceV_tYaKF",
				"$s15AppRemoteAssets12AssetServiceC5asset3forAA0D0VAA0D9ReferenceV_tYaKFTu", "$s15AppRemoteAssets12AssetServiceC5asset3forAA0D0VAG2IDV_tYaKF",
				"$s15AppRemoteAssets12AssetServiceC5asset3forAA0D0VAG2IDV_tYaKFTu", "$s15AppRemoteAssets12AssetServiceC6sharedACvgZ",
				"$s15AppRemoteAssets12AssetServiceC8feedListAA0d4FeedG0VyYaKF", "$s15AppRemoteAssets12AssetServiceC8feedListAA0d4FeedG0VyYaKFTu",
				"$s15AppRemoteAssets12AssetServiceCMa", "$s15AppRemoteAssets12SearchResultV11resultPagesAA14AsyncPaginatedVyAA0dE4ItemOGvg",
				"$s15AppRemoteAssets12SearchResultVMa", "$s15AppRemoteAssets13AssetFeedListV5feedsSayAA0dE9ReferenceVGvg",
				"$s15AppRemoteAssets13AssetFeedListVMa", "$s15AppRemoteAssets13SearchFiltersV9assetTagsACSaySSG_tcfC",
				"$s15AppRemoteAssets13SearchFiltersVMa", "$s15AppRemoteAssets13SearchRequestV5query7filters9pageLimit010collectionI0ACSSSg_AA0D7FiltersVSiSgAKtcfC",
				"$s15AppRemoteAssets13SearchRequestV5query7filters9pageLimitACSSSg_AA0D7FiltersVSiSgtcfC", "$s15AppRemoteAssets13SearchRequestVMa",
				"$s15AppRemoteAssets14AssetArtifactsV7primaryAA8ArtifactVvg", "$s15AppRemoteAssets14AssetArtifactsV9thumbnailAA8ArtifactVvg",
				"$s15AppRemoteAssets14AssetArtifactsVMa", "$s15AppRemoteAssets14AssetReferenceV18accessibilityLabelSSSgvg",
				"$s15AppRemoteAssets14AssetReferenceV18displayDescriptionSSSgvg", "$s15AppRemoteAssets14AssetReferenceV23primaryArtifactFileType07UniformI11Identifiers6UTTypeVvg",
				"$s15AppRemoteAssets14AssetReferenceV2idAA0D0V2IDVvg", "$s15AppRemoteAssets14AssetReferenceV4tagsSayAA0D0V3TagVGvg",
				"$s15AppRemoteAssets14AssetReferenceV6isPaidSbvg", "$s15AppRemoteAssets14AssetReferenceV8sourceID10Foundation4UUIDVvg",
				"$s15AppRemoteAssets14AssetReferenceV9thumbnailAA0D9ThumbnailVvg", "$s15AppRemoteAssets14AssetReferenceVMa",
				"$s15AppRemoteAssets14AssetReferenceVMn", "$s15AppRemoteAssets14AssetReferenceVSQAAMc",
				"$s15AppRemoteAssets14AssetReferenceVyAcA0D0VcfC", "$s15AppRemoteAssets14AssetThumbnailV10dimensionsSo6CGSizeVvg",
				"$s15AppRemoteAssets14AssetThumbnailV20BackgroundAppearanceO4darkyA2EmFWC", "$s15AppRemoteAssets14AssetThumbnailV20BackgroundAppearanceO5lightyA2EmFWC",
				"$s15AppRemoteAssets14AssetThumbnailV20BackgroundAppearanceOMa", "$s15AppRemoteAssets14AssetThumbnailV20BackgroundAppearanceOMn",
				"$s15AppRemoteAssets14AssetThumbnailV20BackgroundAppearanceOSQAAMc", "$s15AppRemoteAssets14AssetThumbnailV20backgroundAppearanceAC010BackgroundG0OSgvg",
				"$s15AppRemoteAssets14AssetThumbnailV9referenceAA9ReferenceVyAA8ArtifactVGvg", "$s15AppRemoteAssets14AssetThumbnailVMa",
				"$s15AppRemoteAssets14AsyncPaginatedV04makeD8IteratorAC0dG0Vyx_GyF", "$s15AppRemoteAssets14AsyncPaginatedV0D8IteratorV4nextAA4PageVyxGSgyYaKF",
				"$s15AppRemoteAssets14AsyncPaginatedV0D8IteratorV4nextAA4PageVyxGSgyYaKFTu", "$s15AppRemoteAssets14AsyncPaginatedV0D8IteratorVMa",
				"$s15AppRemoteAssets14AsyncPaginatedV0D8IteratorVMn", "$s15AppRemoteAssets14AsyncPaginatedV0D8IteratorVyx_GScIAAMc",
				"$s15AppRemoteAssets14AsyncPaginatedVMa", "$s15AppRemoteAssets14AsyncPaginatedVMn",
				"$s15AppRemoteAssets14DownloadStatusO10downloadedyA2CmFWC", "$s15AppRemoteAssets14DownloadStatusO11downloadingyACSd_tcACmFWC",
				"$s15AppRemoteAssets14DownloadStatusO6failedyA2CmFWC", "$s15AppRemoteAssets14DownloadStatusO8enqueuedyA2CmFWC",
				"$s15AppRemoteAssets14DownloadStatusO9cancelledyA2CmFWC", "$s15AppRemoteAssets14DownloadStatusOMa",
				"$s15AppRemoteAssets14DownloadStatusOMn", "$s15AppRemoteAssets15AssetCollectionV10assetPagesAA14AsyncPaginatedVyAA0D9ReferenceVGvg",
				"$s15AppRemoteAssets15AssetCollectionV2IDV11descriptionSSvg", "$s15AppRemoteAssets15AssetCollectionV2IDVMa",
				"$s15AppRemoteAssets15AssetCollectionVMa", "$s15AppRemoteAssets16DeprecationErrorVMa",
				"$s15AppRemoteAssets16DeprecationErrorVs0E0AAMc", "$s15AppRemoteAssets16DownloadPriorityV4highACvgZ",
				"$s15AppRemoteAssets16DownloadPriorityV6mediumACvgZ", "$s15AppRemoteAssets16DownloadPriorityVMa",
				"$s15AppRemoteAssets16SearchResultItemO10collectionyAcA24AssetCollectionReferenceVcACmFWC", "$s15AppRemoteAssets16SearchResultItemO5assetyAcA14AssetReferenceVcACmFWC",
				"$s15AppRemoteAssets16SearchResultItemOMa", "$s15AppRemoteAssets16SearchResultItemOMn",
				"$s15AppRemoteAssets16SearchSuggestionV15attributedQuery10Foundation16AttributedStringVvg", "$s15AppRemoteAssets16SearchSuggestionV5querySSvg",
				"$s15AppRemoteAssets16SearchSuggestionVMa", "$s15AppRemoteAssets16SearchSuggestionVMn",
				"$s15AppRemoteAssets17AssetMetadataTypeMp", "$s15AppRemoteAssets18ArtifactDownloaderC5labelACSS_tcfC",
				"$s15AppRemoteAssets18ArtifactDownloaderC8download10artifactAt8priority5cache19handleStatusUpdatesAA0D4FileVAA9ReferenceVyAA0D0VG_AA16DownloadPriorityVAA0D12CacheOptionsVyAA0plM0VYaYbcSgtYaKF", "$s15AppRemoteAssets18ArtifactDownloaderC8download10artifactAt8priority5cache19handleStatusUpdatesAA0D4FileVAA9ReferenceVyAA0D0VG_AA16DownloadPriorityVAA0D12CacheOptionsVyAA0plM0VYaYbcSgtYaKFTu",
				"$s15AppRemoteAssets18ArtifactDownloaderCMa", "$s15AppRemoteAssets18AssetFeedReferenceV11displayNameSSvg",
				"$s15AppRemoteAssets18AssetFeedReferenceV27associatedCategorySearchTagAA0D0V0J0VSgvg", "$s15AppRemoteAssets18AssetFeedReferenceV2idAA0dE0V2IDVvg",
				"$s15AppRemoteAssets18AssetFeedReferenceV4tagsSayAA0dE0V3TagVGvg", "$s15AppRemoteAssets18AssetFeedReferenceV8iconNameSSvg",
				"$s15AppRemoteAssets18AssetFeedReferenceV8sourceID10Foundation4UUIDVvg", "$s15AppRemoteAssets18AssetFeedReferenceVMa",
				"$s15AppRemoteAssets18AssetFeedReferenceVMn", "$s15AppRemoteAssets18AssetSearchServiceC11suggestions3forSayAA0E10SuggestionVGAA0E7RequestV_tYaKF",
				"$s15AppRemoteAssets18AssetSearchServiceC11suggestions3forSayAA0E10SuggestionVGAA0E7RequestV_tYaKFTu", "$s15AppRemoteAssets18AssetSearchServiceC6search7requestAA0E6ResultVAA0E7RequestV_tYaKF",
				"$s15AppRemoteAssets18AssetSearchServiceC6search7requestAA0E6ResultVAA0E7RequestV_tYaKFTu", "$s15AppRemoteAssets18AssetSearchServiceCACycfC",
				"$s15AppRemoteAssets18AssetSearchServiceCMa", "$s15AppRemoteAssets18ImageAssetMetadataV10dimensionsSo6CGSizeVvg",
				"$s15AppRemoteAssets18ImageAssetMetadataVMa", "$s15AppRemoteAssets18VideoAssetMetadataV10dimensionsSo6CGSizeVvg",
				"$s15AppRemoteAssets18VideoAssetMetadataVMa", "$s15AppRemoteAssets20ArtifactCacheOptionsV9retrieval7storageAcA0dE15RetrievalPolicyO_AA0de7StorageJ0OtcfC",
				"$s15AppRemoteAssets20ArtifactCacheOptionsVMa", "$s15AppRemoteAssets21DownloadStatusUpdatesV13AsyncIteratorVMa",
				"$s15AppRemoteAssets21DownloadStatusUpdatesV13AsyncIteratorVScIAAMc", "$s15AppRemoteAssets21DownloadStatusUpdatesV17makeAsyncIteratorAC0hI0VyF",
				"$s15AppRemoteAssets21FrameworkSecurityModeO5debugyA2CmFWC", "$s15AppRemoteAssets21FrameworkSecurityModeO6sharedACvsZ",
				"$s15AppRemoteAssets21FrameworkSecurityModeOMa", "$s15AppRemoteAssets24AssetCollectionReferenceV10layoutKindSiSgvg",
				"$s15AppRemoteAssets24AssetCollectionReferenceV11displayNameSSvg", "$s15AppRemoteAssets24AssetCollectionReferenceV2idAA0dE0V2IDVvg",
				"$s15AppRemoteAssets24AssetCollectionReferenceV8sourceID10Foundation4UUIDVvg", "$s15AppRemoteAssets24AssetCollectionReferenceVMa",
				"$s15AppRemoteAssets24AssetCollectionReferenceVMn", "$s15AppRemoteAssets24VectorImageAssetMetadataV10dimensionsSo6CGSizeVvg",
				"$s15AppRemoteAssets24VectorImageAssetMetadataVMa", "$s15AppRemoteAssets25SearchQueryMatchAttributeV10Foundation19AttributedStringKeyAAMc",
				"$s15AppRemoteAssets25SearchQueryMatchAttributeVMa", "$s15AppRemoteAssets26ArtifactCacheStoragePolicyO012cachedAsLongI8PossibleACvgZ",
				"$s15AppRemoteAssets26ArtifactCacheStoragePolicyOMa", "$s15AppRemoteAssets28ArtifactCacheRetrievalPolicyO17cachedIfAvailableyA2CmFWC",
				"$s15AppRemoteAssets28ArtifactCacheRetrievalPolicyOMa", "$s15AppRemoteAssets4PageV5itemsSayxGvg",
				"$s15AppRemoteAssets4PageVMa", "$s15AppRemoteAssets4PageVMn",
				"$s15AppRemoteAssets5AssetV07similarC0SayAA0D9ReferenceVGvg", "$s15AppRemoteAssets5AssetV18accessibilityLabelSSSgvg",
				"$s15AppRemoteAssets5AssetV18displayDescriptionSSSgvg", "$s15AppRemoteAssets5AssetV2IDV2eeoiySbAE_AEtFZ",
				"$s15AppRemoteAssets5AssetV2IDV2id10Foundation4UUIDVvg", "$s15AppRemoteAssets5AssetV2IDV2idAE10Foundation4UUIDV_tcfC",
				"$s15AppRemoteAssets5AssetV2IDVMa", "$s15AppRemoteAssets5AssetV2IDVMn",
				"$s15AppRemoteAssets5AssetV2IDVSHAAMc", "$s15AppRemoteAssets5AssetV2IDVSQAAMc",
				"$s15AppRemoteAssets5AssetV2IDVs23CustomStringConvertibleAAMc", "$s15AppRemoteAssets5AssetV2idAC2IDVvg",
				"$s15AppRemoteAssets5AssetV3TagV8rawValueSSvg", "$s15AppRemoteAssets5AssetV3TagVMa",
				"$s15AppRemoteAssets5AssetV3TagVMn", "$s15AppRemoteAssets5AssetV3TagVSYAAMc",
				"$s15AppRemoteAssets5AssetV6isPaidSbvg", "$s15AppRemoteAssets5AssetV8keywordsSayAA0D7KeywordVGvg",
				"$s15AppRemoteAssets5AssetV8metadataAA0D12MetadataType_pvg", "$s15AppRemoteAssets5AssetV9artifactsAA0D9ArtifactsVvg",
				"$s15AppRemoteAssets5AssetVMa", "$s15AppRemoteAssets5AssetVMn",
				"$s15AppRemoteAssets8ArtifactV8fileType07UniformF11Identifiers6UTTypeVvg", "$s15AppRemoteAssets8ArtifactV9referenceAA9ReferenceVyACGvg",
				"$s15AppRemoteAssets8ArtifactVMa", "$s15AppRemoteAssets8ArtifactVMn",
				"$s15AppRemoteAssets9AssetFeedV11collectionsSayAA0D19CollectionReferenceVGvg", "$s15AppRemoteAssets9AssetFeedV2IDVMa",
				"$s15AppRemoteAssets9AssetFeedV2IDVMn", "$s15AppRemoteAssets9AssetFeedV2IDVSHAAMc",
				"$s15AppRemoteAssets9AssetFeedV2IDVSQAAMc", "$s15AppRemoteAssets9AssetFeedV3TagV11placeholderAEvgZ",
				"$s15AppRemoteAssets9AssetFeedV3TagV8rawValueSSvg", "$s15AppRemoteAssets9AssetFeedV3TagVMa",
				"$s15AppRemoteAssets9AssetFeedV3TagVSQAAMc", "$s15AppRemoteAssets9AssetFeedVMa",
				"$s15AppRemoteAssets9ReferenceVMn",
			]
			check(requiredSymbols.count == 169, "dlsym table contains all 169 symbols")
			for sym in requiredSymbols {
				check(dlsym(handle, sym) != nil, "dlsym(\(sym))")
			}
			dlclose(handle)
		}
	}
}
