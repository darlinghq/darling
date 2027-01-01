// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import FMIPCoreShims

open class FMIPItemAction: CustomDebugStringConvertible {
    public let item: FMIPItem

    public init(item: FMIPItem) {
        self.item = item
    }

    public final var debugDescription: String {
        "\(type(of: self))(item: \(item.identifier))"
    }
}

open class FMIPLostModeItemAction: FMIPItemAction {
    public let message: String?
    public let phoneNumber: String?
    public let email: String?
    public let trackingEnabled: Bool
    public let emailUpdatesEnabled: Bool

    public init(
        item: FMIPItem,
        message: String?,
        phoneNumber: String?,
        email: String?,
        trackingEnabled: Bool,
        emailUpdatesEnabled: Bool
    ) {
        self.message = message
        self.phoneNumber = phoneNumber
        self.email = email
        self.trackingEnabled = trackingEnabled
        self.emailUpdatesEnabled = emailUpdatesEnabled
        super.init(item: item)
    }
}

open class FMIPNotifyItemAction: FMIPItemAction {
    public let type: FMIPNotifyItemActionType
    public let state: Bool

    public init(item: FMIPItem, type: FMIPNotifyItemActionType, state: Bool) {
        self.type = type
        self.state = state
        super.init(item: item)
    }
}

open class FMIPPlaySoundItemAction: FMIPItemAction {
    public let context: SPPlaySoundContext?

    public init(item: FMIPItem, context: SPPlaySoundContext?) {
        self.context = context
        super.init(item: item)
    }
}

open class FMIPRemoveItemAction: FMIPItemAction {
    public let forced: Bool

    public init(item: FMIPItem, forced: Bool) {
        self.forced = forced
        super.init(item: item)
    }
}

open class FMIPFirmwareUpdateAction: FMIPItemAction {
    public let updateInitiated: Bool

    public init(item: FMIPItem, updateInitiated: Bool) {
        self.updateInitiated = updateInitiated
        super.init(item: item)
    }
}

open class FMIPItemGroupAction: CustomStringConvertible {
    public let itemGroup: FMIPItemGroup

    public init(itemGroup: FMIPItemGroup) {
        self.itemGroup = itemGroup
    }

    open var description: String {
        "\(type(of: self))(items: \(itemGroup.items.count))"
    }
}

open class FMIPRemoveItemGroupAction: FMIPItemGroupAction {
    public let forced: Bool

    public init(itemGroup: FMIPItemGroup, forced: Bool) {
        self.forced = forced
        super.init(itemGroup: itemGroup)
    }
}

open class FMIPUTItemAction: CustomDebugStringConvertible {
    public let unknownItem: FMIPUnknownItem

    public init(unknownItem: FMIPUnknownItem) {
        self.unknownItem = unknownItem
    }

    public final var debugDescription: String {
        "\(type(of: self))(unknownItem: \(unknownItem.identifier.uuidString))"
    }
}

open class FMIPIgnoreItemAction: FMIPUTItemAction {
    public let until: SPIgnoreTrackingUntil

    public init(unknownItem: FMIPUnknownItem, until: SPIgnoreTrackingUntil) {
        self.until = until
        super.init(unknownItem: unknownItem)
    }
}

open class FMIPPlayUTSoundAction: FMIPUTItemAction {
    public let context: SPPlaySoundContext

    public init(unknownItem: FMIPUnknownItem, context: SPPlaySoundContext) {
        self.context = context
        super.init(unknownItem: unknownItem)
    }
}

open class FMIPFetchEncryptedPayloadAction: FMIPUTItemAction {
    public override init(unknownItem: FMIPUnknownItem) {
        super.init(unknownItem: unknownItem)
    }
}

open class FMIPPrewarmAction: CustomDebugStringConvertible {
    public init() {}

    public final var debugDescription: String {
        "\(type(of: self))"
    }
}

open class FMIPPrewarmConnectAction: FMIPPrewarmAction {
    public let identifier: String

    public init(identifier: String) {
        self.identifier = identifier
        super.init()
    }
}

open class FMIPSafeLocationAction {
    public init() {}
}

open class FMIPEditSafeLocationItemAction: FMIPSafeLocationAction {
    public let safeLocation: FMIPSafeLocation

    public init(safeLocation: FMIPSafeLocation) {
        self.safeLocation = safeLocation
        super.init()
    }
}

open class FMIPAddMultipleSafeLocationsItemAction: FMIPSafeLocationAction {
    public let beaconUUIDs: [String]
    public let location: FMIPSafeLocation
    public let originalIdentifier: String?

    public init(beaconUUIDs: [String], location: FMIPSafeLocation, originalIdentifier: String?) {
        self.beaconUUIDs = beaconUUIDs
        self.location = location
        self.originalIdentifier = originalIdentifier
        super.init()
    }
}

open class FMIPAssignMultipleSafeLocationsItemAction: FMIPSafeLocationAction {
    public let beaconUUIDs: [String]
    public let location: FMIPSafeLocation

    public init(beaconUUIDs: [String], location: FMIPSafeLocation) {
        self.beaconUUIDs = beaconUUIDs
        self.location = location
        super.init()
    }
}

open class FMIPRemoveMultipleSafeLocationItemsAction: FMIPSafeLocationAction {
    public let beaconUUIDs: [String]
    public let location: FMIPSafeLocation

    public init(beaconUUIDs: [String], location: FMIPSafeLocation) {
        self.beaconUUIDs = beaconUUIDs
        self.location = location
        super.init()
    }
}

open class FMIPAddSafeLocationToAllSupportedBeaconsAction: FMIPSafeLocationAction {
    public let safeLocation: FMIPSafeLocation

    public init(safeLocation: FMIPSafeLocation) {
        self.safeLocation = safeLocation
        super.init()
    }
}

open class FMIPAssignSafeLocationToAllSupportedBeaconsAction: FMIPSafeLocationAction {
    public let location: FMIPSafeLocation

    public init(location: FMIPSafeLocation) {
        self.location = location
        super.init()
    }
}

open class FMIPItemSharingAction: CustomStringConvertible {
    public let shareIdentifier: UUID

    public init(shareIdentifier: UUID) {
        self.shareIdentifier = shareIdentifier
    }

    open var description: String {
        "\(type(of: self))(shareIdentifier: \(shareIdentifier.uuidString))"
    }
}

open class FMIPAcceptShareAction: FMIPItemSharingAction {
    public override init(shareIdentifier: UUID) {
        super.init(shareIdentifier: shareIdentifier)
    }
}

open class FMIPDeclineShareAction: FMIPItemSharingAction {
    public override init(shareIdentifier: UUID) {
        super.init(shareIdentifier: shareIdentifier)
    }
}

open class FMIPWithdrawShareAction: FMIPItemSharingAction {
    public override init(shareIdentifier: UUID) {
        super.init(shareIdentifier: shareIdentifier)
    }
}

open class FMIPShareItemAction: CustomStringConvertible {
    public let item: FMIPItem
    public let handles: [String]

    public init(item: FMIPItem, handles: [String]) {
        self.item = item
        self.handles = handles
    }

    open var description: String {
        "FMIPShareItemAction(item: \(item.identifier), handles: \(handles.count))"
    }
}

open class FMIPStopSharingAction: CustomStringConvertible {
    public let beaconIdentifier: UUID
    public let force: Bool
    public let isDelegated: Bool

    public init(beaconIdentifier: UUID, force: Bool, isDelegated: Bool) {
        self.beaconIdentifier = beaconIdentifier
        self.force = force
        self.isDelegated = isDelegated
    }

    public init(beaconIdentifier: UUID, force: Bool) {
        self.beaconIdentifier = beaconIdentifier
        self.force = force
        self.isDelegated = false
    }

    open var description: String {
        "FMIPStopSharingAction(beaconIdentifier: \(beaconIdentifier.uuidString), force: \(force), isDelegated: \(isDelegated))"
    }
}

open class FMIPRequestShareAction: CustomStringConvertible {
    public let beaconIdentifier: UUID

    public init(beaconIdentifier: UUID) {
        self.beaconIdentifier = beaconIdentifier
    }

    open var description: String {
        "FMIPRequestShareAction(beaconIdentifier: \(beaconIdentifier.uuidString))"
    }
}

open class FMIPStopDelegatedURLShareAction: CustomStringConvertible {
    public let beaconIdentifier: UUID

    public init(beaconIdentifier: UUID) {
        self.beaconIdentifier = beaconIdentifier
    }

    open var description: String {
        "FMIPStopDelegatedURLShareAction(beaconIdentifier: \(beaconIdentifier.uuidString))"
    }
}

open class FMIPCreateDelegatedURLShareAction: CustomStringConvertible {
    public let beaconIdentifier: UUID

    public init(beaconIdentifier: UUID) {
        self.beaconIdentifier = beaconIdentifier
    }

    open var description: String {
        "FMIPCreateDelegatedURLShareAction(beaconIdentifier: \(beaconIdentifier.uuidString))"
    }
}
