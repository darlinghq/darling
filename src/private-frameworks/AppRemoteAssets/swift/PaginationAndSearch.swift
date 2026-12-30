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

// GUESS: there is no search service to talk to, so both queries fail as an offline request does.
public final class AssetSearchService: Sendable {
	public init() {}

	public func search(request: SearchRequest) async throws -> SearchResult {
		try Task.checkCancellation()
		throw URLError(.notConnectedToInternet)
	}

	public func suggestions(for request: SearchRequest) async throws -> [SearchSuggestion] {
		try Task.checkCancellation()
		throw URLError(.notConnectedToInternet)
	}
}
