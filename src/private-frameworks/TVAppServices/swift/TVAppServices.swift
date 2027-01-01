// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// TVAppServices Swift APIs (VideoItem, Rating, MovieItem, TVShowItem, VideoResourceRequest).
// GUESS throughout where inferred from dynamic imports.

@preconcurrency import Foundation

public protocol VideoItem: Codable {
	var id: String { get }
}

public struct Rating: Codable, Equatable, Hashable, Sendable {
	public let value: Int

	public init(value: Int) {
		self.value = value
	}
}

public struct MovieItem: VideoItem, Codable, Equatable, Hashable, Sendable {
	public let id: String
	public let rating: Rating

	public init(id: String, rating: Rating = Rating(value: 0)) {
		self.id = id
		self.rating = rating
	}
}

public struct TVShowItem: VideoItem, Codable, Equatable, Hashable, Sendable {
	public let id: String
	public let rating: Rating

	public init(id: String, rating: Rating = Rating(value: 0)) {
		self.id = id
		self.rating = rating
	}
}

// GUESS: asynchronous resource request resolving a VideoItem into MovieItem or TVShowItem.
public struct VideoResourceRequest<Item: VideoItem> {
	private let resolveItem: @Sendable () throws -> Item

	private static func validateID(_ id: String) throws {
		guard !id.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty else {
			throw NSError(
				domain: "TVAppServicesErrorDomain",
				code: 1,
				userInfo: [NSLocalizedDescriptionKey: "VideoItem identifier must not be empty"]
			)
		}
	}

	public init(item: VideoItem) where Item == MovieItem {
		let id = item.id
		let existing = item as? MovieItem
		self.resolveItem = {
			try Self.validateID(id)
			return existing ?? MovieItem(id: id, rating: Rating(value: 0))
		}
	}

	public init(item: VideoItem) where Item == TVShowItem {
		let id = item.id
		let existing = item as? TVShowItem
		self.resolveItem = {
			try Self.validateID(id)
			return existing ?? TVShowItem(id: id, rating: Rating(value: 0))
		}
	}

	public func response() async throws -> Item {
		try Task.checkCancellation()
		return try resolveItem()
	}
}

extension VideoResourceRequest: Sendable where Item: Sendable {}
