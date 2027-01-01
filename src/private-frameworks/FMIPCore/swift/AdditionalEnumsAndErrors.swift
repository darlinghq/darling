// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

public struct FMIPDeviceRepairState: RawRepresentable, Equatable, Hashable {
    public let rawValue: String

    public init(rawValue: String) {
        self.rawValue = rawValue
    }

    public static let none = FMIPDeviceRepairState(rawValue: "none")
    public static let authorized = FMIPDeviceRepairState(rawValue: "authorized")
    public static let inRepair = FMIPDeviceRepairState(rawValue: "inRepair")
    public static let completed = FMIPDeviceRepairState(rawValue: "completed")
}

public struct FMIPDeviceRepairStatus: Equatable, Hashable {
    public let repairState: FMIPDeviceRepairState?

    public init(repairState: FMIPDeviceRepairState? = nil) {
        self.repairState = repairState
    }
}

public enum FMIPDeviceConnectedStateType: Equatable, Hashable {
    case unknown
    case connected
    case attached
    case detectedNearby

    public static func == (lhs: FMIPDeviceConnectedStateType, rhs: FMIPDeviceConnectedStateType) -> Bool {
        switch (lhs, rhs) {
        case (.unknown, .unknown),
             (.connected, .connected),
             (.attached, .attached),
             (.detectedNearby, .detectedNearby):
            return true
        default:
            return false
        }
    }
}

public enum FMIPPartType: Comparable, Equatable, Hashable {
    case standalone
    case leftBud
    case rightBud
    case `case`
    case generic

    private var sortOrder: Int {
        switch self {
        case .standalone: return 0
        case .leftBud: return 1
        case .rightBud: return 2
        case .case: return 3
        case .generic: return 4
        }
    }

    public static func < (lhs: FMIPPartType, rhs: FMIPPartType) -> Bool {
        lhs.sortOrder < rhs.sortOrder
    }

    public static func isEqualSortOrder(lhs: FMIPPartType, rhs: FMIPPartType) -> Bool {
        lhs.sortOrder == rhs.sortOrder
    }
}

public enum FMIPPlaySoundChannels: Equatable, Hashable, CustomStringConvertible {
    case standalone
    case left
    case right
    case `case`
    case mute

    public var description: String {
        switch self {
        case .standalone: return "standalone"
        case .left: return "left"
        case .right: return "right"
        case .case: return "case"
        case .mute: return "mute"
        }
    }
}

public enum FMIPPlaySoundMethod: Equatable, Hashable, CustomStringConvertible {
    case ble
    case classic

    public static func == (lhs: FMIPPlaySoundMethod, rhs: FMIPPlaySoundMethod) -> Bool {
        switch (lhs, rhs) {
        case (.ble, .ble), (.classic, .classic):
            return true
        default:
            return false
        }
    }

    public var description: String {
        switch self {
        case .ble: return "ble"
        case .classic: return "classic"
        }
    }
}

public enum FMIPItemPairingState: Equatable, Hashable, CustomStringConvertible {
    case unpaired
    case paired(identifier: UUID)

    public var description: String {
        switch self {
        case .unpaired:
            return "unpaired"
        case .paired(let identifier):
            return "paired(\(identifier.uuidString))"
        }
    }
}

public enum FMIPSafeLocationType: Int, Equatable, Hashable {
    case unknown = 0
    case home = 1
    case custom = 2
}

public enum FMIPSafeLocationApprovalState: Equatable, Hashable {
    case unknown
    case pending
    case accepted
    case rejected
}

public enum FMIPSeparationMonitoringState: Equatable, Hashable {
    case unsupported
    case disabled
    case enabled

    public var allowsSeparationMonitoringConfiguration: Bool {
        self == .enabled
    }

    public var allowsSeparationMonitoringUI: Bool {
        self == .enabled || self == .disabled
    }
}

public enum FMIPUnknownItemAlertState: Equatable, Hashable {
    case unknown
    case discovered
    case triggered
    case ignored
    case cleared
}

public enum FMIPUnknownItemObservationType: Equatable, Hashable {
    case standard
    case beepOnMove
}

public enum FMIPNotifyActionType: Equatable, Hashable {
    case whenFound
    case whenDetached
    case whenSeparated
}

public enum FMIPNotifyItemActionType: Equatable, Hashable {
    case whenFound
    case whenSeparated
}

public enum FMIPDeviceImageSize: Equatable, Hashable {
    case list
    case infobox
}

public enum FMIPDeviceImageVariant: Equatable, Hashable {
    case online
    case offline
}

public enum FMIPItemImageSize: Equatable, Hashable {
    case list
    case infobox
}

public enum FMIPAuthEventResponse: Equatable, Hashable {
    case granted
    case denied
    case notNow
}

public enum FMIPLocationType: Equatable, Hashable {
    case unknown
    case live
    case crowdsourced
    case separationLocation
}

public enum FMIPAccessoryError: Error {
    case unknown(error: Error?)

    public var localizedAlertTitle: String {
        "Accessory Error"
    }

    public var localizedDescription: String {
        switch self {
        case .unknown(let underlying):
            return underlying?.localizedDescription ?? "An unknown accessory error occurred."
        }
    }
}

public enum FMIPItemActionControllerError: Error, Equatable {
    case unknown
    case tagInUseRemoveFailed

    public static func == (lhs: FMIPItemActionControllerError, rhs: FMIPItemActionControllerError) -> Bool {
        switch (lhs, rhs) {
        case (.unknown, .unknown), (.tagInUseRemoveFailed, .tagInUseRemoveFailed):
            return true
        default:
            return false
        }
    }
}

public enum FMIPUTAlertState: String, Equatable, Hashable {
    case unknown = "unknown"
    case active = "active"
    case inactive = "inactive"
}

public enum FMIPUTAlertSheetType: Equatable, Hashable {
    case user
}

public enum FMIPUTAlertCompletionType: Equatable, Hashable {
    case closedSheet
    case ignoreUntilEOD
    case ignoreForever
}

public enum FMIPUTAlertProductType: Equatable, Hashable {
    case airTag
    case airPods
    case accessory
}

public enum FMIPUTAlertObservationType: Equatable, Hashable {
    case standard
    case beepOnMove
}

public enum FMIPAirPodsPlaySoundType: Equatable, Hashable {
    case owner
}

public enum FMIPAnalyticsActionType: Equatable, Hashable {
    case directions
    case playSound
    case enableLostMode
    case enableNotifyWhenFound
}

public enum FMIPAnalyticsOwnerContext: Equatable, Hashable {
    case none
    case owner
    case shared
    case ut
}
