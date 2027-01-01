// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Media, book, link, audio, music, podcast, contact, and drawing AssetMetadata
// models for JournalShared (Wave 1B). GUESS throughout where inferred from dynamic imports.

import CoreGraphics
@preconcurrency import Foundation

// MARK: - Codable Conformances for Wave 1A Enums

extension AssetSource: Codable {}

extension MotionActivityTypeEnum: Codable {}

extension MediaViewType: Codable {
	public init(from decoder: Decoder) throws {
		let container = try decoder.singleValueContainer()
		let raw = try container.decode(String.self)
		switch raw {
		case "thirdPartyMedia": self = .thirdPartyMedia
		case "thirdPartyMediaAlbum": self = .thirdPartyMediaAlbum
		case "thirdPartyMediaArtist": self = .thirdPartyMediaArtist
		case "podcastArtist": self = .podcastArtist
		case "song": self = .song
		case "podcast": self = .podcast
		case "audiobook": self = .audiobook
		case "songAlbum": self = .songAlbum
		default:
			throw DecodingError.dataCorruptedError(
				in: container,
				debugDescription: "Unknown MediaViewType: \(raw)"
			)
		}
	}

	public func encode(to encoder: Encoder) throws {
		var container = encoder.singleValueContainer()
		let raw: String
		switch self {
		case .thirdPartyMedia: raw = "thirdPartyMedia"
		case .thirdPartyMediaAlbum: raw = "thirdPartyMediaAlbum"
		case .thirdPartyMediaArtist: raw = "thirdPartyMediaArtist"
		case .podcastArtist: raw = "podcastArtist"
		case .song: raw = "song"
		case .podcast: raw = "podcast"
		case .audiobook: raw = "audiobook"
		case .songAlbum: raw = "songAlbum"
		}
		try container.encode(raw)
	}
}

// MARK: - Book, Link, Contact & Drawing Metadata

public struct BookAssetMetadata: AssetMetadata, Codable, Equatable, Hashable, Sendable {
	public let mediaId: String
	public let title: String?
	public let author: String?
	public let timeOfPurchase: Date?

	public init(mediaId: String, title: String?, author: String?, timeOfPurchase: Date?) {
		self.mediaId = mediaId
		self.title = title
		self.author = author
		self.timeOfPurchase = timeOfPurchase
	}
}

public struct LinkAssetMetadata: AssetMetadata, Codable, Equatable, Hashable, Sendable {
	public let data: Data
	public let date: Date?
	public let url: URL?

	public init(data: Data, date: Date?, url: URL?) {
		self.data = data
		self.date = date
		self.url = url
	}
}

public struct ContactAssetMetadata: AssetMetadata, Codable, Equatable, Hashable, Sendable {
	public let name: String
	public let startTime: Date?
	public let endTime: Date?
	public let duration: Double?
	public let numberOfExchanges: Int?

	public init(
		name: String,
		startTime: Date?,
		endTime: Date?,
		duration: Double?,
		numberOfExchanges: Int?
	) {
		self.name = name
		self.startTime = startTime
		self.endTime = endTime
		self.duration = duration
		self.numberOfExchanges = numberOfExchanges
	}
}

public struct DrawingAssetMetadata: AssetMetadata, Codable, Equatable, Hashable, Sendable {
	public let drawingData: Data
	public let indexableContent: String?

	public init(drawingData: Data, indexableContent: String?) {
		self.drawingData = drawingData
		self.indexableContent = indexableContent
	}
}

// MARK: - Audio, Music, Podcast & Third-Party Media Metadata

public struct AudioAssetMetadata: AssetMetadata, Codable, Equatable, Hashable, Sendable {
	public let duration: Double?
	public let intensities: [CGFloat]?
	public let recordingDate: Date?
	public let transcriptSegments: [TranscriptViewModelSegment]?

	public init(
		duration: Double?,
		intensities: [CGFloat]?,
		recordingDate: Date?,
		transcriptSegments: [TranscriptViewModelSegment]?
	) {
		self.duration = duration
		self.intensities = intensities
		self.recordingDate = recordingDate
		self.transcriptSegments = transcriptSegments
	}
}

public struct MusicAssetMetadata: AssetMetadata, Codable, Equatable, Hashable, Sendable {
	public let mediaId: String
	public let mediaURL: URL?
	public let artistName: String?
	public let song: String?
	public let albumName: String?
	public let numberOfTimesPlayed: Int?
	public let startTime: Date?
	public let mediaType: MediaViewType?

	public init(
		mediaId: String,
		mediaURL: URL?,
		artistName: String?,
		song: String?,
		albumName: String?,
		numberOfTimesPlayed: Int?,
		startTime: Date?,
		mediaType: MediaViewType?
	) {
		self.mediaId = mediaId
		self.mediaURL = mediaURL
		self.artistName = artistName
		self.song = song
		self.albumName = albumName
		self.numberOfTimesPlayed = numberOfTimesPlayed
		self.startTime = startTime
		self.mediaType = mediaType
	}
}

public struct PodcastAssetMetadata: AssetMetadata, Codable, Equatable, Hashable, Sendable {
	public let mediaId: String
	public let title: String?
	public let author: String?
	public let mediaURL: URL?
	public let timePlayed: Date?
	public let numberOfTimesPlayed: Int?
	public let mediaType: MediaViewType?

	public init(
		mediaId: String,
		title: String?,
		author: String?,
		mediaURL: URL?,
		timePlayed: Date?,
		numberOfTimesPlayed: Int?,
		mediaType: MediaViewType?
	) {
		self.mediaId = mediaId
		self.title = title
		self.author = author
		self.mediaURL = mediaURL
		self.timePlayed = timePlayed
		self.numberOfTimesPlayed = numberOfTimesPlayed
		self.mediaType = mediaType
	}
}

public struct ThirdPartyMediaAssetMetadata: AssetMetadata, Codable, Equatable, Hashable, Sendable {
	public enum ColorVariant: String, Codable, Equatable, Hashable, Sendable {
		case light
		case dark
		case veryDark
	}

	public let appName: String?
	public let mediaURL: URL?
	public let artistName: String?
	public let song: String?
	public let albumName: String?
	public let startTime: Date?
	public let mediaType: MediaViewType
	public let colorVariant: ColorVariant?
	public let appBackgroundColor: SIMD3<Double>?

	public init(
		appName: String? = nil,
		mediaURL: URL? = nil,
		artistName: String? = nil,
		song: String? = nil,
		albumName: String? = nil,
		startTime: Date? = nil,
		mediaType: MediaViewType = .thirdPartyMedia,
		colorVariant: ColorVariant? = nil,
		appBackgroundColor: SIMD3<Double>? = nil
	) {
		self.appName = appName
		self.mediaURL = mediaURL
		self.artistName = artistName
		self.song = song
		self.albumName = albumName
		self.startTime = startTime
		self.mediaType = mediaType
		self.colorVariant = colorVariant
		self.appBackgroundColor = appBackgroundColor
	}
}
