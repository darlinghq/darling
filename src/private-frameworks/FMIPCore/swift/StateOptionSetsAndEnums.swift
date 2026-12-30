// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

public struct FMIPFeatures: OptionSet, Hashable {
    public let rawValue: UInt64

    public init(rawValue: UInt64) {
        self.rawValue = rawValue
    }

    public static let isPlaySoundEnabled = FMIPFeatures(rawValue: 1 << 0)
    public static let isStopSoundSupported = FMIPFeatures(rawValue: 1 << 1)
    public static let isMultiChannelSoundEnabled = FMIPFeatures(rawValue: 1 << 2)
    public static let isLostModeEnabled = FMIPFeatures(rawValue: 1 << 3)
    public static let isLostModeWithLocationServiceEnabled = FMIPFeatures(rawValue: 1 << 4)
    public static let isLockAndMessageEnabled = FMIPFeatures(rawValue: 1 << 5)
    public static let isWipeEnabled = FMIPFeatures(rawValue: 1 << 6)
    public static let isWipeAndMessageEnabled = FMIPFeatures(rawValue: 1 << 7)
    public static let isPinRequiredForWipe = FMIPFeatures(rawValue: 1 << 8)
    public static let isEraseAfterLockSupported = FMIPFeatures(rawValue: 1 << 9)
    public static let locateAfterEraseSupported = FMIPFeatures(rawValue: 1 << 10)
    public static let isRemoveEnabled = FMIPFeatures(rawValue: 1 << 11)
    public static let isRemoveUIv2Supported = FMIPFeatures(rawValue: 1 << 12)
    public static let isPendingRemoveCapable = FMIPFeatures(rawValue: 1 << 13)
    public static let isKeypadEnabled = FMIPFeatures(rawValue: 1 << 14)
    public static let isBluetoothRequired = FMIPFeatures(rawValue: 1 << 15)
    public static let isBTFindingSupported = FMIPFeatures(rawValue: 1 << 16)
    public static let isLeashingSupported = FMIPFeatures(rawValue: 1 << 17)
    public static let canBeLeashedByHost = FMIPFeatures(rawValue: 1 << 18)
    public static let isNotifyWhenFoundSupported = FMIPFeatures(rawValue: 1 << 19)
    public static let isNotifyWhenDetachedSupported = FMIPFeatures(rawValue: 1 << 20)
    public static let isShowContactDetailsSupported = FMIPFeatures(rawValue: 1 << 21)
    public static let isRepairSupported = FMIPFeatures(rawValue: 1 << 22)
    public static let isRepairOrTradeInSupported = FMIPFeatures(rawValue: 1 << 23)
}

public struct FMIPDeviceState: OptionSet, Hashable {
    public let rawValue: UInt64

    public init(rawValue: UInt64) {
        self.rawValue = rawValue
    }

    public static let isThisDevice = FMIPDeviceState(rawValue: 1 << 0)
    public static let isMacOS = FMIPDeviceState(rawValue: 1 << 1)
    public static let isLocating = FMIPDeviceState(rawValue: 1 << 2)
    public static let isCrowdsourcedLocating = FMIPDeviceState(rawValue: 1 << 3)
    public static let isLocationCapable = FMIPDeviceState(rawValue: 1 << 4)
    public static let isLocationEnabled = FMIPDeviceState(rawValue: 1 << 5)
    public static let isLostModeEnabled = FMIPDeviceState(rawValue: 1 << 6)
    public static let isActivationLocked = FMIPDeviceState(rawValue: 1 << 7)
    public static let isLowPowerModeEnabled = FMIPDeviceState(rawValue: 1 << 8)
    public static let isDeviceWithYou = FMIPDeviceState(rawValue: 1 << 9)
    public static let isFamilySharedDevice = FMIPDeviceState(rawValue: 1 << 10)
    public static let isInRepairMode = FMIPDeviceState(rawValue: 1 << 11)
    public static let isDeviceInPendingRemove = FMIPDeviceState(rawValue: 1 << 12)
    public static let isNotifyWhenFoundEnabled = FMIPDeviceState(rawValue: 1 << 13)
    public static let isNotifyWhenDetachedEnabled = FMIPDeviceState(rawValue: 1 << 14)
    public static let isShowContactDetailsEnabled = FMIPDeviceState(rawValue: 1 << 15)
    public static let separationWarningActive = FMIPDeviceState(rawValue: 1 << 16)
    public static let separationWarningPaused = FMIPDeviceState(rawValue: 1 << 17)
}

public struct FMIPItemState: OptionSet, Hashable {
    public let rawValue: UInt64

    public init(rawValue: UInt64) {
        self.rawValue = rawValue
    }

    public static let normal = FMIPItemState([])
    public static let isLocating = FMIPItemState(rawValue: 1 << 0)
    public static let isBTConnected = FMIPItemState(rawValue: 1 << 1)
    public static let isInCase = FMIPItemState(rawValue: 1 << 2)
    public static let isOldShare = FMIPItemState(rawValue: 1 << 3)
    public static let markLostActive = FMIPItemState(rawValue: 1 << 4)
    public static let isNotifyWhenFoundActive = FMIPItemState(rawValue: 1 << 5)
    public static let separationWarningActive = FMIPItemState(rawValue: 1 << 6)
    public static let pairingLocked = FMIPItemState(rawValue: 1 << 7)
    public static let pairingIncomplete = FMIPItemState(rawValue: 1 << 8)
    public static let soundQueued = FMIPItemState(rawValue: 1 << 9)
    public static let soundPending = FMIPItemState(rawValue: 1 << 10)
    public static let soundPlaying = FMIPItemState(rawValue: 1 << 11)
    public static let soundError = FMIPItemState(rawValue: 1 << 12)
    public static let isFirmwareUpdatePending = FMIPItemState(rawValue: 1 << 13)
    public static let isFirmwareUpdating = FMIPItemState(rawValue: 1 << 14)
}

public struct FMItemCapabilities: OptionSet, Hashable {
    public let rawValue: UInt64

    public init(rawValue: UInt64) {
        self.rawValue = rawValue
    }

    public static let canPlaySound = FMItemCapabilities(rawValue: 1 << 0)
    public static let canEnableLostMode = FMItemCapabilities(rawValue: 1 << 1)
    public static let canEnableNotifyWhenFound = FMItemCapabilities(rawValue: 1 << 2)
    public static let canEnableLeashing = FMItemCapabilities(rawValue: 1 << 3)
    public static let canRemove = FMItemCapabilities(rawValue: 1 << 4)
    public static let canBTFinding = FMItemCapabilities(rawValue: 1 << 5)
    public static let canBLELookup = FMItemCapabilities(rawValue: 1 << 6)
    public static let canR1 = FMItemCapabilities(rawValue: 1 << 7)
    public static let canEnableSharing = FMItemCapabilities(rawValue: 1 << 8)
    public static let canDisableSharing = FMItemCapabilities(rawValue: 1 << 9)
    public static let canEnableDelegatedShares = FMItemCapabilities(rawValue: 1 << 10)
    public static let canInteractWithDelegatedShares = FMItemCapabilities(rawValue: 1 << 11)
}

public enum FMIPActionStatus: Equatable, Hashable, CustomStringConvertible {
    case unknown
    case pending
    case success
    case error
    case notify
    case queueingSound
    case eraseCancelled
    case inEarSafetyWarning
    case onHeadSafetyWarning
    case onNeckSafetyWarning
    case onTableTopSafetyWarning
    case carryingCaseClosedWarning
    case serverSafetyWarning
    case successPasscodeSet
    case successPasscodeSetV2
    case successPasscodeAlreadySet
    case successFailedToSetPasscode
    case succeedFailedToSetPasscodeV2

    public var isActionSuccessful: Bool {
        switch self {
        case .success,
             .successPasscodeSet,
             .successPasscodeSetV2,
             .successPasscodeAlreadySet,
             .successFailedToSetPasscode,
             .succeedFailedToSetPasscodeV2:
            return true
        default:
            return false
        }
    }

    public var description: String {
        switch self {
        case .unknown: return "unknown"
        case .pending: return "pending"
        case .success: return "success"
        case .error: return "error"
        case .notify: return "notify"
        case .queueingSound: return "queueingSound"
        case .eraseCancelled: return "eraseCancelled"
        case .inEarSafetyWarning: return "inEarSafetyWarning"
        case .onHeadSafetyWarning: return "onHeadSafetyWarning"
        case .onNeckSafetyWarning: return "onNeckSafetyWarning"
        case .onTableTopSafetyWarning: return "onTableTopSafetyWarning"
        case .carryingCaseClosedWarning: return "carryingCaseClosedWarning"
        case .serverSafetyWarning: return "serverSafetyWarning"
        case .successPasscodeSet: return "successPasscodeSet"
        case .successPasscodeSetV2: return "successPasscodeSetV2"
        case .successPasscodeAlreadySet: return "successPasscodeAlreadySet"
        case .successFailedToSetPasscode: return "successFailedToSetPasscode"
        case .succeedFailedToSetPasscodeV2: return "succeedFailedToSetPasscodeV2"
        }
    }
}

public enum FMIPItemActionStatus: Equatable, Hashable, CustomStringConvertible {
    case unknown
    case pending
    case success
    case failed

    public var isActionSuccessful: Bool {
        self == .success
    }

    public var description: String {
        switch self {
        case .unknown: return "unknown"
        case .pending: return "pending"
        case .success: return "success"
        case .failed: return "failed"
        }
    }
}

public enum FMIPURLAction: Equatable, Hashable {
    case selectDevice
    case selectItem
    case selectItemSerial
    case showAllItems
    case showActions
    case playSound
    case lostMode
    case notify
    case localnotifywhenfound
    case remove
    case setup
    case separation
    case safeLocation
    case lowBattery
    case addSharedItem
}

public enum FMIPAlertType: Equatable, Hashable {
    case initialization
    case networkIssue
    case recurrentNetworkIssue
}

public enum FMIPDeviceStatus: Equatable, Hashable {
    case online
    case offline
    case pending
}

public enum FMIPBatteryStatus: Equatable, Hashable {
    case unknown
    case charging
    case notCharging
    case full
    case low
}

public enum FMIPItemBatteryStatus: Equatable, Hashable {
    case unknown
    case fresh
    case highPower
    case earlyLife
    case lateLife
    case replace
    case dead
}

public enum FMIPBeaconType: Equatable, Hashable {
    case unknown
    case localFindable

    public static func == (lhs: FMIPBeaconType, rhs: FMIPBeaconType) -> Bool {
        switch (lhs, rhs) {
        case (.unknown, .unknown), (.localFindable, .localFindable):
            return true
        default:
            return false
        }
    }
}
