// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import GeoServicesShim

// GUESS: error thrown when runWithTimeout(seconds:block:) exceeds its deadline.
public enum GEOTimeoutError: Error, Sendable {
	case timedOut
}

// GUESS: races block against seconds and cancels the losing task on completion.
public func runWithTimeout<T: Sendable>(
	seconds: Double,
	block: @escaping @Sendable () async throws -> T
) async throws -> T {
	try Task.checkCancellation()
	if seconds.isNaN || seconds <= 0 {
		throw GEOTimeoutError.timedOut
	}
	if !seconds.isFinite || seconds >= 1e9 {
		return try await block()
	}
	let duration = Duration.seconds(seconds)
	return try await withThrowingTaskGroup(of: T.self) { group in
		group.addTask {
			try await block()
		}
		group.addTask {
			try await Task.sleep(for: duration)
			throw GEOTimeoutError.timedOut
		}
		guard let result = try await group.next() else {
			throw GEOTimeoutError.timedOut
		}
		group.cancelAll()
		return result
	}
}

// GUESS: taxonomy enum parameter type for GEOCategoryTaxonomyMapper.
public enum GEOCategoryTaxonomy: Sendable {
	case standard
}

// GUESS: Darling has no offline POI taxonomy database; categoryStrings returns empty array.
public final class GEOCategoryTaxonomyMapper: Sendable {
	public init() {}

	public func categoryStrings(
		for taxonomy: GEOCategoryTaxonomy,
		mapItem: any GEOMapItem
	) async -> [String] {
		_ = (taxonomy, mapItem)
		return []
	}
}
