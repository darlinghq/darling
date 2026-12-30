// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import BookFoundationShim
import CoreGraphics
@preconcurrency import Foundation
import os

// MARK: - Request Metadata & Service Configuration

public struct MRequestMetadata: Equatable, Hashable, Sendable, _ObjectiveCBridgeable {
	public typealias _ObjectiveCType = BFMRequestMetadata

	public let fileID: String
	public let line: Int32

	public init(_ fileID: String, _ line: Int32) {
		self.fileID = fileID
		self.line = line
	}

	public func _bridgeToObjectiveC() -> BFMRequestMetadata {
		BFMRequestMetadata(fileID: fileID, line: line)
	}

	public static func _forceBridgeFromObjectiveC(_ source: BFMRequestMetadata, result: inout MRequestMetadata?) {
		result = MRequestMetadata(source.fileID, source.line)
	}

	public static func _conditionallyBridgeFromObjectiveC(_ source: BFMRequestMetadata, result: inout MRequestMetadata?) -> Bool {
		result = MRequestMetadata(source.fileID, source.line)
		return true
	}

	public static func _unconditionallyBridgeFromObjectiveC(_ source: BFMRequestMetadata?) -> MRequestMetadata {
		guard let source else {
			return MRequestMetadata("", 0)
		}
		return MRequestMetadata(source.fileID, source.line)
	}
}

public struct MCatalogServiceConfig: @unchecked Sendable {
	public let clientIdentifier: MClientIdentifier
	public let account: ACAccount?

	public init(clientIdentifier: MClientIdentifier, account: ACAccount? = nil) {
		self.clientIdentifier = clientIdentifier
		self.account = account
	}
}

public protocol MCatalogRequestHandling {
	func fetch<T: MResource>(
		resources: [String: MResourceType?],
		relationships: [BFMCatalogRequestRelationship]?,
		views: [BFMCatalogRequestView]?,
		additionalParameters: [String: String]?,
		metadata: MRequestMetadata
	) async throws -> [String: T]
}

// MARK: - Catalog Resources

public final class MSparseResource<Resource: MResource> {
	public let id: String
	public let type: MResourceType

	public init(id: String, type: MResourceType) {
		self.id = id
		self.type = type
	}
}

open class MResource {
	public enum Keys: String, Hashable, Sendable {
		case id
		case type
		case href
		case attributes
	}

	public enum ParseError: Error {
		case invalidResponse
		case typeMismatch
	}

	public let id: String
	internal let config: MCatalogServiceConfig
	internal let rawJSON: [String: Any]

	open class var type: MResourceType {
		.unknown
	}

	open var underlyingJSON: [String: Any] {
		rawJSON
	}

	open var socialHighlightID: String? {
		attributes["socialHighlightId"] as? String
	}

	internal var attributes: [String: Any] {
		(rawJSON[Keys.attributes.rawValue] as? [String: Any]) ?? [:]
	}

	internal var relationships: [String: Any] {
		(rawJSON["relationships"] as? [String: Any]) ?? [:]
	}

	public required init?(with dictionary: [AnyHashable: Any], config: MCatalogServiceConfig) {
		var normalized: [String: Any] = [:]
		for (k, v) in dictionary {
			if let key = k as? String {
				normalized[key] = v
			}
		}
		guard let id = normalized[Keys.id.rawValue] as? String, !id.isEmpty else {
			return nil
		}
		self.id = id
		self.config = config
		self.rawJSON = normalized
	}

	public static func from<T: MResource>(
		response: [AnyHashable: Any],
		config: MCatalogServiceConfig
	) throws -> T {
		if let typeName = response[Keys.type.rawValue] as? String {
			if let cls = MResourceType.classType(for: typeName) {
				guard let obj = cls.init(with: response, config: config) else {
					throw ParseError.invalidResponse
				}
				guard let typed = obj as? T else {
					throw ParseError.typeMismatch
				}
				return typed
			}
			guard T.type == .unknown else {
				throw ParseError.typeMismatch
			}
		}
		guard let obj = T(with: response, config: config) else {
			throw ParseError.invalidResponse
		}
		return obj
	}

	public final func resources<T: MResource>(for relationship: BFMCatalogRequestRelationship) -> [T]? {
		guard let rel = relationships[relationship.rawValue] as? [String: Any],
		      let data = rel["data"] as? [[AnyHashable: Any]] else {
			return nil
		}
		var out: [T] = []
		for item in data {
			if let parsed: T = try? Self.from(response: item, config: config) {
				out.append(parsed)
			}
		}
		return out
	}

	public final func sparseResources<T: MResource>(for relationship: BFMCatalogRequestRelationship) -> [MSparseResource<T>]? {
		guard let rel = relationships[relationship.rawValue] as? [String: Any],
		      let data = rel["data"] as? [[AnyHashable: Any]] else {
			return nil
		}
		var out: [MSparseResource<T>] = []
		for item in data {
			guard let itemID = item[Keys.id.rawValue] as? String, !itemID.isEmpty else { continue }
			let typeName = item[Keys.type.rawValue] as? String ?? ""
			let rtype = MResourceType.classType(for: typeName)?.type ?? T.type
			out.append(MSparseResource<T>(id: itemID, type: rtype))
		}
		return out
	}
}

open class MAsset: MResource {
	public enum CacheKey: Hashable, Sendable {
		case htmlStrippedStandardNotes
		case htmlStrippedStandardDescription
	}

	public enum OfferType: String, Equatable, Hashable, Sendable {
		case buy
	}

	private let cacheStorage = OSAllocatedUnfairLock<[CacheKey: Any]>(initialState: [:])

	open var isBook: Bool {
		Self.type == .books
	}

	open var isAudiobook: Bool {
		Self.type == .audiobooks
	}

	public final var name: String {
		(attributes["name"] as? String) ?? ""
	}

	public final var artistName: String {
		(attributes["artistName"] as? String) ?? ""
	}

	public final var url: URL {
		if let str = attributes["url"] as? String, let parsed = URL(string: str) {
			return parsed
		}
		return URL(string: "https://example.invalid/id\(id)") ?? URL(fileURLWithPath: "/")
	}

	public final var artwork: [AnyHashable: Any] {
		(attributes["artwork"] as? [AnyHashable: Any]) ?? [:]
	}

	public final var width: CGFloat? {
		(artwork["width"] as? NSNumber).map { CGFloat($0.doubleValue) }
	}

	public final var height: CGFloat? {
		(artwork["height"] as? NSNumber).map { CGFloat($0.doubleValue) }
	}

	public final var locale: String? {
		attributes["locale"] as? String
	}

	public final var publisherName: String? {
		attributes["publisherName"] as? String
	}

	public final var sequenceNumber: Decimal? {
		if let num = attributes["sequenceNumber"] as? NSNumber {
			return num.decimalValue
		}
		if let str = attributes["sequenceNumber"] as? String {
			return Decimal(string: str)
		}
		return nil
	}

	public final var seriesResource: MSeries? {
		let bookSeries: [MBookSeries]? = resources(for: .bookSeries)
		if let first = bookSeries?.first { return first }
		let audioSeries: [MAudiobookSeries]? = resources(for: .audiobookSeries)
		return audioSeries?.first
	}

	public final var versionHistory: [[AnyHashable: Any]]? {
		attributes["versionHistory"] as? [[AnyHashable: Any]]
	}

	public final var featuredEditions: [MAsset]? {
		resources(for: .books) ?? resources(for: .audiobooks)
	}

	public final var authors: [MAuthor]? {
		resources(for: .authors)
	}

	public final var offerType: OfferType? {
		if let raw = attributes["offerType"] as? String {
			return OfferType(rawValue: raw)
		}
		return nil
	}

	public final func cache(object: Any, for key: CacheKey) {
		cacheStorage.withLock { $0[key] = object }
	}

	public final func cachedValue(for key: CacheKey) -> Any? {
		cacheStorage.withLock { $0[key] }
	}
}

public final class MBook: MAsset {
	public override class var type: MResourceType { .books }
}

public final class MAudiobook: MAsset {
	public override class var type: MResourceType { .audiobooks }

	public let narrator: String?

	public required init?(with dictionary: [AnyHashable: Any], config: MCatalogServiceConfig) {
		let attrs = (dictionary[Keys.attributes.rawValue] as? [AnyHashable: Any]) ?? [:]
		self.narrator = attrs["narrator"] as? String
		super.init(with: dictionary, config: config)
	}
}

open class MSeries: MResource {
	open var isBookSeries: Bool {
		Self.type == .bookSeries
	}

	open var isAudiobookSeries: Bool {
		Self.type == .audiobookSeries
	}

	public final var name: String {
		(attributes["name"] as? String) ?? ""
	}

	public final var url: URL {
		if let str = attributes["url"] as? String, let parsed = URL(string: str) {
			return parsed
		}
		return URL(string: "https://example.invalid/series/id\(id)") ?? URL(fileURLWithPath: "/")
	}

	public final var isOrdered: Bool {
		(attributes["isOrdered"] as? Bool) ?? false
	}

	public final var itemCountForDisplay: Int? {
		(attributes["itemCountForDisplay"] as? NSNumber)?.integerValue
	}

	public final var assets: [MAsset]? {
		if isAudiobookSeries {
			return resources(for: .audiobooks)
		}
		return resources(for: .books) ?? resources(for: .audiobooks)
	}

	public final var authors: [MAuthor]? {
		resources(for: .authors)
	}

	public final var contentsForArtwork: [MAsset]? {
		assets
	}

	public final var mappedSeries: MSparseResource<MSeries>? {
		let list: [MSparseResource<MSeries>]? = sparseResources(for: .mappedSeries)
		return list?.first
	}

	public final func fetchAllAssets() async throws {
		// GUESS: pagination hook for remote catalog assets; no-op without live network handler.
	}
}

public final class MBookSeries: MSeries {
	public override class var type: MResourceType { .bookSeries }
}

public final class MAudiobookSeries: MSeries {
	public override class var type: MResourceType { .audiobookSeries }

	public var narratorCount: Int? {
		(attributes["narratorCount"] as? NSNumber)?.integerValue ?? narratorNames?.count
	}

	public var narratorNames: [String]? {
		attributes["narratorNames"] as? [String]
	}

	public var hasUniqueNarrators: Bool? {
		attributes["hasUniqueNarrators"] as? Bool
	}
}

public final class MAuthor: MResource {
	public override class var type: MResourceType { .authors }

	public var name: String {
		(attributes["name"] as? String) ?? ""
	}

	public var url: URL {
		if let str = attributes["url"] as? String, let parsed = URL(string: str) {
			return parsed
		}
		return URL(string: "https://example.invalid/author/id\(id)") ?? URL(fileURLWithPath: "/")
	}
}

public final class MGenre: MResource {
	public override class var type: MResourceType { .genres }

	public var parentId: String? {
		attributes["parentId"] as? String
	}

	internal var name: String {
		(attributes["name"] as? String) ?? ""
	}
}
