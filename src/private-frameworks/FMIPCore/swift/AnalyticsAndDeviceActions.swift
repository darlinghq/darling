// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import FMIPCoreShims

public enum FMIPAnalyticsProductType: Equatable, Hashable {
    case person
    case device
    case airTag
    case accessory
    case unknown

    public init(device: FMIPDevice) {
        if device.isAppleAudioAccessory || device.isConsideredAccessory {
            self = .accessory
        } else {
            self = .device
        }
    }

    public init(item: FMIPItem) {
        if item.productType.isAirTag {
            self = .airTag
        } else if item.productType.isAccessory {
            self = .accessory
        } else {
            self = .unknown
        }
    }

    public init(unknownItem: FMIPUnknownItem) {
        if unknownItem.productType.isAirTag {
            self = .airTag
        } else if unknownItem.productType.isAccessory || unknownItem.isAppleAudioAccessory {
            self = .accessory
        } else {
            self = .unknown
        }
    }
}

public struct FMIPAnalytics {
    public static func sendItemEvent(item: FMIPItem) {
        _ = item
    }

    public static func sendDeviceEvent(device: FMIPDevice, primaryPartIdentifier: String?) {
        _ = (device, primaryPartIdentifier)
    }
}

public struct FMIPActionEvent {
    public let type: FMIPAnalyticsActionType
    public let ownerContext: FMIPAnalyticsOwnerContext
    public let productType: FMIPAnalyticsProductType

    public init(
        type: FMIPAnalyticsActionType,
        ownerContext: FMIPAnalyticsOwnerContext,
        productType: FMIPAnalyticsProductType
    ) {
        self.type = type
        self.ownerContext = ownerContext
        self.productType = productType
    }
}

public struct FMIPSeparationEvent {
    public let itemOrDeviceCount: Int
    public var addSafeLocationTapped: Bool
    public var addToAllTapped: Bool
    public let homeRemoved: Bool

    public init(
        itemOrDeviceCount: Int,
        addSafeLocationTapped: Bool,
        addToAllTapped: Bool,
        homeRemoved: Bool
    ) {
        self.itemOrDeviceCount = itemOrDeviceCount
        self.addSafeLocationTapped = addSafeLocationTapped
        self.addToAllTapped = addToAllTapped
        self.homeRemoved = homeRemoved
    }
}

public struct FMIPMapInteractionEvent {
    public let mapPOITapped: Bool?
    public let mapPOIOpenInMaps: Bool?

    public init(mapPOITapped: Bool?, mapPOIOpenInMaps: Bool?) {
        self.mapPOITapped = mapPOITapped
        self.mapPOIOpenInMaps = mapPOIOpenInMaps
    }
}

public struct FMIPPeopleFindingEvent {
    public let hasToken: Bool
    public let findButtonAvailable: Bool
    public let availabilityLatency: Double
    public let withinNearbyRange: Bool
    public let startedDiscovering: Bool

    public init(
        hasToken: Bool,
        findButtonAvailable: Bool,
        availabilityLatency: Double,
        withinNearbyRange: Bool,
        startedDiscovering: Bool
    ) {
        self.hasToken = hasToken
        self.findButtonAvailable = findButtonAvailable
        self.availabilityLatency = availabilityLatency
        self.withinNearbyRange = withinNearbyRange
        self.startedDiscovering = startedDiscovering
    }
}

public struct FMIPAirPodsPlaySoundEvent {
    public let soundEventType: FMIPAirPodsPlaySoundType
    public let includedCase: Bool
    public let includedLeftBud: Bool
    public let includedRightBud: Bool
    public var onlinePlaySoundAttempted: Bool
    public var onlinePlaySoundSuccess: Bool?
    public var onlinePlaySoundError: Error?
    public var offlinePlaySoundAttempted: Bool
    public var offlinePlaySoundSuccess: Bool?
    public var offlinePlaySoundError: Error?
    public var userShownPlayingState: Bool
    public let userShownFinishedPlayingState: Bool

    public init(
        soundEventType: FMIPAirPodsPlaySoundType,
        includedCase: Bool,
        includedLeftBud: Bool,
        includedRightBud: Bool,
        onlinePlaySoundAttempted: Bool,
        onlinePlaySoundSuccess: Bool?,
        onlinePlaySoundError: Error?,
        offlinePlaySoundAttempted: Bool,
        offlinePlaySoundSuccess: Bool?,
        offlinePlaySoundError: Error?,
        userShownPlayingState: Bool,
        userShownFinishedPlayingState: Bool
    ) {
        self.soundEventType = soundEventType
        self.includedCase = includedCase
        self.includedLeftBud = includedLeftBud
        self.includedRightBud = includedRightBud
        self.onlinePlaySoundAttempted = onlinePlaySoundAttempted
        self.onlinePlaySoundSuccess = onlinePlaySoundSuccess
        self.onlinePlaySoundError = onlinePlaySoundError
        self.offlinePlaySoundAttempted = offlinePlaySoundAttempted
        self.offlinePlaySoundSuccess = offlinePlaySoundSuccess
        self.offlinePlaySoundError = offlinePlaySoundError
        self.userShownPlayingState = userShownPlayingState
        self.userShownFinishedPlayingState = userShownFinishedPlayingState
    }
}

public struct FMIPUTAlertEvent {
    public let sheetType: FMIPUTAlertSheetType
    public var completionAction: FMIPUTAlertCompletionType
    public var disableItemTapped: Bool
    public let didCloseSheet: Bool
    public var playSoundCount: Int
    public let tracksCount: Int
    public let tracksElapsedTime: Double
    public let precisionFindingSessionCount: Int
    public let proximityFindingSessionCount: Int
    public var productType: FMIPUTAlertProductType
    public var observationType: FMIPUTAlertObservationType
    public var isPosh: Bool

    public init(
        sheetType: FMIPUTAlertSheetType,
        completionAction: FMIPUTAlertCompletionType,
        disableItemTapped: Bool,
        didCloseSheet: Bool,
        playSoundCount: Int,
        tracksCount: Int,
        tracksElapsedTime: Double,
        precisionFindingSessionCount: Int,
        proximityFindingSessionCount: Int,
        productType: FMIPUTAlertProductType,
        observationType: FMIPUTAlertObservationType,
        isPosh: Bool
    ) {
        self.sheetType = sheetType
        self.completionAction = completionAction
        self.disableItemTapped = disableItemTapped
        self.didCloseSheet = didCloseSheet
        self.playSoundCount = playSoundCount
        self.tracksCount = tracksCount
        self.tracksElapsedTime = tracksElapsedTime
        self.precisionFindingSessionCount = precisionFindingSessionCount
        self.proximityFindingSessionCount = proximityFindingSessionCount
        self.productType = productType
        self.observationType = observationType
        self.isPosh = isPosh
    }
}

public struct FMIPNotificationAuthLaunchEvent {
    public let findMyNotificationAuthStatus: UNAuthorizationStatus
    public let utAlertAuthStatus: UNAuthorizationStatus

    public init(findMyNotificationAuthStatus: UNAuthorizationStatus, utAlertAuthStatus: UNAuthorizationStatus) {
        self.findMyNotificationAuthStatus = findMyNotificationAuthStatus
        self.utAlertAuthStatus = utAlertAuthStatus
    }
}

public struct FMIPNotificationAuthPromptEvent {
    public let authEventResponse: FMIPAuthEventResponse

    public init(authEventResponse: FMIPAuthEventResponse) {
        self.authEventResponse = authEventResponse
    }
}

open class FMIPDeviceAction: CustomStringConvertible {
    public let device: FMIPDevice
    private var _authenticationContext: AnyObject?
    open var trustedDeviceConfirmation: ((Bool, Bool, @escaping (Bool) -> Void) -> Void)?

    public init(device: FMIPDevice) {
        self.device = device
    }

    open var authenticationContext: AKAppleIDAuthenticationContext? {
        get {
            guard let raw = _authenticationContext else { return nil }
            return unsafeBitCast(raw, to: AKAppleIDAuthenticationContext.self)
        }
        set {
            _authenticationContext = newValue
        }
    }

    open var description: String {
        "\(type(of: self))(device: \(device.identifier))"
    }
}

open class FMIPLockAction: FMIPDeviceAction {
    public let message: String?
    public let passcode: String?

    public init(device: FMIPDevice, message: String?, passcode: String?) {
        self.message = message
        self.passcode = passcode
        super.init(device: device)
    }
}

open class FMIPEraseAction: FMIPDeviceAction {
    public let message: String?
    public let phoneNumber: String?
    public let passcode: String?

    public init(device: FMIPDevice, message: String?, phoneNumber: String?, passcode: String?) {
        self.message = message
        self.phoneNumber = phoneNumber
        self.passcode = passcode
        super.init(device: device)
    }
}

open class FMIPCancelEraseAction: FMIPDeviceAction {
    public override init(device: FMIPDevice) {
        super.init(device: device)
    }
}

open class FMIPLostModeAction: FMIPDeviceAction {
    public let message: String?
    public let phoneNumber: String?
    public let email: String?
    public let passcode: String?
    public let trackingEnabled: Bool
    public let emailUpdatesEnabled: Bool

    public init(
        device: FMIPDevice,
        message: String?,
        phoneNumber: String?,
        email: String?,
        passcode: String?,
        trackingEnabled: Bool,
        emailUpdatesEnabled: Bool
    ) {
        self.message = message
        self.phoneNumber = phoneNumber
        self.email = email
        self.passcode = passcode
        self.trackingEnabled = trackingEnabled
        self.emailUpdatesEnabled = emailUpdatesEnabled
        super.init(device: device)
    }
}

open class FMIPNotifyAction: FMIPDeviceAction {
    public let type: FMIPNotifyActionType
    public let enabled: Bool

    public init(device: FMIPDevice, type: FMIPNotifyActionType, enabled: Bool) {
        self.type = type
        self.enabled = enabled
        super.init(device: device)
    }
}

open class FMIPPlaySoundDeviceAction: FMIPDeviceAction {
    public let channels: [FMIPPlaySoundChannels]
    public let safetyWarningConfirmed: Bool
    public let soundQueueingConfirmed: Bool
    public let soundMethod: FMIPPlaySoundMethod
    public let issueDate: Date

    public init(
        device: FMIPDevice,
        channels: [FMIPPlaySoundChannels],
        safetyWarningConfirmed: Bool,
        soundQueueingConfirmed: Bool,
        soundMethod: FMIPPlaySoundMethod
    ) {
        self.channels = channels
        self.safetyWarningConfirmed = safetyWarningConfirmed
        self.soundQueueingConfirmed = soundQueueingConfirmed
        self.soundMethod = soundMethod
        self.issueDate = Date()
        super.init(device: device)
    }
}

open class FMIPRemoveDeviceAction: FMIPDeviceAction {
    public override init(device: FMIPDevice) {
        super.init(device: device)
    }
}

open class FMIPRepairDeviceAction: FMIPDeviceAction {
    public override init(device: FMIPDevice) {
        super.init(device: device)
    }
}

open class FMIPShowContactDetailsAction: FMIPDeviceAction {
    public let phoneNumber: String
    public let enabled: Bool

    public init(device: FMIPDevice, phoneNumber: String, enabled: Bool) {
        self.phoneNumber = phoneNumber
        self.enabled = enabled
        super.init(device: device)
    }
}
