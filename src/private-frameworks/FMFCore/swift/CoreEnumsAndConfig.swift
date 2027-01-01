// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Contacts
import CoreLocation
import FMFCoreShims
import FindMyLocate
import Foundation

public var FMFCorePreferenceDomain: String { "com.apple.icloud.fmfd" }
public var FMTabInfoTimeSpent: String { "FMTabInfoTimeSpent" }
public var FMTabInfoCurrentTab: String { "FMTabInfoCurrentTab" }
public var FMTabInfoLastVisited: String { "FMTabInfoLastVisited" }

public enum FMFConfigValue: Equatable, Hashable, Sendable {
    case fenceSetupLink
    case liveAnimationInterval
    case pendingRemoveGracePeriod
    case inaccuracyRadiusThreshold
    case peopleFindingNearbyDistance
    case appBackgroundSubscriptionsTimeout
}

public func FMFGlobalConfig<T>(_ key: FMFConfigValue, fallback: T) -> T {
    _ = key
    return fallback
}

public func FMFWaldoGlobalConfig<T>(_ key: FMFConfigValue, fallback: T) -> T {
    _ = key
    return fallback
}

public func FMFDimplekeyGlobalConfig<T>(_ key: FMFConfigValue, fallback: T) -> T {
    _ = key
    return fallback
}

public struct FMFConfig: Equatable, Sendable {
    public let maxNotifyMeFences: Int

    public init(maxNotifyMeFences: Int = 20) {
        self.maxNotifyMeFences = max(0, maxNotifyMeFences)
    }
}

public struct InitialTabInfo: Equatable, Sendable {
    public let lastVisitedTimes: [Double]
    public let currentTab: [Double]
    public let timeSpent: [Double]

    public init(lastVisitedTimes: [Double], currentTab: [Double], timeSpent: [Double]) {
        self.lastVisitedTimes = lastVisitedTimes
        self.currentTab = currentTab
        self.timeSpent = timeSpent
    }

    public init() {
        self.lastVisitedTimes = []
        self.currentTab = []
        self.timeSpent = []
    }
}

public enum FMWindowStatePrefKeys: String, Equatable, Hashable, Sendable {
    case windowVisible = "FMWindowVisible"
    case frontMostWindow = "FMFrontMostWindow"
}

open class FMDemoManager {
    public static var peopleDemoEnabled: Bool { false }
}

public enum FMFDemoError: Error, Equatable, Hashable, Sendable {
    case unavailable
}

public enum FMFActionStatus: Int, Equatable, Hashable, Sendable {
    case unknown = 0
    case success = 1
    case error = 2
}

public enum FMFActionsError: Error, Equatable, Hashable, Sendable {
    case unavailableInDemoMode
    case maxLabels
}

public enum FMFAlertType: Equatable, Hashable, Sendable {
    case networkIssue
    case initialization
    case recurrentNetworkIssue
}

public enum FMFAddressLevelType: Equatable, Hashable, Sendable {
    case street
    case city
    case state
    case country
}

public enum FMFLocationSource: Equatable, Hashable, Sendable {
    case legacy
    case secureLive
    case secureProactiveShallow
    case stewie
}

public enum FMFLabelSourceType: Equatable, Hashable, Sendable {
    case premises
}

public enum FMFLabelSaveType: Equatable, Hashable, Sendable {
    case custom
}

public enum FMFDefaultLabel: String, CaseIterable, Equatable, Hashable, Sendable {
    case home = "Home"
    case work = "Work"
    case school = "School"
    case gym = "Gym"
    case other = "Other"

    public var localizedLabel: String { rawValue }
}

public struct FMFRelationshipType: OptionSet, Equatable, Hashable, Sendable {
    public let rawValue: Int

    public init(rawValue: Int) {
        self.rawValue = rawValue
    }

    public static var none: FMFRelationshipType { FMFRelationshipType(rawValue: 0) }
    public static var followsMyLocation: FMFRelationshipType { FMFRelationshipType(rawValue: 1 << 0) }
    public static var sharesLocationWithMe: FMFRelationshipType { FMFRelationshipType(rawValue: 1 << 1) }
    public static var willFollowMyLocation: FMFRelationshipType { FMFRelationshipType(rawValue: 1 << 2) }
    public static var willShareLocationWithMe: FMFRelationshipType { FMFRelationshipType(rawValue: 1 << 3) }
}

public enum FMFPendingUpdateReason: Equatable, Hashable, Sendable {
    case startSharing
    case respondToInvite(accepted: Bool)
}

public enum FMFLocationAlertTarget: Equatable, Hashable, Sendable {
    case alertMe
    case alertFriends
}

public enum FMFLocationAlertAddressType: Equatable, Hashable, Sendable {
    case unknown
    case custom
    case droppedPin
    case addressbook
    case friendLocation
    case currentLocation
    case labelledLocation
}

public enum FMFLocationAlertTriggerType: String, Equatable, Hashable, Sendable {
    case arriving = "arriving"
    case leaving = "leaving"
    case scheduled = "scheduled"
}

public enum FMFLocationAlertAcceptanceStatus: Equatable, Hashable, Sendable {
    case pending
    case accepted
    case hidden
}

extension FMSystemInfo {
    public static func isKoreaSKU() -> Bool {
        false
    }
}
