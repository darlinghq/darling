// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import BookFoundationShim
@preconcurrency import Foundation

// MARK: - Catalog Service

// GUESS: default no-network request handler returning empty responses.
private struct DefaultCatalogRequestHandler: MCatalogRequestHandling {
	func fetch<T: MResource>(
		resources: [String: MResourceType?],
		relationships: [BFMCatalogRequestRelationship]?,
		views: [BFMCatalogRequestView]?,
		additionalParameters: [String: String]?,
		metadata: MRequestMetadata
	) async throws -> [String: T] {
		_ = (resources, relationships, views, additionalParameters, metadata)
		return [:]
	}
}

public struct MCatalogService {
	public enum FetchError: Error, Equatable, Hashable, Sendable {
		case invalidResourceType(MResourceType)
	}

	public let config: MCatalogServiceConfig
	private let requestHandler: any MCatalogRequestHandling

	public init(config: MCatalogServiceConfig) {
		self.init(config: config, requestHandler: DefaultCatalogRequestHandler())
	}

	public init(config: MCatalogServiceConfig, requestHandler: any MCatalogRequestHandling) {
		self.config = config
		self.requestHandler = requestHandler
	}

	private func fetchBatched<T: MResource>(
		items: [(String, MResourceType?)],
		relationships: [BFMCatalogRequestRelationship]?,
		views: [BFMCatalogRequestView]?,
		additionalParameters: [String: String]?,
		batchSize: Int,
		metadata: MRequestMetadata
	) async throws -> [String: T] {
		guard !items.isEmpty else { return [:] }
		let chunk = max(1, batchSize)
		var merged: [String: T] = [:]
		var start = 0
		while start < items.count {
			let end = min(start + chunk, items.count)
			var batchMap: [String: MResourceType?] = [:]
			batchMap.reserveCapacity(end - start)
			for idx in start ..< end {
				batchMap[items[idx].0] = items[idx].1
			}
			let partial: [String: T] = try await requestHandler.fetch(
				resources: batchMap,
				relationships: relationships,
				views: views,
				additionalParameters: additionalParameters,
				metadata: metadata
			)
			for (k, v) in partial {
				merged[k] = v
			}
			start = end
		}
		return merged
	}

	public func fetch(
		adamID: String,
		relationships: [BFMCatalogRequestRelationship]? = nil,
		views: [BFMCatalogRequestView]? = nil,
		additionalParameters: [String: String]? = nil,
		metadata: MRequestMetadata
	) async throws -> MResource? {
		let res: [String: MResource] = try await requestHandler.fetch(
			resources: [adamID: nil],
			relationships: relationships,
			views: views,
			additionalParameters: additionalParameters,
			metadata: metadata
		)
		return res[adamID]
	}

	public func fetch(
		adamID: String,
		type: MResourceType,
		relationships: [BFMCatalogRequestRelationship]? = nil,
		views: [BFMCatalogRequestView]? = nil,
		additionalParameters: [String: String]? = nil,
		metadata: MRequestMetadata
	) async throws -> MAsset? {
		guard type == .books || type == .audiobooks else {
			throw FetchError.invalidResourceType(type)
		}
		let res: [String: MAsset] = try await requestHandler.fetch(
			resources: [adamID: type],
			relationships: relationships,
			views: views,
			additionalParameters: additionalParameters,
			metadata: metadata
		)
		return res[adamID]
	}

	public func fetch(
		adamIDs: [String],
		relationships: [BFMCatalogRequestRelationship]? = nil,
		views: [BFMCatalogRequestView]? = nil,
		additionalParameters: [String: String]? = nil,
		batchSize: Int = 50,
		metadata: MRequestMetadata
	) async throws -> [String: MResource] {
		try await fetchBatched(
			items: adamIDs.map { ($0, nil) },
			relationships: relationships,
			views: views,
			additionalParameters: additionalParameters,
			batchSize: batchSize,
			metadata: metadata
		)
	}

	public func fetch(
		bookAssets: [String]?,
		audiobookAssets: [String]?,
		relationships: [BFMCatalogRequestRelationship]? = nil,
		views: [BFMCatalogRequestView]? = nil,
		additionalParameters: [String: String]? = nil,
		batchSize: Int = 50,
		metadata: MRequestMetadata
	) async throws -> [String: MAsset] {
		var items: [(String, MResourceType?)] = []
		for id in bookAssets ?? [] { items.append((id, .books)) }
		for id in audiobookAssets ?? [] { items.append((id, .audiobooks)) }
		return try await fetchBatched(
			items: items,
			relationships: relationships,
			views: views,
			additionalParameters: additionalParameters,
			batchSize: batchSize,
			metadata: metadata
		)
	}

	public func fetch(
		bookSeries: [String]?,
		audiobookSeries: [String]?,
		relationships: [BFMCatalogRequestRelationship]? = nil,
		views: [BFMCatalogRequestView]? = nil,
		additionalParameters: [String: String]? = nil,
		batchSize: Int = 50,
		metadata: MRequestMetadata
	) async throws -> [String: MSeries] {
		var items: [(String, MResourceType?)] = []
		for id in bookSeries ?? [] { items.append((id, .bookSeries)) }
		for id in audiobookSeries ?? [] { items.append((id, .audiobookSeries)) }
		return try await fetchBatched(
			items: items,
			relationships: relationships,
			views: views,
			additionalParameters: additionalParameters,
			batchSize: batchSize,
			metadata: metadata
		)
	}

	public func fetch(
		authorIDs: [String],
		relationships: [BFMCatalogRequestRelationship]? = nil,
		views: [BFMCatalogRequestView]? = nil,
		additionalParameters: [String: String]? = nil,
		batchSize: Int = 50,
		metadata: MRequestMetadata
	) async throws -> [String: MAuthor] {
		try await fetchBatched(
			items: authorIDs.map { ($0, .authors) },
			relationships: relationships,
			views: views,
			additionalParameters: additionalParameters,
			batchSize: batchSize,
			metadata: metadata
		)
	}

	public func fetch(
		genreIDs: [String],
		relationships: [BFMCatalogRequestRelationship]? = nil,
		views: [BFMCatalogRequestView]? = nil,
		additionalParameters: [String: String]? = nil,
		batchSize: Int = 50,
		metadata: MRequestMetadata
	) async throws -> [String: MGenre] {
		try await fetchBatched(
			items: genreIDs.map { ($0, .genres) },
			relationships: relationships,
			views: views,
			additionalParameters: additionalParameters,
			batchSize: batchSize,
			metadata: metadata
		)
	}
}
