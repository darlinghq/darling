// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreFoundation
import Foundation

public protocol UserDefaultsRepresentable {
    var userDefaultsValue: Any { get }
    init?(userDefaultsValue: Any)
}

@frozen
public struct AdamID: RawRepresentable, Equatable, Hashable, Codable, CustomStringConvertible,
    MetricsFieldRepresentable, UserDefaultsRepresentable
{
    public let rawValue: UInt64

    public static let empty = AdamID(rawValue: 0)

    public init(rawValue: UInt64) {
        self.rawValue = rawValue
    }

    public init?(_ string: String) {
        let trimmed = string.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !trimmed.isEmpty, let value = UInt64(trimmed) else {
            return nil
        }
        self.rawValue = value
    }

    public var isEmpty: Bool {
        rawValue == 0
    }

    public var description: String {
        String(rawValue)
    }

    public static func parse(_ string: String) throws -> AdamID {
        guard let parsed = AdamID(string) else {
            throw NSError(
                domain: "com.apple.podcasts.AdamID",
                code: 1,
                userInfo: [NSLocalizedDescriptionKey: "Invalid AdamID string"]
            )
        }
        return parsed
    }

    private static func _parseAny(_ value: Any) -> UInt64? {
        if type(of: value) == Bool.self {
            return nil
        }
        if type(of: value) == UInt64.self, let u = value as? UInt64 {
            return u
        }
        if type(of: value) == Int.self, let i = value as? Int {
            return i >= 0 ? UInt64(i) : nil
        }
        if type(of: value) == Int64.self, let i64 = value as? Int64 {
            return i64 >= 0 ? UInt64(i64) : nil
        }
        if let num = value as? NSNumber {
            guard CFGetTypeID(num) != CFBooleanGetTypeID(),
                  num.doubleValue.isFinite,
                  num.doubleValue >= 0,
                  let exact = UInt64(exactly: num) else {
                return nil
            }
            return exact
        }
        if let str = value as? String {
            return AdamID(str)?.rawValue
        }
        return nil
    }

    public func metricsFieldRepresentation() -> Any {
        String(rawValue)
    }

    public init?(metricsFieldValue: Any) {
        guard let parsed = Self._parseAny(metricsFieldValue) else { return nil }
        self.rawValue = parsed
    }

    public var userDefaultsValue: Any {
        NSNumber(value: rawValue)
    }

    public init?(userDefaultsValue: Any) {
        guard let parsed = Self._parseAny(userDefaultsValue) else { return nil }
        self.rawValue = parsed
    }
}

public struct StorageSpace: Equatable, Hashable, Codable {
    public let bytes: UInt64

    public init(bytes: UInt64) {
        self.bytes = bytes
    }

    public init(megabytes: UInt64) {
        let (product, overflow) = megabytes.multipliedReportingOverflow(by: 1_000_000)
        self.bytes = overflow ? UInt64.max : product
    }

    public static func == (lhs: StorageSpace, rhs: StorageSpace) -> Bool {
        lhs.bytes == rhs.bytes
    }
}

public enum PriceType: String, Equatable, Hashable, Codable, CustomStringConvertible {
    case stdq = "STDQ"
    case psub = "PSUB"
    case plus = "PLUS"
    case prmo = "PRMO"

    public static let fairPlayTypes: Set<PriceType> = [.psub, .plus]

    public var hasFairPlayDRM: Bool {
        Self.fairPlayTypes.contains(self)
    }

    public var description: String {
        rawValue
    }
}

public enum MetadataSource: String, Equatable, Hashable, Codable {
    case apple
    case provider
}

public enum CropCode: String, Equatable, Hashable {
    case upsellTall = "UT"
    case upsellWide = "UW"
    case upsellMac = "UM"
    case boundingBox = "bb"
    case searchEditorial = "se"
    case searchBackgroundLTR = "sl"
    case searchBackgroundRTL = "sr"
}

public protocol EpisodeState: Equatable {
}

public enum EpisodeDownloadState: EpisodeState, Equatable {
    case unknown
    case downloadable(assetURL: String)
    case downloading(Double, Bool)
    case downloaded(audioOnly: Bool, hasVideo: Bool, fromiTunesSync: Bool)

    public var isDownloadedEpisode: Bool {
        if case .downloaded = self { return true }
        return false
    }

    public var isEpisodeFromiTunesSync: Bool {
        if case .downloaded(_, _, let synced) = self { return synced }
        return false
    }

    public var downloadIsAudioOnly: Bool {
        if case .downloaded(let audioOnly, _, _) = self { return audioOnly }
        return false
    }

    public var downloadHasVideoOption: Bool {
        if case .downloaded(_, let hasVideo, _) = self { return hasVideo }
        return false
    }

    public var isDownloadingOrDownloaded: Bool {
        switch self {
        case .downloading, .downloaded:
            return true
        case .unknown, .downloadable:
            return false
        }
    }
}

public enum EpisodePlayState: EpisodeState, Equatable, Hashable {
    case unplayed
    case paused(positionInMilliseconds: Double, recordedDate: Date?, duration: Double)
    case playing(positionInMilliseconds: Double, recordedDate: Date?, duration: Double)
    case played(recordedDate: Date?)
    case pending

    public init(
        positionInMilliseconds: Double,
        completed: Bool,
        recordedDate: Date?,
        duration: Double
    ) {
        if completed {
            self = .played(recordedDate: recordedDate)
        } else if positionInMilliseconds.isFinite && positionInMilliseconds > 0 {
            self = .paused(
                positionInMilliseconds: positionInMilliseconds,
                recordedDate: recordedDate,
                duration: duration.isFinite ? max(0, duration) : 0
            )
        } else {
            self = .unplayed
        }
    }

    public var isEpisodePaused: Bool {
        if case .paused = self { return true }
        return false
    }

    public var isEpisodePlayed: Bool {
        if case .played = self { return true }
        return false
    }

    public var isEpisodePlaying: Bool {
        if case .playing = self { return true }
        return false
    }

    public var isPending: Bool {
        if case .pending = self { return true }
        return false
    }

    public static func == (lhs: EpisodePlayState, rhs: EpisodePlayState) -> Bool {
        switch (lhs, rhs) {
        case (.unplayed, .unplayed), (.pending, .pending):
            return true
        case (.played(let a), .played(let b)):
            return a == b
        case (.paused(let p1, let d1, let du1), .paused(let p2, let d2, let du2)):
            return p1 == p2 && d1 == d2 && du1 == du2
        case (.playing(let p1, let d1, let du1), .playing(let p2, let d2, let du2)):
            return p1 == p2 && d1 == d2 && du1 == du2
        default:
            return false
        }
    }

    public func hash(into hasher: inout Hasher) {
        switch self {
        case .unplayed:
            hasher.combine(0)
        case .paused(let p, let d, let du):
            hasher.combine(1); hasher.combine(p); hasher.combine(d); hasher.combine(du)
        case .playing(let p, let d, let du):
            hasher.combine(2); hasher.combine(p); hasher.combine(d); hasher.combine(du)
        case .played(let d):
            hasher.combine(3); hasher.combine(d)
        case .pending:
            hasher.combine(4)
        }
    }
}

@frozen
public enum EpisodeUserFilter: Equatable, Hashable {
    case all
    case unplayed
    case downloaded
    case bookmarked
    case subscriber
    case video
    case season(Int64)

    public static func defaultFilter(seasonToShow: Int64?, hidesPlayedEpisodes: Bool) -> EpisodeUserFilter {
        if let season = seasonToShow {
            return .season(season)
        }
        return hidesPlayedEpisodes ? .unplayed : .all
    }

    public static func allAvailableFilters(
        seasonNumbers: [Int64],
        hasBookmarkedEpisodes: Bool,
        hasPlayedEpisodes: Bool,
        hasSubscriberEpisodes: Bool,
        hasVideoEpisodes: Bool
    ) -> [EpisodeUserFilter] {
        var result: [EpisodeUserFilter] = [.all]
        if hasPlayedEpisodes { result.append(.unplayed) }
        result.append(.downloaded)
        if hasBookmarkedEpisodes { result.append(.bookmarked) }
        if hasSubscriberEpisodes { result.append(.subscriber) }
        if hasVideoEpisodes { result.append(.video) }
        for season in Set(seasonNumbers).sorted(by: >) {
            result.append(.season(season))
        }
        return result
    }

    public var isSeasonal: Bool {
        if case .season = self { return true }
        return false
    }

    public var title: String {
        switch self {
        case .all: return "All Episodes"
        case .unplayed: return "Unplayed"
        case .downloaded: return "Downloaded"
        case .bookmarked: return "Saved"
        case .subscriber: return "Subscriber Only"
        case .video: return "Video"
        case .season(let n): return "Season \(n)"
        }
    }

    public func shelfTitle(hidesPlayedEpisodes: Bool) -> String {
        if case .all = self, hidesPlayedEpisodes {
            return "Unplayed Episodes"
        }
        return title
    }

    public var symbolName: String? {
        switch self {
        case .all: return nil
        case .unplayed: return "circle.fill"
        case .downloaded: return "arrow.down.circle"
        case .bookmarked: return "bookmark"
        case .subscriber: return "star.circle"
        case .video: return "video"
        case .season: return nil
        }
    }

    public var emptyMessage: String {
        "No \(title)"
    }

    public var flipUpdateState: EpisodeUserFilter {
        switch self {
        case .all: return .unplayed
        case .unplayed: return .all
        default: return self
        }
    }

    public var shouldResetOnNewVisit: Bool {
        switch self {
        case .all, .unplayed: return false
        default: return true
        }
    }

    public var supportsHidesPlayedEpisodes: Bool {
        switch self {
        case .all, .season: return true
        default: return false
        }
    }

    public var canonical: EpisodeUserFilter {
        self
    }

    public static func == (lhs: EpisodeUserFilter, rhs: EpisodeUserFilter) -> Bool {
        switch (lhs, rhs) {
        case (.all, .all), (.unplayed, .unplayed), (.downloaded, .downloaded),
             (.bookmarked, .bookmarked), (.subscriber, .subscriber), (.video, .video):
            return true
        case (.season(let a), .season(let b)):
            return a == b
        default:
            return false
        }
    }
}
