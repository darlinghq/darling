// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

public protocol MetricsFieldRepresentable {
    func metricsFieldRepresentation() -> Any
    init?(metricsFieldValue: Any)
}

extension URL: MetricsFieldRepresentable {
    public func metricsFieldRepresentation() -> Any {
        absoluteString
    }

    public init?(metricsFieldValue: Any) {
        if let url = metricsFieldValue as? URL {
            self = url
            return
        }
        guard let str = metricsFieldValue as? String, let url = URL(string: str) else {
            return nil
        }
        self = url
    }
}

public struct MetricsActionType: RawRepresentable, Equatable, Hashable {
    public let rawValue: String
    public init(rawValue: String) { self.rawValue = rawValue }

    public static let activate = Self(rawValue: "activate")
    public static let add = Self(rawValue: "add")
    public static let cancelDownload = Self(rawValue: "cancelDownload")
    public static let clear = Self(rawValue: "clear")
    public static let deactivate = Self(rawValue: "deactivate")
    public static let dismiss = Self(rawValue: "dismiss")
    public static let download = Self(rawValue: "download")
    public static let favorite = Self(rawValue: "favorite")
    public static let follow = Self(rawValue: "follow")
    public static let hint = Self(rawValue: "hint")
    public static let input = Self(rawValue: "input")
    public static let navigate = Self(rawValue: "navigate")
    public static let openDocument = Self(rawValue: "openDocument")
    public static let pause = Self(rawValue: "pause")
    public static let play = Self(rawValue: "play")
    public static let remove = Self(rawValue: "remove")
    public static let removeDownload = Self(rawValue: "removeDownload")
    public static let report = Self(rawValue: "report")
    public static let save = Self(rawValue: "save")
    public static let select = Self(rawValue: "select")
    public static let share = Self(rawValue: "share")
    public static let submit = Self(rawValue: "submit")
    public static let suggestLess = Self(rawValue: "suggestLess")
    public static let tapToRate = Self(rawValue: "tapToRate")
    public static let turnOffAutoDownloads = Self(rawValue: "turnOffAutoDownloads")
    public static let turnOnAutoDownloads = Self(rawValue: "turnOnAutoDownloads")
    public static let unadd = Self(rawValue: "unadd")
    public static let undoSuggestLess = Self(rawValue: "undoSuggestLess")
    public static let unfavorite = Self(rawValue: "unfavorite")
    public static let unfollow = Self(rawValue: "unfollow")
    public static let unsave = Self(rawValue: "unsave")
}

public struct MetricsTargetID: RawRepresentable, Equatable, Hashable {
    public let rawValue: String
    public init(rawValue: String) { self.rawValue = rawValue }

    public static let addFavoriteCategories = Self(rawValue: "addFavoriteCategories")
    public static let browse = Self(rawValue: "browse")
    public static let cancel = Self(rawValue: "cancel")
    public static let categories = Self(rawValue: "categories")
    public static let channels = Self(rawValue: "channels")
    public static let clear = Self(rawValue: "clear")
    public static let close = Self(rawValue: "close")
    public static let done = Self(rawValue: "done")
    public static let downloaded = Self(rawValue: "downloaded")
    public static let downloading = Self(rawValue: "downloading")
    public static let latestEpisodes = Self(rawValue: "latestEpisodes")
    public static let library = Self(rawValue: "library")
    public static let listen = Self(rawValue: "listen")
    public static let manage = Self(rawValue: "manage")
    public static let manageFavoriteCategories = Self(rawValue: "manageFavoriteCategories")
    public static let notNow = Self(rawValue: "notNow")
    public static let recentlyUpdated = Self(rawValue: "recentlyUpdated")
    public static let rssEpisode = Self(rawValue: "rssEpisode")
    public static let saveFavoriteCategories = Self(rawValue: "saveFavoriteCategories")
    public static let saved = Self(rawValue: "saved")
    public static let search = Self(rawValue: "search")
    public static let seeAll = Self(rawValue: "seeAll")
    public static let seeAllMyChannels = Self(rawValue: "seeAllMyChannels")
    public static let shows = Self(rawValue: "shows")
    public static let station = Self(rawValue: "station")
    public static let topCharts = Self(rawValue: "topCharts")
    public static let turnVideoOff = Self(rawValue: "turnVideoOff")
    public static let turnVideoOn = Self(rawValue: "turnVideoOn")
    public static let viewTranscript = Self(rawValue: "viewTranscript")
}

public struct MetricsPageID: RawRepresentable, Equatable, Hashable {
    public let rawValue: String
    public init(rawValue: String) { self.rawValue = rawValue }

    public static let browse = Self(rawValue: "browse")
    public static let categories = Self(rawValue: "categories")
    public static let channels = Self(rawValue: "channels")
    public static let downloaded = Self(rawValue: "downloaded")
    public static let focus = Self(rawValue: "focus")
    public static let fromYourShows = Self(rawValue: "fromYourShows")
    public static let latestEpisodes = Self(rawValue: "latestEpisodes")
    public static let library = Self(rawValue: "library")
    public static let listenNow = Self(rawValue: "listenNow")
    public static let multipleSubscriptionsFound = Self(rawValue: "multipleSubscriptionsFound")
    public static let nowPlaying = Self(rawValue: "nowPlaying")
    public static let recentlyPlayed = Self(rawValue: "recentlyPlayed")
    public static let recentlyUpdated = Self(rawValue: "recentlyUpdated")
    public static let saved = Self(rawValue: "saved")
    public static let search = Self(rawValue: "search")
    public static let sharedWithYou = Self(rawValue: "sharedWithYou")
    public static let shows = Self(rawValue: "shows")
    public static let station = Self(rawValue: "station")
    public static let stationSettings = Self(rawValue: "stationSettings")
    public static let unknown = Self(rawValue: "unknown")
    public static let upNext = Self(rawValue: "upNext")
    public static let welcomeSheet = Self(rawValue: "welcomeSheet")
}

public struct MetricsTargetType: RawRepresentable, Equatable, Hashable {
    public let rawValue: String
    public init(rawValue: String) { self.rawValue = rawValue }

    public static let banner = Self(rawValue: "banner")
    public static let bubbleTip = Self(rawValue: "bubbleTip")
    public static let button = Self(rawValue: "button")
    public static let category = Self(rawValue: "category")
    public static let description = Self(rawValue: "description")
    public static let filter = Self(rawValue: "filter")
    public static let interactiveModule = Self(rawValue: "interactiveModule")
    public static let key = Self(rawValue: "key")
    public static let link = Self(rawValue: "link")
    public static let listItem = Self(rawValue: "listItem")
    public static let lockup = Self(rawValue: "lockup")
    public static let powerSwoosh = Self(rawValue: "powerSwoosh")
    public static let powerSwooshItem = Self(rawValue: "powerSwooshItem")
    public static let swoosh = Self(rawValue: "swoosh")
    public static let tab = Self(rawValue: "tab")
    public static let tapToRate = Self(rawValue: "tapToRate")
    public static let transcriptText = Self(rawValue: "transcriptText")
}

public struct MetricsPageType: RawRepresentable, Equatable, Hashable {
    public let rawValue: String
    public init(rawValue: String) { self.rawValue = rawValue }

    public static let category = Self(rawValue: "category")
    public static let channel = Self(rawValue: "channel")
    public static let episode = Self(rawValue: "episode")
    public static let genre = Self(rawValue: "genre")
    public static let landing = Self(rawValue: "landing")
    public static let nowPlaying = Self(rawValue: "nowPlaying")
    public static let prompt = Self(rawValue: "prompt")
    public static let queue = Self(rawValue: "queue")
    public static let room = Self(rawValue: "room")
    public static let search = Self(rawValue: "search")
    public static let searchResults = Self(rawValue: "searchResults")
    public static let settings = Self(rawValue: "settings")
    public static let show = Self(rawValue: "show")
    public static let transcript = Self(rawValue: "transcript")
    public static let upsell = Self(rawValue: "upsell")
    public static let welcome = Self(rawValue: "welcome")
}

public struct MetricsPageContext: RawRepresentable, Equatable, Hashable {
    public let rawValue: String
    public init(rawValue: String) { self.rawValue = rawValue }

    public static let bookmarks = Self(rawValue: "bookmarks")
    public static let browse = Self(rawValue: "browse")
    public static let categories = Self(rawValue: "categories")
    public static let channels = Self(rawValue: "channels")
    public static let downloaded = Self(rawValue: "downloaded")
    public static let latestEpisodes = Self(rawValue: "latestEpisodes")
    public static let library = Self(rawValue: "library")
    public static let listen = Self(rawValue: "listen")
    public static let nowPlaying = Self(rawValue: "nowPlaying")
    public static let recentlyUpdated = Self(rawValue: "recentlyUpdated")
    public static let search = Self(rawValue: "search")
    public static let shows = Self(rawValue: "shows")
    public static let station = Self(rawValue: "station")
    public static let topCharts = Self(rawValue: "topCharts")
}

public struct MetricsWidgetContext: Equatable, Hashable {
    public let widgetID: String
    public let name: String
    public let size: Int
    public let subjectID: String?

    public init(widgetID: String, name: String, size: Int, subjectID: String? = nil) {
        self.widgetID = widgetID
        self.name = name
        self.size = size
        self.subjectID = subjectID
    }

    public var metricsDictionary: [String: Any] {
        var dict: [String: Any] = [
            "widgetID": widgetID,
            "name": name,
            "size": size,
        ]
        if let subjectID {
            dict["subjectID"] = subjectID
        }
        return dict
    }
}
