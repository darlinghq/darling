// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Regression test for BookFoundation.framework (473/473 C/ObjC/Swift exports).
// Prints PASS when all checks succeed; exit code is the number of failed checks.

import BookFoundation
import BookFoundationShim
import CoreGraphics
import Darwin
import Dispatch
import Foundation
import os

private struct SampleNote: Notificationable, Equatable {
	let message: String
}

private struct SampleReflected: ReflectedStringConvertible {
	let a: Int
	let b: String
}

private struct DecodableItem: Decodable, Equatable {
	let title: String
	let count: Int
}

private final class MockCatalogHandler: MCatalogRequestHandling {
	let config: MCatalogServiceConfig
	let callCount = OSAllocatedUnfairLock<Int>(initialState: 0)
	init(config: MCatalogServiceConfig) { self.config = config }

	func fetch<T: MResource>(
		resources: [String: MResourceType?],
		relationships: [BFMCatalogRequestRelationship]?,
		views: [BFMCatalogRequestView]?,
		additionalParameters: [String: String]?,
		metadata: MRequestMetadata
	) async throws -> [String: T] {
		callCount.withLock { $0 += 1 }
		var result: [String: T] = [:]
		for (id, rtype) in resources {
			let typeName = (rtype ?? T.type).name
			let dict: [AnyHashable: Any] = [
				"id": id,
				"type": typeName,
				"attributes": [
					"name": "Item \(id)",
					"artistName": "Author \(id)",
					"narrator": "Narrator \(id)",
					"isOrdered": true,
					"itemCountForDisplay": 3,
					"parentId": "root",
				],
			]
			if let parsed: T = try? MResource.from(response: dict, config: config) {
				result[id] = parsed
			}
		}
		return result
	}
}

@main
struct BookFoundationAPITest {
	static func main() async {
		var failures: Int32 = 0
		var passed: Int32 = 0
		func check(_ condition: Bool, _ label: String, _ line: Int = #line) {
			if !condition {
				print("FAIL line \(line): \(label)")
				failures += 1
			} else {
				passed += 1
			}
		}

		// 1. C constants & ObjC bridging
		let rels: [BFMCatalogRequestRelationship] = [
			.audiobookSeries, .audiobooks, .authors, .bookSeries, .books,
			.genres, .mappedAudiobooks, .mappedBooks, .mappedSeries,
		]
		check(Set(rels.map(\.rawValue)).count == 9, "9 unique BFMCatalogRequestRelationship constants")
		let meta = MRequestMetadata("file.swift", 42)
		let bridged = meta._bridgeToObjectiveC()
		let unbridged = MRequestMetadata._unconditionallyBridgeFromObjectiveC(bridged)
		check(unbridged == meta && unbridged.fileID == "file.swift" && unbridged.line == 42, "MRequestMetadata bridging")
		check(MRequestMetadata._unconditionallyBridgeFromObjectiveC(nil) == MRequestMetadata("", 0), "MRequestMetadata nil bridge")

		// 2. Foundation, CG, Stdlib, Lock & Utility extensions
		let decoded = try? JSONDecoder().decode(DecodableItem.self, withJSONObject: ["title": "Hello", "count": 5])
		check(decoded == DecodableItem(title: "Hello", count: 5), "JSONDecoder.decode(withJSONObject:)")
		do {
			_ = try JSONDecoder().decode(DecodableItem.self, withJSONObject: NSObject())
			check(false, "JSONDecoder invalid JSON object should throw")
		} catch {
			check(true, "JSONDecoder invalid JSON object throws instead of crashing")
		}

		let cal = Calendar.gregorian
		if let d1 = Date(year: 2026, month: 6, day: 15, hour: 12, minute: 0, calendar: cal) {
			let d2 = d1.nextDay(calendar: cal)
			check(d2.previousDay(calendar: cal).isEqual(to: d1, components: [.year, .month, .day], calendar: cal), "Date next/previous/isEqual")
			let interval = DateInterval(start: d1, end: d2)
			check(interval.distance(.day, calendar: cal) == 1, "DateInterval.distance")
		} else {
			check(false, "Date(year:month:day:)")
		}

		if let u = URL(object: "https://example.com///a/b?x=1#frag" as NSString) {
			check(u.pathWithoutLeadingSlash() == "a/b", "URL.pathWithoutLeadingSlash")
			check(u.pathQueryAndFragmentWithoutLeadingSlash() == "a/b?x=1#frag", "URL.pathQueryAndFragmentWithoutLeadingSlash")
			check(u.isEquivalent(to: u), "URL.isEquivalent")
		} else {
			check(false, "URL(object:)")
		}
		if let base = URL(string: "https://example.com/a/"),
		   let rel = URL(string: "b", relativeTo: base),
		   let abs = URL(string: "https://example.com/a/b") {
			check(rel.isEquivalent(to: abs), "URL.isEquivalent resolves relative URLs")
		}
		if let encoded = URL(string: "https://example.com/a%3Fb?x=1#f") {
			check(encoded.pathQueryAndFragmentWithoutLeadingSlash() == "a%3Fb?x=1#f", "URL preserves percent-encoded path delimiters")
		}
		check(URL(object: nil) == nil, "URL(object: nil)")

		check(CGFloat(2.7).floor == 2 && CGFloat(2.2).ceiling == 3 && CGFloat(2.6).rounded == 3, "CGFloat rounding")
		let rect = CGRect.from(size: CGSize(width: 20, height: 10))
		check(rect.isLandscape && rect.center(in: CGRect(x: 0, y: 0, width: 100, height: 100)).origin == CGPoint(x: 40, y: 45), "CGRect helpers")
		let sz = CGSize(width: 10, height: 5)
		check(sz.isLandscape && !sz.isInfinite && !sz.isNan, "CGSize flags")
		check(CGSize(width: CGFloat.nan, height: 1).isNan && CGSize(width: CGFloat.infinity, height: 1).isInfinite, "CGSize nan/inf")
		check(sz.scaledToFit(in: CGSize(width: 100, height: 100), times: 1, horizontally: true) == CGSize(width: 100, height: 50), "CGSize.scaledToFit")
		check(CGSize(width: CGFloat.infinity, height: 10).scaledToFit(in: CGSize(width: 100, height: 100), times: 1, horizontally: true) == .zero, "CGSize.scaledToFit rejects infinity")

		let lock = OSAllocatedUnfairLock<Int>(initialState: 1)
		lock.valueWithLock = 9
		check(lock.valueWithLock == 9, "OSAllocatedUnfairLock.valueWithLock")
		check(Double(5).normalize(from: 0 ... 10, to: 0 ... 100, clamp: true) == 50, "FloatingPoint.normalize")
		check(Double.nan.normalize(from: 0 ... 10, to: 0 ... 100, clamp: true).isNaN, "FloatingPoint.normalize preserves NaN")
		check(15.clamped(0 ... 10) == 10 && (-3).clamped(0 ... 10) == 0, "Comparable.clamped")
		check("///foo/bar".leadingSlashesRemoved() == "foo/bar", "String.leadingSlashesRemoved")
		check("dir".append(pathComponent: "file.txt") == "dir/file.txt", "String.append(pathComponent:)")
		check("a&b".urlQueryEscaped(excludingCharacters: "&") == "a%26b", "String.urlQueryEscaped")
		check(String.random(length: 12).count == 12 && String.random(length: 0).isEmpty, "String.random")
		check([1, nil, 3].compact() == [1, 3], "Sequence.compact")
		check([1, 2, 1].containsDuplicates() && ![1, 2, 3].containsDuplicates(), "Array.containsDuplicates")
		let arr = [10, 20, 30]
		check(arr.firstAndLast?.first == 10 && arr.firstAndLast?.last == 30, "RandomAccessCollection.firstAndLast")
		check(arr.element(20, offsetBy: 1) == 30 && arr.element(20, offsetBy: -1) == 10 && arr.element(30, offsetBy: 1) == nil, "RandomAccessCollection.element(offsetBy:)")
		check(arr.isNotEmpty && arr[safe: 1] == 20 && arr[safe: 5] == nil && arr.validate(index: 0) && !arr.validate(index: 3), "Collection helpers")
		let optInt: Int? = 42
		check(optInt.int32Value == 42, "Optional<Int>.int32Value")

		let suite = UserDefaults(suiteName: "org.darlinghq.bookfoundation.test") ?? .standard
		var pref = UserDefault<String>("test_key", defaults: suite, defaultValue: "init")
		pref.wrappedValue = "updated"
		check(pref.wrappedValue == "updated", "UserDefault property wrapper")
		var optPref = UserDefault<String?>("test_opt_key", defaults: suite, defaultValue: nil)
		optPref.wrappedValue = "set"
		check(optPref.wrappedValue == "set", "UserDefault optional set")
		optPref.wrappedValue = nil
		check(optPref.wrappedValue == nil && suite.object(forKey: "test_opt_key") == nil, "UserDefault optional nil removes key")
		UserDefaults.books_registerReadingSettings()
		_ = UserDefaults.booksAppGroup
		let mainRan = OSAllocatedUnfairLock<Bool>(initialState: false)
		await MainActor.run {
			DispatchQueue.dispatchAsyncOnMainIfNeeded {
				mainRan.valueWithLock = true
			}
		}
		check(mainRan.valueWithLock, "DispatchQueue.dispatchAsyncOnMainIfNeeded on main actor")

		let note = SampleNote(message: "hi")
		if let n = note.toNotification(object: nil), let roundTrip = SampleNote(notification: n) {
			check(roundTrip == note, "Notificationable round-trip")
		} else {
			check(false, "Notificationable round-trip")
		}
		check(SampleReflected(a: 1, b: "x").description.contains("a: 1"), "ReflectedStringConvertible")
		check(!Capabilities.isInternalBuild, "Capabilities.isInternalBuild")
		_ = LocaleLanguageDirection.isRTL

		// 3. Feature Flags & Enums
		_ = isFeatureEnabled(BooksFeatureFlag.unifiedProductPage)
		_ = isFeatureEnabled(BooksUIKitFeatureFlag.floatingTabBar)
		_ = isFeatureEnabled(BooksAppleAccountFeatureFlag.branding)
		check(BooksFeatureFlag(key: "quoteSharing") == .quoteSharing && BooksFeatureFlag.domain.description == "Books", "DynamicFeatureFlagsKey")
		check(MResourceType(BFMResourceTypeBooks) == .books && MResourceType.books.bfmType == BFMResourceTypeBooks, "MResourceType bridge")
		check(MResourceType.classType(for: "audiobooks") === MAudiobook.self, "MResourceType.classType")

		// 4. Catalog Models & Service
		let cfg = MCatalogServiceConfig(clientIdentifier: .booksX, account: nil)
		let mockHandler = MockCatalogHandler(config: cfg)
		let svc = MCatalogService(config: cfg, requestHandler: mockHandler)
		let fetchedBook = try? await svc.fetch(adamID: "100", type: .books, metadata: meta)
		check(fetchedBook?.id == "100" && fetchedBook?.isBook == true && fetchedBook?.name == "Item 100", "MCatalogService fetch book")
		do {
			let _: MBook = try MResource.from(response: ["id": "x", "type": "unknown-kind"], config: cfg)
			check(false, "MResource.from unknown type should throw typeMismatch")
		} catch MResource.ParseError.typeMismatch {
			check(true, "MResource.from rejects unknown type for concrete subclass")
		} catch {
			check(false, "MResource.from unexpected error: \(error)")
		}
		let beforeBatch = mockHandler.callCount.valueWithLock
		let emptyRes = try? await svc.fetch(authorIDs: [], batchSize: 1, metadata: meta)
		check(emptyRes?.isEmpty == true && mockHandler.callCount.valueWithLock == beforeBatch, "MCatalogService empty batch short-circuits")
		let batchedAuthors = try? await svc.fetch(authorIDs: ["a1", "a2"], batchSize: 1, metadata: meta)
		check(batchedAuthors?.count == 2 && mockHandler.callCount.valueWithLock == beforeBatch + 2, "MCatalogService honors batchSize")
		do {
			_ = try await svc.fetch(adamID: "100", type: .authors, metadata: meta)
			check(false, "MCatalogService invalid type should throw")
		} catch MCatalogService.FetchError.invalidResourceType(.authors) {
			check(true, "MCatalogService throws invalidResourceType")
		} catch {
			check(false, "MCatalogService unexpected error: \(error)")
		}
		if let book = fetchedBook {
			book.cache(object: "stripped", for: .htmlStrippedStandardDescription)
			check((book.cachedValue(for: .htmlStrippedStandardDescription) as? String) == "stripped", "MAsset cache")
		}
		let seriesMap = try? await svc.fetch(bookSeries: ["s1"], audiobookSeries: ["s2"], metadata: meta)
		check(seriesMap?["s1"]?.isBookSeries == true && seriesMap?["s2"]?.isAudiobookSeries == true, "MCatalogService fetch series")
		let authorMap = try? await svc.fetch(authorIDs: ["a1"], metadata: meta)
		check(authorMap?["a1"]?.name == "Item a1", "MCatalogService fetch authors")
		let genreMap = try? await svc.fetch(genreIDs: ["g1"], metadata: meta)
		check(genreMap?["g1"]?.parentId == "root", "MCatalogService fetch genres")

		// 5. Library & Content Info Models
		let common = CommonLibraryAssetInfo(
			assetLogID: "log1", collectionMemberships: ["fav"], id: "b1", sortTitle: "Book One",
			storeID: "100", title: "Book One", url: URL(string: "https://example.com/id100"),
			author: "Jane Doe", coverAspectRatio: 0.75, coverURLString: "https://img/1.jpg",
			dateFinished: nil, description: "Desc", filePath: "/tmp/b1.epub",
			finishedDateKind: .fullDate, genreNames: ["Fiction"], hasSpecifiedFinishedDate: false,
			isDownloading: false, isExplicit: false, isFinished: false, isInSamples: false,
			isLocal: true, isManaged: false, isPartOfSeries: true, isPreorder: false,
			isPurchased: true, isSideloaded: false, language: "en", lastEngagedDate: nil,
			rating: 5, readingProgress: 0.5, releaseDate: nil, sequenceLabel: "Book 1",
			sequenceNumber: Decimal(1), seriesSortKey: 1, versionNumber: 1.0
		)
		let libBook = LibraryBookInfo(commonInfo: common, seriesInfo: nil, kind: .regularBook, type: .epub(version: "3.0"))
		let bookInfo = ContentInfoUtilities.assetInfo(libraryAssetInfo: libBook, storeAsset: fetchedBook)
		check(bookInfo?.title == "Book One" && bookInfo?.author == "Jane Doe" && bookInfo?.assetType == .book, "ContentInfoUtilities.assetInfo")
		check(bookInfo?.coverAspectRatio == 0.75 && bookInfo?.readingProgress == 0.5, "AssetInfo properties")
		let libSeriesCommon = CommonLibrarySeriesInfo<LibraryBookInfo>(
			assetLogID: "slog1", collectionMemberships: nil, id: "s1", sortTitle: "Series One",
			storeID: "s1", title: "Series One", url: nil, assets: [libBook],
			authorCount: 1, authorNames: ["Jane Doe"], hasTooManyAuthors: false,
			isExplicit: false, isOrdered: true, genreNames: ["Fiction"],
			mappedSeriesInfo: MappedSeriesInfo(id: "ms1", contentKind: .audiobook),
			narratorCount: nil, narratorNames: nil, hasTooManyNarrators: nil
		)
		let libSeries = LibraryBookSeriesInfo(commonInfo: libSeriesCommon, kind: .regularBook)
		let seriesInfo = ContentInfoUtilities.seriesInfo(librarySeries: libSeries)
		check(seriesInfo?.isOrdered == true && seriesInfo?.authorInfo?.artistPlurality == .oneArtist && seriesInfo?.mappedSeriesInfo?.id == "ms1", "ContentInfoUtilities.seriesInfo")
		let manyCommon = CommonLibrarySeriesInfo<LibraryBookInfo>(
			assetLogID: "slog2", collectionMemberships: nil, id: "s2", sortTitle: "Anthology",
			storeID: "s2", title: "Anthology", url: nil, assets: nil,
			authorCount: nil, authorNames: nil, hasTooManyAuthors: true,
			isExplicit: false, isOrdered: false, genreNames: nil,
			mappedSeriesInfo: nil, narratorCount: nil, narratorNames: nil, hasTooManyNarrators: nil
		)
		let manySeries = ContentInfoUtilities.seriesInfo(librarySeries: LibraryBookSeriesInfo(commonInfo: manyCommon, kind: .regularBook))
		check(manySeries?.authorInfo?.artistPlurality == .variousArtists, "SeriesInfo hasTooManyAuthors yields variousArtists")
		if let bookInfo {
			let sorted = SeriesListSortOrder.ascending.sortedAssets(for: [bookInfo])
			check(sorted.count == 1 && SeriesListSortOrder.ascending.index == 0, "SeriesListSortOrder")
		}

		// 6. Verify dlsym of core BookFoundation ABI exports
		let handle = dlopen("/System/Library/PrivateFrameworks/BookFoundation.framework/BookFoundation", RTLD_NOW)
		check(handle != nil, "dlopen BookFoundation")
		if let handle {
			let required = [
				"BFMCatalogRequestRelationshipBooks",
				"BFMCatalogRequestRelationshipMappedSeries",
				"$s14BookFoundation15MCatalogServiceVMa",
				"$s14BookFoundation9MResourceCMa",
				"$s14BookFoundation9AssetInfoMp",
				"$s14BookFoundation10SeriesInfoMp",
				"$s14BookFoundation16BooksFeatureFlagOMa",
				"$s14BookFoundation20ContentInfoUtilitiesO05assetD010storeAssetAA0hD0_pSgAA6MAssetC_tFZ",
			]
			for sym in required {
				check(dlsym(handle, sym) != nil, "dlsym \(sym)")
			}
			dlclose(handle)
		}

		check(passed >= 50 && failures == 0, "sanity check count")
		if failures == 0 {
			print("PASS \(passed) checks")
		}
		exit(failures)
	}
}
