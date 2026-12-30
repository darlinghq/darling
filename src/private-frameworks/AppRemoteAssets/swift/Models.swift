// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
@preconcurrency import Foundation
import UniformTypeIdentifiers

// GUESS: service errors thrown when requested assets, collections, feeds, or artifacts are unavailable offline.
public enum AppRemoteAssetsError: Error, Equatable, Sendable {
	case notFound(String)
}

// GUESS: error raised when a deprecated remote asset API or resource is requested.
public struct DeprecationError: Error, Equatable, Sendable {
	public let message: String

	public init(message: String = "Deprecated resource") {
		self.message = message
	}
}

// GUESS: typed opaque resource reference carrying a resource identifier and optional URL.
public struct Reference<Target>: Hashable, Equatable, Sendable {
	public let identifier: String
	public let url: URL?

	public init(identifier: String, url: URL? = nil) {
		self.identifier = identifier
		self.url = url
	}
}

// GUESS: downloaded artifact file backed by a local file URL.
public struct ArtifactFile: Hashable, Equatable, Sendable {
	public let fileURL: URL

	public init(fileURL: URL) {
		self.fileURL = fileURL
	}
}

// GUESS: remote artifact descriptor pairing a UTType with its download Reference.
public struct Artifact: Hashable, Equatable, Sendable {
	public let fileType: UTType
	public let reference: Reference<Artifact>

	public init(fileType: UTType, reference: Reference<Artifact>) {
		self.fileType = fileType
		self.reference = reference
	}
}

// GUESS: pair of primary and thumbnail artifacts belonging to an Asset.
public struct AssetArtifacts: Hashable, Equatable, Sendable {
	public let primary: Artifact
	public let thumbnail: Artifact

	public init(primary: Artifact, thumbnail: Artifact) {
		self.primary = primary
		self.thumbnail = thumbnail
	}
}

// GUESS: displayable search keyword attached to an Asset.
public struct AssetKeyword: Hashable, Equatable, Sendable {
	public let displayName: String

	public init(displayName: String) {
		self.displayName = displayName
	}
}

// GUESS: protocol implemented by typed media metadata payloads on Asset.
public protocol AssetMetadataType: Sendable {}

// GUESS: raster image asset metadata carrying pixel dimensions.
public struct ImageAssetMetadata: AssetMetadataType, Equatable, Sendable {
	public let dimensions: CGSize

	public init(dimensions: CGSize) {
		self.dimensions = dimensions
	}
}

// GUESS: video asset metadata carrying frame dimensions.
public struct VideoAssetMetadata: AssetMetadataType, Equatable, Sendable {
	public let dimensions: CGSize

	public init(dimensions: CGSize) {
		self.dimensions = dimensions
	}
}

// GUESS: vector image asset metadata carrying canvas dimensions.
public struct VectorImageAssetMetadata: AssetMetadataType, Equatable, Sendable {
	public let dimensions: CGSize

	public init(dimensions: CGSize) {
		self.dimensions = dimensions
	}
}

// GUESS: thumbnail descriptor carrying dimensions, optional appearance hint, and artifact reference.
public struct AssetThumbnail: Equatable, Sendable {
	public enum BackgroundAppearance: Equatable, Hashable, Sendable {
		case dark
		case light
	}

	public let dimensions: CGSize
	public let backgroundAppearance: BackgroundAppearance?
	public let reference: Reference<Artifact>

	public init(
		dimensions: CGSize,
		backgroundAppearance: BackgroundAppearance? = nil,
		reference: Reference<Artifact>
	) {
		self.dimensions = dimensions
		self.backgroundAppearance = backgroundAppearance
		self.reference = reference
	}
}

// GUESS: full remote asset model including identifiers, tags, keywords, metadata, artifacts, and similar assets.
public struct Asset: Sendable {
	public struct ID: Hashable, Equatable, CustomStringConvertible, Sendable {
		public let id: UUID

		public init(id: UUID) {
			self.id = id
		}

		public var description: String {
			return id.uuidString
		}

		public static func == (lhs: ID, rhs: ID) -> Bool {
			return lhs.id == rhs.id
		}
	}

	public struct Tag: RawRepresentable, Hashable, Equatable, Sendable {
		public let rawValue: String

		public init(rawValue: String) {
			self.rawValue = rawValue
		}
	}

	public let id: ID
	public let sourceID: UUID
	public let isPaid: Bool
	public let accessibilityLabel: String?
	public let displayDescription: String?
	public let tags: [Tag]
	public let keywords: [AssetKeyword]
	public let metadata: any AssetMetadataType
	public let artifacts: AssetArtifacts
	public let thumbnail: AssetThumbnail
	public let similarAssets: [AssetReference]

	public init(
		id: ID,
		sourceID: UUID = UUID(),
		isPaid: Bool = false,
		accessibilityLabel: String? = nil,
		displayDescription: String? = nil,
		tags: [Tag] = [],
		keywords: [AssetKeyword] = [],
		metadata: any AssetMetadataType,
		artifacts: AssetArtifacts,
		thumbnail: AssetThumbnail,
		similarAssets: [AssetReference] = []
	) {
		self.id = id
		self.sourceID = sourceID
		self.isPaid = isPaid
		self.accessibilityLabel = accessibilityLabel
		self.displayDescription = displayDescription
		self.tags = tags
		self.keywords = keywords
		self.metadata = metadata
		self.artifacts = artifacts
		self.thumbnail = thumbnail
		self.similarAssets = similarAssets
	}
}

// GUESS: lightweight summary reference to an Asset.
public struct AssetReference: Equatable, Sendable {
	public let id: Asset.ID
	public let sourceID: UUID
	public let isPaid: Bool
	public let accessibilityLabel: String?
	public let displayDescription: String?
	public let primaryArtifactFileType: UTType
	public let tags: [Asset.Tag]
	public let thumbnail: AssetThumbnail

	public init(_ asset: Asset) {
		self.id = asset.id
		self.sourceID = asset.sourceID
		self.isPaid = asset.isPaid
		self.accessibilityLabel = asset.accessibilityLabel
		self.displayDescription = asset.displayDescription
		self.primaryArtifactFileType = asset.artifacts.primary.fileType
		self.tags = asset.tags
		self.thumbnail = asset.thumbnail
	}

	public init(
		id: Asset.ID,
		sourceID: UUID,
		isPaid: Bool,
		accessibilityLabel: String?,
		displayDescription: String?,
		primaryArtifactFileType: UTType,
		tags: [Asset.Tag],
		thumbnail: AssetThumbnail
	) {
		self.id = id
		self.sourceID = sourceID
		self.isPaid = isPaid
		self.accessibilityLabel = accessibilityLabel
		self.displayDescription = displayDescription
		self.primaryArtifactFileType = primaryArtifactFileType
		self.tags = tags
		self.thumbnail = thumbnail
	}
}

// GUESS: curated collection of paginated AssetReferences.
public struct AssetCollection: Sendable {
	public struct ID: Hashable, Equatable, CustomStringConvertible, Sendable {
		public let rawValue: String

		public init(rawValue: String) {
			self.rawValue = rawValue
		}

		public var description: String {
			return rawValue
		}
	}

	public let id: ID
	public let assetPages: AsyncPaginated<AssetReference>

	public init(id: ID, assetPages: AsyncPaginated<AssetReference>) {
		self.id = id
		self.assetPages = assetPages
	}
}

// GUESS: lightweight reference to an AssetCollection.
public struct AssetCollectionReference: Equatable, Sendable {
	public let id: AssetCollection.ID
	public let sourceID: UUID
	public let displayName: String
	public let layoutKind: Int?

	public init(
		id: AssetCollection.ID,
		sourceID: UUID = UUID(),
		displayName: String,
		layoutKind: Int? = nil
	) {
		self.id = id
		self.sourceID = sourceID
		self.displayName = displayName
		self.layoutKind = layoutKind
	}
}

// GUESS: top-level asset feed grouping curated collections.
public struct AssetFeed: Sendable {
	public struct ID: Hashable, Equatable, CustomStringConvertible, Sendable {
		public let rawValue: String

		public init(rawValue: String) {
			self.rawValue = rawValue
		}

		public var description: String {
			return rawValue
		}
	}

	public struct Tag: RawRepresentable, Hashable, Equatable, Sendable {
		public let rawValue: String

		public init(rawValue: String) {
			self.rawValue = rawValue
		}

		public static let placeholder = Tag(rawValue: "placeholder")
	}

	public let id: ID
	public let collections: [AssetCollectionReference]

	public init(id: ID = ID(rawValue: "default"), collections: [AssetCollectionReference] = []) {
		self.id = id
		self.collections = collections
	}
}

// GUESS: lightweight reference to an AssetFeed.
public struct AssetFeedReference: Equatable, Sendable {
	public let id: AssetFeed.ID
	public let sourceID: UUID
	public let displayName: String
	public let iconName: String
	public let tags: [AssetFeed.Tag]
	public let associatedCategorySearchTag: Asset.Tag?

	public init(
		id: AssetFeed.ID,
		sourceID: UUID = UUID(),
		displayName: String,
		iconName: String = "",
		tags: [AssetFeed.Tag] = [],
		associatedCategorySearchTag: Asset.Tag? = nil
	) {
		self.id = id
		self.sourceID = sourceID
		self.displayName = displayName
		self.iconName = iconName
		self.tags = tags
		self.associatedCategorySearchTag = associatedCategorySearchTag
	}
}

// GUESS: catalog list of available AssetFeedReferences.
public struct AssetFeedList: Equatable, Sendable {
	public let feeds: [AssetFeedReference]

	public init(feeds: [AssetFeedReference] = []) {
		self.feeds = feeds
	}
}
