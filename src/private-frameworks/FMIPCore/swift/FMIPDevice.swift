// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import CoreLocation

public struct FMIPDevice: Equatable, CustomDebugStringConvertible {
    public enum BrassStatus: String, Equatable, Hashable {
        case unknown = "unknown"
        case enabled = "true"
        case disabled = "false"
    }

    public let identifier: String
    public let ownerIdentifier: String
    public let name: String
    public let category: String
    public let rawModel: String
    public let modelDisplayName: String
    public let color: String?
    public let baIdentifier: String?
    public let beaconType: FMIPBeaconType
    public let status: FMIPDeviceStatus
    public let state: FMIPDeviceState
    public let features: FMIPFeatures
    public let brassStatus: BrassStatus
    public let isOwned: Bool
    public let isLocating: Bool
    public let isLocalFindable: Bool
    public let isAppleAudioAccessory: Bool
    public let isConsideredAccessory: Bool
    public let pairingIncomplete: Bool
    public let deviceIsPendingRemoval: Bool
    public let removePairingLockLocally: Bool
    public let skipPasswordOnRemove: Bool
    public let warnLockOnUnattachedRemove: Bool
    public let shouldDisplaySeparatedLocation: Bool
    public let batteryLevel: Double
    public let batteryStatus: FMIPBatteryStatus
    public let passcodeLength: Int
    public let maxMessageLength: Int
    public let deviceConnectedState: FMIPDeviceConnectedStateType
    public let deviceConnectedWithBeacon: String?
    public let location: FMIPLocation?
    public let crowdSourcedLocation: FMIPLocation?
    public let historicalLocations: [FMIPHistoricalLocation]?
    public let address: FMIPAddress?
    public let safeLocations: [FMIPSafeLocation]
    public let audioChannels: [FMIPAudioChannel]
    public let itemGroup: FMIPItemGroup?
    public let lostMetadata: FMIPDeviceLostModeMetadata?
    public let lockMetadata: FMIPLockMetadata?
    public let eraseMetadata: FMIPEraseMetadata?
    public let soundMetadata: FMIPPlaySoundMetadata?
    public let repairStatus: FMIPDeviceRepairStatus?
    public let lostTimestamp: Date?
    public let lockedTimestamp: Date?
    public let wipedTimestamp: Date?
    public let pendingRemoveUntilTimestamp: Date?

    public init(
        identifier: String,
        ownerIdentifier: String = FMIPDefaultOwnerIdentifier,
        name: String = "",
        category: String = "",
        rawModel: String = "",
        modelDisplayName: String = "",
        color: String? = nil,
        baIdentifier: String? = nil,
        beaconType: FMIPBeaconType = .unknown,
        status: FMIPDeviceStatus = .offline,
        state: FMIPDeviceState = [],
        features: FMIPFeatures = [],
        brassStatus: BrassStatus = .unknown,
        isOwned: Bool = true,
        isLocating: Bool = false,
        isLocalFindable: Bool = false,
        isAppleAudioAccessory: Bool = false,
        isConsideredAccessory: Bool = false,
        pairingIncomplete: Bool = false,
        deviceIsPendingRemoval: Bool = false,
        removePairingLockLocally: Bool = false,
        skipPasswordOnRemove: Bool = false,
        warnLockOnUnattachedRemove: Bool = false,
        shouldDisplaySeparatedLocation: Bool = false,
        batteryLevel: Double = 0.0,
        batteryStatus: FMIPBatteryStatus = .unknown,
        passcodeLength: Int = 6,
        maxMessageLength: Int = 100,
        deviceConnectedState: FMIPDeviceConnectedStateType = .unknown,
        deviceConnectedWithBeacon: String? = nil,
        location: FMIPLocation? = nil,
        crowdSourcedLocation: FMIPLocation? = nil,
        historicalLocations: [FMIPHistoricalLocation]? = nil,
        address: FMIPAddress? = nil,
        safeLocations: [FMIPSafeLocation] = [],
        audioChannels: [FMIPAudioChannel] = [],
        itemGroup: FMIPItemGroup? = nil,
        lostMetadata: FMIPDeviceLostModeMetadata? = nil,
        lockMetadata: FMIPLockMetadata? = nil,
        eraseMetadata: FMIPEraseMetadata? = nil,
        soundMetadata: FMIPPlaySoundMetadata? = nil,
        repairStatus: FMIPDeviceRepairStatus? = nil,
        lostTimestamp: Date? = nil,
        lockedTimestamp: Date? = nil,
        wipedTimestamp: Date? = nil,
        pendingRemoveUntilTimestamp: Date? = nil
    ) {
        self.identifier = identifier
        self.ownerIdentifier = ownerIdentifier
        self.name = name
        self.category = category
        self.rawModel = rawModel
        self.modelDisplayName = modelDisplayName
        self.color = color
        self.baIdentifier = baIdentifier
        self.beaconType = beaconType
        self.status = status
        self.state = state
        self.features = features
        self.brassStatus = brassStatus
        self.isOwned = isOwned
        self.isLocating = isLocating
        self.isLocalFindable = isLocalFindable
        self.isAppleAudioAccessory = isAppleAudioAccessory
        self.isConsideredAccessory = isConsideredAccessory
        self.pairingIncomplete = pairingIncomplete
        self.deviceIsPendingRemoval = deviceIsPendingRemoval
        self.removePairingLockLocally = removePairingLockLocally
        self.skipPasswordOnRemove = skipPasswordOnRemove
        self.warnLockOnUnattachedRemove = warnLockOnUnattachedRemove
        self.shouldDisplaySeparatedLocation = shouldDisplaySeparatedLocation
        self.batteryLevel = batteryLevel
        self.batteryStatus = batteryStatus
        self.passcodeLength = passcodeLength
        self.maxMessageLength = maxMessageLength
        self.deviceConnectedState = deviceConnectedState
        self.deviceConnectedWithBeacon = deviceConnectedWithBeacon
        self.location = location
        self.crowdSourcedLocation = crowdSourcedLocation
        self.historicalLocations = historicalLocations
        self.address = address
        self.safeLocations = safeLocations
        self.audioChannels = audioChannels
        self.itemGroup = itemGroup
        self.lostMetadata = lostMetadata
        self.lockMetadata = lockMetadata
        self.eraseMetadata = eraseMetadata
        self.soundMetadata = soundMetadata
        self.repairStatus = repairStatus
        self.lostTimestamp = lostTimestamp
        self.lockedTimestamp = lockedTimestamp
        self.wipedTimestamp = wipedTimestamp
        self.pendingRemoveUntilTimestamp = pendingRemoveUntilTimestamp
    }

    public var bestLocation: FMIPLocation? {
        if FMIPShowCrowdSourcedLocationOnly {
            return crowdSourcedLocation
        }
        return location ?? crowdSourcedLocation
    }

    public var hasLocation: Bool {
        bestLocation != nil
    }

    public var isBrassStatusTrue: Bool {
        brassStatus == .enabled
    }

    public var isLostModeActive: Bool {
        state.contains(.isLostModeEnabled)
    }

    public func canEnableNotifyWhenFound() -> Bool {
        features.contains(.isNotifyWhenFoundSupported) && !state.contains(.isNotifyWhenFoundEnabled)
    }

    public var debugDescription: String {
        "FMIPDevice(identifier: \(identifier), name: \(name), status: \(status))"
    }

    public static func == (lhs: FMIPDevice, rhs: FMIPDevice) -> Bool {
        lhs.identifier == rhs.identifier &&
        lhs.ownerIdentifier == rhs.ownerIdentifier &&
        lhs.name == rhs.name &&
        lhs.category == rhs.category &&
        lhs.rawModel == rhs.rawModel &&
        lhs.modelDisplayName == rhs.modelDisplayName &&
        lhs.color == rhs.color &&
        lhs.baIdentifier == rhs.baIdentifier &&
        lhs.beaconType == rhs.beaconType &&
        lhs.status == rhs.status &&
        lhs.state == rhs.state &&
        lhs.features == rhs.features &&
        lhs.brassStatus == rhs.brassStatus &&
        lhs.isOwned == rhs.isOwned &&
        lhs.isLocating == rhs.isLocating &&
        lhs.isLocalFindable == rhs.isLocalFindable &&
        lhs.isAppleAudioAccessory == rhs.isAppleAudioAccessory &&
        lhs.isConsideredAccessory == rhs.isConsideredAccessory &&
        lhs.pairingIncomplete == rhs.pairingIncomplete &&
        lhs.deviceIsPendingRemoval == rhs.deviceIsPendingRemoval &&
        lhs.removePairingLockLocally == rhs.removePairingLockLocally &&
        lhs.skipPasswordOnRemove == rhs.skipPasswordOnRemove &&
        lhs.warnLockOnUnattachedRemove == rhs.warnLockOnUnattachedRemove &&
        lhs.shouldDisplaySeparatedLocation == rhs.shouldDisplaySeparatedLocation &&
        lhs.batteryLevel == rhs.batteryLevel &&
        lhs.batteryStatus == rhs.batteryStatus &&
        lhs.passcodeLength == rhs.passcodeLength &&
        lhs.maxMessageLength == rhs.maxMessageLength &&
        lhs.deviceConnectedState == rhs.deviceConnectedState &&
        lhs.deviceConnectedWithBeacon == rhs.deviceConnectedWithBeacon &&
        lhs.location == rhs.location &&
        lhs.crowdSourcedLocation == rhs.crowdSourcedLocation &&
        lhs.historicalLocations == rhs.historicalLocations &&
        lhs.address == rhs.address &&
        lhs.safeLocations == rhs.safeLocations &&
        lhs.audioChannels == rhs.audioChannels &&
        lhs.itemGroup == rhs.itemGroup &&
        lhs.lostMetadata == rhs.lostMetadata &&
        lhs.lockMetadata == rhs.lockMetadata &&
        lhs.eraseMetadata == rhs.eraseMetadata &&
        lhs.soundMetadata == rhs.soundMetadata &&
        lhs.repairStatus == rhs.repairStatus &&
        lhs.lostTimestamp == rhs.lostTimestamp &&
        lhs.lockedTimestamp == rhs.lockedTimestamp &&
        lhs.wipedTimestamp == rhs.wipedTimestamp &&
        lhs.pendingRemoveUntilTimestamp == rhs.pendingRemoveUntilTimestamp
    }
}
