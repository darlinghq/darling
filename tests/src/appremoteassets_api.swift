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

private func failsOffline<T>(_ body: () async throws -> T) async -> Bool {
	do {
		_ = try await body()
		return false
	} catch let error as URLError {
		return error.code == .notConnectedToInternet
	} catch {
		return false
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
		let localURL = URL(fileURLWithPath: NSTemporaryDirectory()).appendingPathComponent("ara-\(UUID().uuidString).png")
		check(FileManager.default.createFile(atPath: localURL.path, contents: Data()), "create local artifact")
		defer { try? FileManager.default.removeItem(at: localURL) }
		let primaryRef = Reference<Artifact>(identifier: "art-1", url: localURL)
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

		// 3. AssetService: there is no service, so every query fails
		let service = AssetService()
		let colRef = AssetCollectionReference(id: AssetCollection.ID(rawValue: "col-shapes"), displayName: "Starry Shapes", layoutKind: 2)
		let feedRef = AssetFeedReference(
			id: AssetFeed.ID(rawValue: "feed-main"), displayName: "Featured", iconName: "sparkles",
			tags: [.placeholder], associatedCategorySearchTag: tagShape
		)
		check(feedRef.iconName == "sparkles" && feedRef.associatedCategorySearchTag == tagShape, "AssetFeedReference properties")
		check(colRef.id.description == "col-shapes" && colRef.layoutKind == 2, "AssetCollectionReference properties")
		check(await failsOffline { try await service.feedList() }, "AssetService.feedList() fails")
		check(await failsOffline { try await service.feed() }, "AssetService.feed() fails")
		check(await failsOffline { try await AssetService.shared.feed() }, "AssetService.shared.feed() fails")
		check(await failsOffline { try await service.feed(for: feedRef) }, "AssetService.feed(for:) fails")
		check(await failsOffline { try await service.collection(for: colRef, assetPageLimit: 1) }, "AssetService.collection fails")
		check(await failsOffline { try await service.asset(for: ref1) }, "AssetService.asset(for: reference) fails")
		check(await failsOffline { try await service.asset(for: id2) }, "AssetService.asset(for: id) fails")

		let pages = AsyncPaginated(items: [ref1, ref2], pageSize: 0)
		var colPages: [[AssetReference]] = []
		for try await page in pages { colPages.append(page.items) }
		check(colPages.count == 2 && colPages[0] == [ref1] && colPages[1] == [ref2], "pageSize <= 0 clamps to page size 1")
		let colMax = AsyncPaginated(items: [ref1, ref2], pageSize: Int.max)
		var maxCount = 0
		for try await p in colMax { maxCount += p.items.count }
		check(maxCount == 2, "AsyncPaginated Int.max pageSize avoids overflow")

		// 4. AssetSearchService: fails in the same way
		let searchSvc = AssetSearchService()
		let req4 = SearchRequest(query: "star", filters: SearchFilters(assetTags: ["shape"]), pageLimit: 1, collectionLimit: 1)
		let req3 = SearchRequest(query: "star", filters: SearchFilters(assetTags: []), pageLimit: 10)
		check(req3.collectionLimit == nil && req4.collectionLimit == 1, "SearchRequest 3-arg and 4-arg inits")
		check(await failsOffline { try await searchSvc.search(request: req4) }, "AssetSearchService.search fails")
		check(await failsOffline { try await searchSvc.suggestions(for: req3) }, "AssetSearchService.suggestions fails")

		// 5. ArtifactDownloader: registered file, fileURL fallback, missing failure, cancellation
		let downloader = ArtifactDownloader(label: "test-dl")
		let recOK = StatusRecorder()
		let dl1 = try await downloader.download(artifactAt: primaryRef, priority: .high, cache: cacheOpts) { updates in
			await recOK.record(updates)
		}
		let statusesOK = await recOK.collected
		check(dl1.fileURL == localURL && statusesOK == [.enqueued, .downloading(progress: 1.0), .downloaded],
			"ArtifactDownloader returns an existing local file and streams statuses")

		do {
			let gone = Reference<Artifact>(identifier: "gone", url: URL(fileURLWithPath: "/nonexistent/art.png"))
			_ = try await downloader.download(artifactAt: gone, priority: .medium, cache: cacheOpts, handleStatusUpdates: nil)
			check(false, "missing local file throws")
		} catch let error as URLError {
			check(error.code == .fileDoesNotExist, "missing local file throws fileDoesNotExist")
		}

		let recFail = StatusRecorder()
		do {
			let remoteRef = Reference<Artifact>(identifier: "remote", url: URL(string: "https://example.invalid/art.png"))
			_ = try await downloader.download(artifactAt: remoteRef, priority: .medium, cache: cacheOpts) { updates in
				await recFail.record(updates)
			}
			check(false, "non-file remote artifact throws")
		} catch let error as URLError {
			let failStatuses = await recFail.collected
			check(error.code == .notConnectedToInternet && failStatuses == [.enqueued, .failed], "non-file artifact streams .failed and fails offline")
		}

		let cancelOK: Bool = await {
			let recCancel = StatusRecorder()
			let t = Task { () -> Bool in
				while !Task.isCancelled { try? await Task.sleep(nanoseconds: 1_000_000) }
				var iter = pages.makeAsyncIterator()
				let pagCancelled: Bool
				do { _ = try await iter.next(); pagCancelled = false } catch is CancellationError { pagCancelled = true } catch { pagCancelled = false }
				do {
					_ = try await downloader.download(artifactAt: primaryRef, priority: .high, cache: cacheOpts) { updates in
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
