// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import os

extension Logger {
    public static let podcastsSubsystem = "com.apple.podcasts"

    public static let actions = Logger(subsystem: podcastsSubsystem, category: "actions")
    public static let appIntents = Logger(subsystem: podcastsSubsystem, category: "appIntents")
    public static let artwork = Logger(subsystem: podcastsSubsystem, category: "artwork")
    public static let backgroundTaskManager = Logger(subsystem: podcastsSubsystem, category: "backgroundTaskManager")
    public static let chapters = Logger(subsystem: podcastsSubsystem, category: "chapters")
    public static let cloudSync = Logger(subsystem: podcastsSubsystem, category: "cloudSync")
    public static let database = Logger(subsystem: podcastsSubsystem, category: "database")
    public static let downloads = Logger(subsystem: podcastsSubsystem, category: "downloads")
    public static let fairPlay = Logger(subsystem: podcastsSubsystem, category: "fairPlay")
    public static let feedUpdate = Logger(subsystem: podcastsSubsystem, category: "feedUpdate")
    public static let following = Logger(subsystem: podcastsSubsystem, category: "following")
    public static let inMemoryState = Logger(subsystem: podcastsSubsystem, category: "inMemoryState")
    public static let interests = Logger(subsystem: podcastsSubsystem, category: "interests")
    public static let js = Logger(subsystem: podcastsSubsystem, category: "js")
    public static let libraryShow = Logger(subsystem: podcastsSubsystem, category: "libraryShow")
    public static let lifecycle = Logger(subsystem: podcastsSubsystem, category: "lifecycle")
    public static let links = Logger(subsystem: podcastsSubsystem, category: "links")
    public static let metrics = Logger(subsystem: podcastsSubsystem, category: "metrics")
    public static let modernPlayback = Logger(subsystem: podcastsSubsystem, category: "modernPlayback")
    public static let navigation = Logger(subsystem: podcastsSubsystem, category: "navigation")
    public static let notifications = Logger(subsystem: podcastsSubsystem, category: "notifications")
    public static let nowPlaying = Logger(subsystem: podcastsSubsystem, category: "nowPlaying")
    public static let nowPlayingArtwork = Logger(subsystem: podcastsSubsystem, category: "nowPlayingArtwork")
    public static let playback = Logger(subsystem: podcastsSubsystem, category: "playback")
    public static let playbackPositionTracker = Logger(subsystem: podcastsSubsystem, category: "playbackPositionTracker")
    public static let playbackSettings = Logger(subsystem: podcastsSubsystem, category: "playbackSettings")
    public static let podcastsStatesCoordination = Logger(subsystem: podcastsSubsystem, category: "podcastsStatesCoordination")
    public static let ppt = Logger(subsystem: podcastsSubsystem, category: "ppt")
    public static let purchases = Logger(subsystem: podcastsSubsystem, category: "purchases")
    public static let restrictions = Logger(subsystem: podcastsSubsystem, category: "restrictions")
    public static let settings = Logger(subsystem: podcastsSubsystem, category: "settings")
    public static let shazam = Logger(subsystem: podcastsSubsystem, category: "shazam")
    public static let siriDonation = Logger(subsystem: podcastsSubsystem, category: "siriDonation")
    public static let tips = Logger(subsystem: podcastsSubsystem, category: "tips")
    public static let transcripts = Logger(subsystem: podcastsSubsystem, category: "transcripts")
    public static let ui = Logger(subsystem: podcastsSubsystem, category: "ui")
    public static let userActivity = Logger(subsystem: podcastsSubsystem, category: "userActivity")
    public static let widget = Logger(subsystem: podcastsSubsystem, category: "widget")
}

extension BinaryFloatingPoint {
    public var safeInt64: Int64? {
        guard isFinite else { return nil }
        return Int64(exactly: rounded(.towardZero))
    }
}

extension Dictionary {
    public init<S: Sequence>(probablyUniqueKeysWithValues keysAndValues: S)
    where S.Element == (Key, Value) {
        self.init(keysAndValues, uniquingKeysWith: { _, latest in latest })
    }
}

extension String {
    public static let eyebrowIconSpacing = "\u{2009}"
    public static let eyebrowSeparatorSymbol = " · "

    public enum NowPlayingBanner {
        public static let dismissedBanners = "NowPlayingBanner.dismissedBanners"
        public static let dismissedBannersAdamId = "NowPlayingBanner.dismissedBannersAdamId"
    }

    public enum Tips {
        public enum StayUpToDate {
            public static let dismissed = "Tips.StayUpToDate.dismissed"
            public static let presented = "Tips.StayUpToDate.presented"
        }

        public enum CategoriesSaved {
            public static let dismissed = "Tips.CategoriesSaved.dismissed"
            public static let presented = "Tips.CategoriesSaved.presented"
        }

        public enum NotFindingAnything {
            public static let dismissed = "Tips.NotFindingAnything.dismissed"
        }

        public enum AddFavoriteCategories {
            public enum Button {
                public static let dismissed = "Tips.AddFavoriteCategories.Button.dismissed"
                public static let presented = "Tips.AddFavoriteCategories.Button.presented"
            }

            public enum Search {
                public static let dismissed = "Tips.AddFavoriteCategories.Search.dismissed"
            }
        }

        public enum RemoveAbandonedDownloads {
            public static let dismissed = "Tips.RemoveAbandonedDownloads.dismissed"
        }

        public enum Popover {
            public static let presentationDelay = "Tips.Popover.presentationDelay"
        }
    }

    public enum Player {
        public static let adamIDOfColdStartQueuedEpisode = "Player.adamIDOfColdStartQueuedEpisode"
    }

    public enum Widget {
        public static func upNextWidgetEpisodeKey(forPersonaWithUniqueIdentifier id: String) -> String {
            "Widget.upNextEpisode.\(id)"
        }
    }

    public enum Account {
        public static let lastSignedInDSIDKey = "Account.lastSignedInDSID"
    }

    public func removingPrefix(_ prefix: String) -> String {
        guard !prefix.isEmpty, hasPrefix(prefix) else { return self }
        return String(dropFirst(prefix.count))
    }

    public var asMetadataSource: MetadataSource? {
        MetadataSource(rawValue: lowercased())
    }

    public init(playedOn date: Date, dateString: String) {
        _ = date
        self = "Played \(dateString)"
    }
}

extension Sequence {
    public func uniqued<T: Hashable>(by keyPath: KeyPath<Element, T>) -> [Element] {
        var seen: Set<T> = []
        var result: [Element] = []
        for element in self where seen.insert(element[keyPath: keyPath]).inserted {
            result.append(element)
        }
        return result
    }

    public func staggered() -> Zip2Sequence<[Element], DropFirstSequence<Self>> {
        zip(Array(self), dropFirst())
    }
}

extension Array {
    public mutating func safelyRemoveFirst() -> Element? {
        isEmpty ? nil : removeFirst()
    }

    public static func += (lhs: inout [Element], rhs: Element) {
        lhs.append(rhs)
    }
}

extension AsyncSequence {
    public func onNext(
        perform action: @escaping @Sendable (Element) async throws -> Void
    ) async throws -> Bool {
        var iterator = makeAsyncIterator()
        guard let next = try await iterator.next() else {
            return false
        }
        try await action(next)
        return true
    }
}

extension Double {
    public var roundedDownToNearestMillisecond: Double {
        guard isFinite, abs(self) < 4_503_599_627_370_496.0 else { return self }
        return (self * 1000.0).rounded(.down) / 1000.0
    }

    public func durationString(
        prefix: String? = nil,
        isExplicit: Bool = false,
        explicitSymbol: String? = nil,
        abbreviated: Bool = false
    ) -> String? {
        guard isFinite, self >= 0,
              let totalMinutes = Int(exactly: (self / 60.0).rounded()) else {
            return nil
        }
        let hours = totalMinutes / 60
        let minutes = totalMinutes % 60
        var core: String
        if hours > 0 {
            core = abbreviated ? "\(hours)h \(minutes)m" : "\(hours) hr \(minutes) min"
        } else {
            core = abbreviated ? "\(minutes)m" : "\(minutes) min"
        }
        if let prefix, !prefix.isEmpty {
            core = "\(prefix) \(core)"
        }
        if isExplicit {
            let sym = explicitSymbol ?? "E"
            core = "\(core) \(sym)"
        }
        return core
    }

    public func shortLowercaseResumeString(
        prefix: String? = nil,
        isExplicit: Bool = false,
        explicitSymbol: String? = nil
    ) -> String? {
        guard let base = durationString(
            prefix: prefix,
            isExplicit: isExplicit,
            explicitSymbol: explicitSymbol,
            abbreviated: true
        ) else {
            return nil
        }
        return "\(base.lowercased()) left"
    }
}

extension Collection {
    public var isNotEmpty: Bool {
        !isEmpty
    }
}

extension Collection where Element: Sendable {
    public func concurrentMap(
        _ transform: @escaping @Sendable (inout Element) async throws -> Void
    ) async throws -> [Element] {
        let items = Array(self)
        if items.isEmpty { return [] }
        return try await withThrowingTaskGroup(of: (Int, Element).self) { group in
            for (index, item) in items.enumerated() {
                group.addTask {
                    var copy = item
                    try await transform(&copy)
                    return (index, copy)
                }
            }
            var output = items
            for try await (index, updated) in group {
                output[index] = updated
            }
            return output
        }
    }
}

extension Optional where Wrapped == String {
    public var containsVisibleText: Bool {
        guard let value = self else { return false }
        return !value.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty
    }
}

extension Optional where Wrapped: Collection {
    public var isNotEmpty: Bool {
        guard let value = self else { return false }
        return !value.isEmpty
    }

    public var isEmpty: Bool {
        guard let value = self else { return true }
        return value.isEmpty
    }
}

extension Result {
    public var success: Success? {
        if case .success(let value) = self {
            return value
        }
        return nil
    }
}

extension Result where Success == Void, Failure == Error {
    public init(success: Bool, error: Error?) {
        if success {
            self = .success(())
        } else {
            self = .failure(
                error ?? NSError(
                    domain: "com.apple.podcasts.Result",
                    code: -1,
                    userInfo: [NSLocalizedDescriptionKey: "Operation failed"]
                )
            )
        }
    }
}
