// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import CoreLocation
import FMIPCoreShims

public struct FMIPItem: Equatable, Hashable, CustomDebugStringConvertible {
    public let identifier: String
    public let name: String
    public let owner: String
    public let isOwner: Bool
    public let serialNumber: String
    public let systemVersion: String
    public let groupIdentifier: String?
    public let primaryItemPart: Bool
    public let role: FMIPItemRole
    public let productType: FMIPProductType
    public let partType: FMIPPartType
    public let partInfo: FMIPPartInfo?
    public let state: FMIPItemState
    public let capabilities: FMItemCapabilities
    public let batteryStatus: FMIPItemBatteryStatus
    public let location: FMIPLocation?
    public let address: FMIPAddress?
    public let safeLocations: [FMIPSafeLocation]
    public let lostMetadata: FMIPItemLostModeMetadata?
    public let isFirmwareUpdateMandatory: Bool

    public init(
        identifier: String,
        name: String = "",
        owner: String = FMIPDefaultBeaconOwnerIdentifier,
        isOwner: Bool = true,
        serialNumber: String = "",
        systemVersion: String = "",
        groupIdentifier: String? = nil,
        primaryItemPart: Bool = true,
        role: FMIPItemRole = FMIPItemRole(),
        productType: FMIPProductType = .unknown,
        partType: FMIPPartType = .standalone,
        partInfo: FMIPPartInfo? = nil,
        state: FMIPItemState = .normal,
        capabilities: FMItemCapabilities = [],
        batteryStatus: FMIPItemBatteryStatus = .unknown,
        location: FMIPLocation? = nil,
        address: FMIPAddress? = nil,
        safeLocations: [FMIPSafeLocation] = [],
        lostMetadata: FMIPItemLostModeMetadata? = nil,
        isFirmwareUpdateMandatory: Bool = false
    ) {
        self.identifier = identifier
        self.name = name
        self.owner = owner
        self.isOwner = isOwner
        self.serialNumber = serialNumber
        self.systemVersion = systemVersion
        self.groupIdentifier = groupIdentifier
        self.primaryItemPart = primaryItemPart
        self.role = role
        self.productType = productType
        self.partType = partType
        self.partInfo = partInfo
        self.state = state
        self.capabilities = capabilities
        self.batteryStatus = batteryStatus
        self.location = location
        self.address = address
        self.safeLocations = safeLocations
        self.lostMetadata = lostMetadata
        self.isFirmwareUpdateMandatory = isFirmwareUpdateMandatory
    }

    public func canEnableNotifyWhenFound() -> Bool {
        capabilities.contains(.canEnableNotifyWhenFound) && !state.contains(.isNotifyWhenFoundActive)
    }

    public var debugDescription: String {
        "FMIPItem(identifier: \(identifier), name: \(name), partType: \(partType))"
    }

    public static func == (lhs: FMIPItem, rhs: FMIPItem) -> Bool {
        lhs.identifier == rhs.identifier &&
        lhs.name == rhs.name &&
        lhs.owner == rhs.owner &&
        lhs.isOwner == rhs.isOwner &&
        lhs.serialNumber == rhs.serialNumber &&
        lhs.systemVersion == rhs.systemVersion &&
        lhs.groupIdentifier == rhs.groupIdentifier &&
        lhs.primaryItemPart == rhs.primaryItemPart &&
        lhs.role == rhs.role &&
        lhs.productType == rhs.productType &&
        lhs.partType == rhs.partType &&
        lhs.partInfo == rhs.partInfo &&
        lhs.state == rhs.state &&
        lhs.capabilities == rhs.capabilities &&
        lhs.batteryStatus == rhs.batteryStatus &&
        lhs.location == rhs.location &&
        lhs.address == rhs.address &&
        lhs.safeLocations == rhs.safeLocations &&
        lhs.lostMetadata == rhs.lostMetadata &&
        lhs.isFirmwareUpdateMandatory == rhs.isFirmwareUpdateMandatory
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(identifier)
        hasher.combine(name)
        hasher.combine(partType)
    }
}

public struct FMIPItemGroup: Equatable {
    public let items: [FMIPItem]
    public let groupedItems: Set<Set<FMIPItem>>
    public let capabilities: FMItemCapabilities
    public let state: FMIPItemState
    public let lostMetadata: FMIPItemLostModeMetadata?
    public let itemPairingStateMap: [String: FMIPItemPairingState]
    public let partsAtMultipleLocations: Bool

    public init(
        items: [FMIPItem] = [],
        groupedItems: Set<Set<FMIPItem>>? = nil,
        capabilities: FMItemCapabilities? = nil,
        state: FMIPItemState? = nil,
        lostMetadata: FMIPItemLostModeMetadata? = nil,
        itemPairingStateMap: [String: FMIPItemPairingState] = [:],
        partsAtMultipleLocations: Bool? = nil
    ) {
        self.items = items
        if let grouped = groupedItems {
            self.groupedItems = grouped
        } else if items.isEmpty {
            self.groupedItems = []
        } else {
            self.groupedItems = [Set(items)]
        }
        self.capabilities = capabilities ?? items.reduce(FMItemCapabilities()) { $0.union($1.capabilities) }
        self.state = state ?? items.reduce(FMIPItemState.normal) { $0.union($1.state) }
        self.lostMetadata = lostMetadata ?? items.compactMap { $0.lostMetadata }.first
        self.itemPairingStateMap = itemPairingStateMap
        if let multi = partsAtMultipleLocations {
            self.partsAtMultipleLocations = multi
        } else {
            self.partsAtMultipleLocations = self.groupedItems.count > 1
        }
    }

    public static func primaryPart(group: Set<FMIPItem>) -> FMIPItem? {
        let primaries = group.filter(\.primaryItemPart)
        let candidates = primaries.isEmpty ? Array(group) : Array(primaries)
        return candidates.sorted { lhs, rhs in
            if lhs.partType != rhs.partType {
                return lhs.partType < rhs.partType
            }
            return lhs.identifier < rhs.identifier
        }.first
    }
}

public struct FMIPUnknownItemProductMetadata: Equatable, Hashable {
    public let title: String?
    public let image: URL?
    public let disableURL: URL?
    public let heatzonePercentX: Double?
    public let heatzonePercentY: Double?
    public let moreDescriptionBulletPoints: [String]

    public init(
        title: String? = nil,
        image: URL? = nil,
        disableURL: URL? = nil,
        heatzonePercentX: Double? = nil,
        heatzonePercentY: Double? = nil,
        moreDescriptionBulletPoints: [String] = []
    ) {
        self.title = title
        self.image = image
        self.disableURL = disableURL
        self.heatzonePercentX = heatzonePercentX
        self.heatzonePercentY = heatzonePercentY
        self.moreDescriptionBulletPoints = moreDescriptionBulletPoints
    }
}

public struct FMIPUnknownItemUTMetadata: Equatable, Hashable {
    public let disableInfo: FMIPUnknownItemProductMetadata?
    public let learnMoreInfo: FMIPUnknownItemProductMetadata?

    public init(
        disableInfo: FMIPUnknownItemProductMetadata? = nil,
        learnMoreInfo: FMIPUnknownItemProductMetadata? = nil
    ) {
        self.disableInfo = disableInfo
        self.learnMoreInfo = learnMoreInfo
    }
}

public struct FMIPUnknownItem: Equatable, Hashable, CustomDebugStringConvertible {
    public let identifier: UUID
    public let name: String
    public let handle: String?
    public let productType: FMIPProductType
    public let state: FMIPItemState
    public let capabilities: FMItemCapabilities
    public let alertState: FMIPUnknownItemAlertState
    public let observationType: FMIPUnknownItemObservationType
    public let locations: [FMIPLocation]
    public let utMetadata: FMIPUnknownItemUTMetadata?
    public let isIgnored: Bool
    public let isFindMyNetwork: Bool
    public let isAppleAudioAccessory: Bool
    public let isPosh: Bool
    public let isRequestable: Bool
    private let _unknownBeacon: AnyObject?

    public init(
        identifier: UUID = UUID(),
        name: String = "",
        handle: String? = nil,
        productType: FMIPProductType = .unknown,
        state: FMIPItemState = .normal,
        capabilities: FMItemCapabilities = [],
        alertState: FMIPUnknownItemAlertState = .unknown,
        observationType: FMIPUnknownItemObservationType = .standard,
        locations: [FMIPLocation] = [],
        utMetadata: FMIPUnknownItemUTMetadata? = nil,
        isIgnored: Bool = false,
        isFindMyNetwork: Bool = true,
        isAppleAudioAccessory: Bool = false,
        isPosh: Bool = false,
        isRequestable: Bool = false,
        unknownBeacon: SPUnknownBeacon? = nil
    ) {
        self.identifier = identifier
        self.name = name
        self.handle = handle
        self.productType = productType
        self.state = state
        self.capabilities = capabilities
        self.alertState = alertState
        self.observationType = observationType
        self.locations = locations
        self.utMetadata = utMetadata
        self.isIgnored = isIgnored
        self.isFindMyNetwork = isFindMyNetwork
        self.isAppleAudioAccessory = isAppleAudioAccessory
        self.isPosh = isPosh
        self.isRequestable = isRequestable
        self._unknownBeacon = unknownBeacon
    }

    public var unknownBeacon: SPUnknownBeacon? {
        guard let raw = _unknownBeacon else { return nil }
        return unsafeBitCast(raw, to: SPUnknownBeacon.self)
    }

    public var debugDescription: String {
        "FMIPUnknownItem(identifier: \(identifier.uuidString), name: \(name), alertState: \(alertState))"
    }

    public static func == (lhs: FMIPUnknownItem, rhs: FMIPUnknownItem) -> Bool {
        lhs.identifier == rhs.identifier &&
        lhs.name == rhs.name &&
        lhs.handle == rhs.handle &&
        lhs.productType == rhs.productType &&
        lhs.state == rhs.state &&
        lhs.capabilities == rhs.capabilities &&
        lhs.alertState == rhs.alertState &&
        lhs.observationType == rhs.observationType &&
        lhs.locations == rhs.locations &&
        lhs.utMetadata == rhs.utMetadata &&
        lhs.isIgnored == rhs.isIgnored &&
        lhs.isFindMyNetwork == rhs.isFindMyNetwork &&
        lhs.isAppleAudioAccessory == rhs.isAppleAudioAccessory &&
        lhs.isPosh == rhs.isPosh &&
        lhs.isRequestable == rhs.isRequestable
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(identifier)
        hasher.combine(name)
    }
}
