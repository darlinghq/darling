// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import FeatureFlags
import Foundation

// MARK: - Versioning & Feature Flags

// GUESS: application data model version ordering.
public enum JournalAppVersion: Int16, Comparable, Equatable, Hashable, Sendable {
	case none = 0
	case fall2025 = 1

	public static var current: JournalAppVersion { .fall2025 }

	public static func < (lhs: JournalAppVersion, rhs: JournalAppVersion) -> Bool {
		lhs.rawValue < rhs.rawValue
	}
}

// GUESS: feature flag keys backed by FeatureFlags.isFeatureEnabled.
public enum JournalFeatureFlags: FeatureFlagsKey, Equatable, Hashable, Sendable {
	case canvasPush
	case richCanvas
	case enhancedSync
	case mapViewPhotos
	case suggestionsAPI
	case followupPrompts
	case inspectorColumn
	case mapViewWorkouts
	case recentlyDeleted
	case fullScreenViewer
	case multipleJournals
	case portraitAssetGrid
	case insightsHighlights
	case statefulNavigation
	case debug
	case search
	case location

	public var domain: StaticString { "JournalShared" }

	public var feature: StaticString {
		switch self {
		case .canvasPush: return "canvasPush"
		case .richCanvas: return "richCanvas"
		case .enhancedSync: return "enhancedSync"
		case .mapViewPhotos: return "mapViewPhotos"
		case .suggestionsAPI: return "suggestionsAPI"
		case .followupPrompts: return "followupPrompts"
		case .inspectorColumn: return "inspectorColumn"
		case .mapViewWorkouts: return "mapViewWorkouts"
		case .recentlyDeleted: return "recentlyDeleted"
		case .fullScreenViewer: return "fullScreenViewer"
		case .multipleJournals: return "multipleJournals"
		case .portraitAssetGrid: return "portraitAssetGrid"
		case .insightsHighlights: return "insightsHighlights"
		case .statefulNavigation: return "statefulNavigation"
		case .debug: return "debug"
		case .search: return "search"
		case .location: return "location"
		}
	}

	public var isEnabled: Bool {
		FeatureFlags.isFeatureEnabled(self)
	}
}

// MARK: - Core Enums

// GUESS: source that produced an entry asset.
public enum AssetSource: String, Equatable, Hashable, Sendable {
	case audioPicker
	case imagePicker
	case cameraPicker
	case drawingCanvas
	case locationPicker
	case suggestionSheet
	case intelligentToolbox
	case unknown
	case external
	case automatic
}

// GUESS: creation source for a new entry.
public enum EntrySource: Equatable, Hashable, Sendable {
	case blankEntry
}

// GUESS: UserDefaults preference keys.
public enum SettingsKey: String, Equatable, Hashable, Sendable {
	case lockJournalState
	case saveToPhotos
	case addEntryTitle
	case debugSessionName
	case resetAnalyticsID
	case analyticsEndpoint
	case addCurrentLocation
	case streakReminderHour
	case alwaysUseMomentDate
	case streakReminderMinute
	case cloudKitSyncingEnabled
	case journalingScheduleData
	case isStreakReminderEnabled
	case skipJournalingSuggestions
	case cloudKitStagingEnvironment
	case isJournalingScheduleEnabled
	case journalingScheduleDataLegacy
	case objectURIsNeedingSpotlightReindexing
}

// GUESS: media presentation category for audio/music/podcast assets.
public enum MediaViewType: Equatable, Hashable, Sendable {
	case thirdPartyMedia
	case thirdPartyMediaAlbum
	case thirdPartyMediaArtist
	case podcastArtist
	case song
	case podcast
	case audiobook
	case songAlbum
}

// GUESS: placement slot for an asset inside an entry layout.
public enum AssetPlacement: Equatable, Hashable, CustomDebugStringConvertible, Sendable {
	case grid(Int)
	case slim
	case canvas
	case hidden

	public static let maxGridCount: Int = 4

	public init(_ index: Int) {
		if index < 0 {
			self = .hidden
		} else if index < Self.maxGridCount {
			self = .grid(index)
		} else {
			self = .canvas
		}
	}

	public var sortIndex: Int {
		switch self {
		case .grid(let idx): return idx
		case .slim: return Self.maxGridCount
		case .canvas: return Self.maxGridCount + 1
		case .hidden: return -1
		}
	}

	public var debugDescription: String {
		switch self {
		case .grid(let idx): return "grid(\(idx))"
		case .slim: return "slim"
		case .canvas: return "canvas"
		case .hidden: return "hidden"
		}
	}
}

// GUESS: origin of an entry's date timestamp.
public enum EntryDateSource: String, Equatable, Hashable, Sendable {
	case photo
	case custom
	case moment
	case unknown
	case creation
}

// GUESS: timeline entry sort order persisted in shared preferences.
public enum EntriesSortOrder: String, Equatable, Hashable, Sendable {
	case entryDate
	case momentDate

	private static let lock = NSLock()
	private static var _timeline: EntriesSortOrder = .entryDate

	public static var timeline: EntriesSortOrder {
		get {
			lock.lock()
			defer { lock.unlock() }
			return _timeline
		}
		set {
			lock.lock()
			_timeline = newValue
			lock.unlock()
		}
	}

	public func getSortDescriptors() -> [NSSortDescriptor] {
		switch self {
		case .entryDate:
			return [NSSortDescriptor(key: "entryDate", ascending: false)]
		case .momentDate:
			return [NSSortDescriptor(key: "momentDate", ascending: false)]
		}
	}
}

// GUESS: search token identifier for filtering entries.
public enum TokenTypeIdentifier: String, Equatable, Hashable, Sendable {
	case bookmarked
	case reflection
	case stateOfMind
	case conversation
	case attachmentsOnly
	case audio
	case media
	case photo
	case place
	case video
	case drawing
	case activity
	case confetti
	case textOnly

	public var initialSuggestionsRankOrder: Int {
		switch self {
		case .bookmarked: return 0
		case .photo: return 1
		case .video: return 2
		case .place: return 3
		case .activity: return 4
		case .audio: return 5
		case .media: return 6
		case .stateOfMind: return 7
		case .reflection: return 8
		case .drawing: return 9
		case .conversation: return 10
		case .confetti: return 11
		case .attachmentsOnly: return 12
		case .textOnly: return 13
		}
	}
}

// GUESS: fallback rendering mode for entries created by newer schema versions.
public enum UnsupportedEntryMode: Int16, CaseIterable, Equatable, Hashable, Sendable {
	case none = 0
	case plainText = 1
	case attributedText = 2
	case hiddenText = 3
	case hiddenAll = 4
}

// GUESS: analytics environment endpoint names.
public enum AnalyticsEndpointName: String, CaseIterable, Identifiable, Equatable, Hashable, Sendable {
	case production
	case development
	case qa
	case test
	case staging

	public var id: String { rawValue }
}

// GUESS: named catalog color identifier.
public enum AssetCatalogColor: String, RawRepresentable, Equatable, Hashable, Sendable {
	case primary = "primary"
}

// GUESS: motion activity classification.
public enum MotionActivityTypeEnum: String, Equatable, Hashable, Sendable {
	case walking
}

// GUESS: map thumbnail size category.
public enum MapSize: Equatable, Hashable, CustomStringConvertible, Sendable {
	case grid
	case small
	case hidden

	public var description: String {
		switch self {
		case .grid: return "grid"
		case .small: return "small"
		case .hidden: return "hidden"
		}
	}
}

// GUESS: sidebar layout preferences.
public struct SidebarPreferences: Equatable, Hashable, Sendable {
	public enum Brick: Equatable, Hashable, Sendable {
		case places
		case insights
	}

	public init() {}
}

// GUESS: sRGB color components.
public struct SRGBColor: Codable, Equatable, Hashable, Sendable {
	public let red: Double
	public let green: Double
	public let blue: Double
	public let alpha: Double

	public init(red: Double = 0, green: Double = 0, blue: Double = 0, alpha: Double = 1) {
		self.red = red
		self.green = green
		self.blue = blue
		self.alpha = alpha
	}
}

// GUESS: asset category enumeration.
public enum AssetType: String, Equatable, Hashable, CustomStringConvertible, Sendable {
	case genericMap
	case reflection
	case multiPinMap
	case placeholder
	case stateOfMind
	case streakEvent
	case workoutIcon
	case workoutRoute
	case motionActivity
	case thirdPartyMedia
	case book
	case link
	case audio
	case music
	case photo
	case video
	case visit
	case contact
	case drawing
	case podcast
	case unknown
	case confetti
	case livePhoto

	public static var mediaTypes: [AssetType] {
		[.music, .podcast, .thirdPartyMedia]
	}

	public var tokenTypeIdentifier: TokenTypeIdentifier? {
		switch self {
		case .photo, .livePhoto: return .photo
		case .video: return .video
		case .audio: return .audio
		case .music, .podcast, .thirdPartyMedia: return .media
		case .visit, .genericMap, .multiPinMap: return .place
		case .workoutIcon, .workoutRoute, .motionActivity: return .activity
		case .stateOfMind: return .stateOfMind
		case .reflection: return .reflection
		case .drawing: return .drawing
		case .confetti: return .confetti
		case .book, .link, .contact, .streakEvent, .placeholder, .unknown: return nil
		}
	}

	public var allowedInGrid: Bool {
		switch self {
		case .photo, .livePhoto, .video, .drawing, .visit, .genericMap, .multiPinMap,
			 .workoutIcon, .workoutRoute, .music, .podcast, .thirdPartyMedia, .book, .link, .contact:
			return true
		case .audio, .reflection, .stateOfMind, .streakEvent, .motionActivity, .confetti, .placeholder, .unknown:
			return false
		}
	}

	public var description: String { rawValue }
}
