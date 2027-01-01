// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

public enum Podcasts: String, CaseIterable, Equatable, Hashable {
    case entitlements
    case experimentalPlayActionImplementations
    case heroJoeColorDebugger
    case homeStations
    case integratedTimeline
    case jetWidgetPushes
    case libraryCategoriesPageImpressionMetrics
    case libraryWidget
    case mercuryOnMac
    case modernStationSettings
    case ponderosaForceColdStart
    case recentlySearched
    case renderImplicitFollowsAsLocalShows
    case responsivePlayback
    case serialSortAutoDownloads
    case showWidget
    case simplifiedSyncDirtyHandling
    case speakTranslatedTranscript
    case staticTranscriptTextKit2
    case swiftUIShelfHeaders
    case tapToRateUsingAMS
    case upNextSplit
    case upNextTapToShowDetailExperiment
    case useShowPageTallForBackdrop

    public static var isPandoLinksEnabled: Bool { true }
    public static var isPandoChaptersEnabled: Bool { true }
    public static var isShowSearchAndFilterEnabled: Bool { true }
    public static var areTranscriptsSupportedOnPlatform: Bool { true }

    public static func scoutingSupportedForEpisode(isHLS: Bool, hasFairPlayDRM: Bool) -> Bool {
        isHLS && !hasFairPlayDRM
    }

    public static func liveTranscriptSupportedForEpisode(isHLS: Bool, hasFairPlayDRM: Bool) -> Bool {
        _ = hasFairPlayDRM
        return isHLS
    }
}

public final class PlaybackRateHelper {
    public static let standardRate: Float = 1.0
    public static let supportedRates: [Float] = [0.75, 1.0, 1.25, 1.5, 2.0]
    public static let extendedSupportedRatesStep: Float = 0.1
    public static let extendedSupportedRatesRange: ClosedRange<Float> = 0.5...3.0
    public static let extendedSupportedRatesVideoUpperBound: Float = 2.0
    public static let extendedSupportedRates: [Float] = [
        0.5, 0.6, 0.7, 0.8, 0.9,
        1.0, 1.1, 1.2, 1.3, 1.4,
        1.5, 1.6, 1.7, 1.8, 1.9,
        2.0, 2.1, 2.2, 2.3, 2.4,
        2.5, 2.6, 2.7, 2.8, 2.9, 3.0,
    ]

    public static func clampedRate(_ rate: Float, hasVideo: Bool) -> Float {
        guard rate.isFinite else { return standardRate }
        let upper = hasVideo ? extendedSupportedRatesVideoUpperBound : extendedSupportedRatesRange.upperBound
        return min(max(rate, extendedSupportedRatesRange.lowerBound), upper)
    }

    public static func localizedWithX(_ rate: Float) -> String {
        localizedWithX(rate, alwaysShowTenthsDigit: false)
    }

    public static func localizedWithX(_ rate: Float, alwaysShowTenthsDigit: Bool) -> String {
        let raw = rate.isFinite ? rate : standardRate
        let safe: Float = raw == 0 ? 0 : raw
        let formatter = NumberFormatter()
        formatter.numberStyle = .decimal
        formatter.minimumFractionDigits = alwaysShowTenthsDigit ? 1 : 0
        formatter.maximumFractionDigits = 2
        let text = formatter.string(from: NSNumber(value: safe)) ?? String(format: "%.1f", safe)
        return "\(text)x"
    }
}

public enum OAuthSessionError: Error, Equatable, Hashable {
    case cannotStart
    case couldNotPrepareRequest
    case userCancelledLogin
    case missingRedirectUrlFromWebAuthenticationSession
    case stateMismatch
    case missingShortLivedToken
    case oAuthAdamIdMismatch
    case unableToGetCommerceVerificationEndpointFromBag
    case cannotReformCommerceVerificationUrl
    case noStatusCodeFromCommerceVerificationEndpoint
    case commerceVerificationBadClientRequest
    case commerceVerificationServerError
    case commerceVerificationUnknownError
}

public protocol PlaybackError: Error {
}

public enum PodcastsPlaybackError {
    public enum PlayChapterError: Int, PlaybackError, CustomNSError, Equatable, Hashable {
        case noItemPlaying = 1
        case hasNoChapters = 2
        case firstChapterAlreadyPlaying = 3
        case lastChapterAlreadyPlaying = 4
        case remotePlayback = 5

        public static var errorDomain: String {
            "com.apple.podcasts.PlayChapterError"
        }

        public var errorCode: Int { rawValue }
    }

    public enum PlayerError: PlaybackError, CustomNSError, Equatable, Hashable {
        case noInternet
        case mediaNotSupported
        case mediaServicesWereReset
        case providerUnavailable(providerName: String?)

        public static var errorDomain: String {
            "com.apple.podcasts.PlayerError"
        }

        public var errorCode: Int {
            switch self {
            case .noInternet: return 1
            case .mediaNotSupported: return 2
            case .mediaServicesWereReset: return 3
            case .providerUnavailable: return 4
            }
        }
    }

    public enum FairPlayError: Int, PlaybackError, CustomNSError, Equatable, Hashable {
        case authenticationRequired = 1
        case notEntitled = 2
        case deviceLimit = 3
        case slotError = 4

        public static var errorDomain: String {
            "com.apple.podcasts.FairPlayError"
        }

        public var errorCode: Int { rawValue }
    }
}

public enum PlaybackErrorBehavior {
    public protocol ButtonRepresentable {
        var title: String { get }
    }

    public enum Role: Equatable, Hashable {
        case cancel
        case destructive
    }

    public struct Button: ButtonRepresentable, Equatable, Hashable {
        public let title: String
        public let role: Role

        public init(title: String, role: Role) {
            self.title = title
            self.role = role
        }
    }

    public struct Dialog {
        public let title: String?
        public let message: String?
        public let buttons: [ButtonRepresentable]

        public init(title: String?, message: String?, buttons: [ButtonRepresentable]) {
            self.title = title
            self.message = message
            self.buttons = buttons
        }
    }

    case dialog(Dialog)
    case ignore

    public var dialog: Dialog? {
        if case .dialog(let value) = self {
            return value
        }
        return nil
    }
}
