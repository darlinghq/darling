// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@preconcurrency import Foundation

// GUESS: single page of items yielded by AsyncPaginated.
public struct Page<Item>: Sendable where Item: Sendable {
	public let items: [Item]

	public init(items: [Item]) {
		self.items = items
	}
}

// GUESS: asynchronous sequence yielding paginated arrays of items.
public struct AsyncPaginated<Item: Sendable>: AsyncSequence, Sendable {
	public typealias Element = Page<Item>

	public struct AsyncIterator: AsyncIteratorProtocol {
		private let pages: [Page<Item>]
		private var index: Int = 0

		internal init(pages: [Page<Item>]) {
			self.pages = pages
		}

		public mutating func next() async throws -> Page<Item>? {
			try Task.checkCancellation()
			guard index < pages.count else {
				return nil
			}
			let page = pages[index]
			index += 1
			return page
		}
	}

	private let pages: [Page<Item>]

	public init(pages: [Page<Item>] = []) {
		self.pages = pages
	}

	public init(items: [Item], pageSize: Int) {
		guard !items.isEmpty else {
			self.pages = []
			return
		}
		let step = Swift.max(1, pageSize)
		var built: [Page<Item>] = []
		var offset = 0
		while offset < items.count {
			let end = offset + Swift.min(step, items.count - offset)
			built.append(Page(items: Array(items[offset..<end])))
			offset = end
		}
		self.pages = built
	}

	public func makeAsyncIterator() -> AsyncIterator {
		return AsyncIterator(pages: pages)
	}
}

// GUESS: tag-based filter criteria for AssetSearchService requests.
public struct SearchFilters: Equatable, Sendable {
	public let assetTags: [String]

	public init(assetTags: [String]) {
		self.assetTags = assetTags
	}
}

// GUESS: query, filter, and page/collection limit parameters for AssetSearchService.
public struct SearchRequest: Equatable, Sendable {
	public let query: String?
	public let filters: SearchFilters
	public let pageLimit: Int?
	public let collectionLimit: Int?

	public init(
		query: String?,
		filters: SearchFilters,
		pageLimit: Int?,
		collectionLimit: Int?
	) {
		self.query = query
		self.filters = filters
		self.pageLimit = pageLimit
		self.collectionLimit = collectionLimit
	}

	public init(
		query: String?,
		filters: SearchFilters,
		pageLimit: Int?
	) {
		self.init(query: query, filters: filters, pageLimit: pageLimit, collectionLimit: nil)
	}
}

// GUESS: union of asset or collection hits yielded in SearchResult pages.
public enum SearchResultItem: Equatable, Sendable {
	case collection(AssetCollectionReference)
	case asset(AssetReference)
}

// GUESS: paginated search response from AssetSearchService.
public struct SearchResult: Sendable {
	public let resultPages: AsyncPaginated<SearchResultItem>

	public init(resultPages: AsyncPaginated<SearchResultItem> = AsyncPaginated()) {
		self.resultPages = resultPages
	}
}

// GUESS: AttributedStringKey marking matched query ranges in SearchSuggestion.attributedQuery.
public struct SearchQueryMatchAttribute: AttributedStringKey {
	public typealias Value = Bool
	public static let name = "AppRemoteAssets.SearchQueryMatch"
}

// GUESS: autocomplete suggestion returned by AssetSearchService.suggestions(for:).
public struct SearchSuggestion: Sendable {
	public let query: String
	public let attributedQuery: AttributedString

	public init(query: String, attributedQuery: AttributedString? = nil) {
		self.query = query
		self.attributedQuery = attributedQuery ?? AttributedString(query)
	}
}

// GUESS: in-memory search service querying registered assets and collections in AssetService.
public final class AssetSearchService: @unchecked Sendable {
	private let assetService: AssetService

	public init() {
		self.assetService = AssetService.shared
	}

	public init(assetService: AssetService) {
		self.assetService = assetService
	}

	public func search(request: SearchRequest) async throws -> SearchResult {
		try Task.checkCancellation()
		let queryLower = request.query?.trimmingCharacters(in: .whitespacesAndNewlines).lowercased() ?? ""
		let requiredTags = Set(request.filters.assetTags)
		let snapshot = assetService.searchSnapshot()

		var hits: [SearchResultItem] = []
		var collectionCount = 0
		let maxCollections = request.collectionLimit ?? Int.max
		for col in snapshot.collections where collectionCount < maxCollections {
			if queryLower.isEmpty || col.displayName.lowercased().contains(queryLower) {
				hits.append(.collection(col))
				collectionCount += 1
			}
		}
		for asset in snapshot.assets {
			if !requiredTags.isEmpty {
				let assetTagSet = Set(asset.tags.map { $0.rawValue })
				if !requiredTags.isSubset(of: assetTagSet) {
					continue
				}
			}
			let matchesQuery: Bool
			if queryLower.isEmpty {
				matchesQuery = true
			} else {
				matchesQuery =
					(asset.accessibilityLabel?.lowercased().contains(queryLower) ?? false) ||
					(asset.displayDescription?.lowercased().contains(queryLower) ?? false) ||
					asset.keywords.contains(where: { $0.displayName.lowercased().contains(queryLower) })
			}
			if matchesQuery {
				hits.append(.asset(AssetReference(asset)))
			}
		}
		let pageSize = request.pageLimit.map { max(1, $0) } ?? max(1, hits.count)
		return SearchResult(resultPages: AsyncPaginated(items: hits, pageSize: pageSize))
	}

	public func suggestions(for request: SearchRequest) async throws -> [SearchSuggestion] {
		try Task.checkCancellation()
		let queryLower = request.query?.trimmingCharacters(in: .whitespacesAndNewlines).lowercased() ?? ""
		guard !queryLower.isEmpty else {
			return []
		}
		let requiredTags = Set(request.filters.assetTags)
		let snapshot = assetService.searchSnapshot()
		var seen: Set<String> = []
		var results: [SearchSuggestion] = []
		for asset in snapshot.assets {
			if !requiredTags.isEmpty {
				let assetTagSet = Set(asset.tags.map { $0.rawValue })
				if !requiredTags.isSubset(of: assetTagSet) {
					continue
				}
			}
			for kw in asset.keywords {
				let key = kw.displayName.lowercased()
				if key.contains(queryLower) && seen.insert(key).inserted {
					var attributed = AttributedString(kw.displayName)
					if let range = attributed.range(of: queryLower, options: .caseInsensitive) {
						attributed[range][SearchQueryMatchAttribute.self] = true
					}
					results.append(SearchSuggestion(query: kw.displayName, attributedQuery: attributed))
				}
			}
		}
		return results
	}
}
