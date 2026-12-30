// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreLocation
import FindMyLocate
import Foundation

open class FMFBaseAction {
    open var debugDescription: String {
        String(describing: type(of: self))
    }

    public init() {}
}

open class FMFNotNowAction: FMFBaseAction {
    public let friend: FMFFriend

    public init(friend: FMFFriend) {
        self.friend = friend
        super.init()
    }
}

open class FMFGetURLInfoAction: FMFBaseAction {
    public let url: URL

    public init(url: URL) {
        self.url = url
        super.init()
    }
}

open class FMFMuteFencesAction: FMFBaseAction {
    public let friendId: String?
    public let endDate: Date?

    public init(friendId: String?, endDate: Date?) {
        self.friendId = friendId
        self.endDate = endDate
        super.init()
    }
}

open class FMFAskToFollowAction: FMFBaseAction {
    public let friend: FMFFriend

    public init(friend: FMFFriend) {
        self.friend = friend
        super.init()
    }
}

open class FMFSetFavoriteAction: FMFBaseAction {
    public let friend: FMFFriend
    public let order: Int?

    public init(friend: FMFFriend, order: Int?) {
        self.friend = friend
        self.order = order
        super.init()
    }
}

open class FMFStopSharingAction: FMFBaseAction {
    public let friend: FMFFriend

    public init(friend: FMFFriend) {
        self.friend = friend
        super.init()
    }
}

open class FMFUpdatePrefsAction: FMFBaseAction {
    public let prefs: FMFPreferences

    public init(prefs: FMFPreferences) {
        self.prefs = prefs
        super.init()
    }
}

open class FMFRemoveFriendAction: FMFBaseAction {
    public let friend: FMFFriend

    public init(friend: FMFFriend) {
        self.friend = friend
        super.init()
    }
}

open class FMFRemoveLabelsAction: FMFBaseAction {
    public let labels: [String]

    public init?(labels: [String]) {
        guard !labels.isEmpty else { return nil }
        self.labels = labels
        super.init()
    }
}

open class FMFShareLocationAction: FMFBaseAction {
    public let handles: [String]
    public let friendId: String?
    public let duration: FriendshipExpiration

    public init(handles: [String], friendId: String?, duration: FriendshipExpiration) {
        self.handles = handles
        self.friendId = friendId
        self.duration = duration
        super.init()
    }
}

open class FMFAddUpdateLabelAction: FMFBaseAction {
    public let locationToLabel: FMFLocation
    public let label: String?

    public init(locationToLabel: FMFLocation, label: String?) {
        self.locationToLabel = locationToLabel
        self.label = label
        super.init()
    }
}

open class FMFUpdateMeDeviceAction: FMFBaseAction {
    public let meDevice: FMFDevice

    public init(meDevice: FMFDevice) {
        self.meDevice = meDevice
        super.init()
    }
}

open class FMFRespondToInviteAction: FMFBaseAction {
    public let friendId: String
    public let accepted: Bool

    public init(friendId: String, accepted: Bool) {
        self.friendId = friendId
        self.accepted = accepted
        super.init()
    }
}

open class FMFAddLocationAlertAction: FMFBaseAction {
    public let locationAlert: FMFLocationAlert
    public let addressType: FMFLocationAlertAddressType

    public init(
        friendId: String?,
        followerIds: [String]?,
        emails: [String]?,
        phoneNumbers: [String]?,
        location: FMFLocation,
        address: String?,
        label: String?,
        addressType: FMFLocationAlertAddressType,
        radius: Double,
        locationAlertTarget: FMFLocationAlertTarget,
        triggerType: FMFLocationAlertTriggerType,
        repeating: Bool,
        schedule: FMFSchedule?,
        ckRecordName: String?,
        ckRecordZoneOwnerName: String?,
        acceptanceStatus: FMFLocationAlertAcceptanceStatus?
    ) throws {
        guard radius.isFinite && radius >= 0 else {
            throw NSError(domain: "FMFCore", code: 1, userInfo: [NSLocalizedDescriptionKey: "Invalid alert radius"])
        }
        let parsedLabel = label.flatMap { FMFLabel(value: $0, labelSaveType: .custom, labelSourceType: nil) }
        self.locationAlert = FMFLocationAlert(
            identifier: UUID().uuidString,
            friendId: friendId,
            followerIds: followerIds,
            emails: emails,
            phoneNumbers: phoneNumbers,
            location: location,
            address: address,
            label: parsedLabel,
            displayLabel: parsedLabel?.value,
            radius: radius,
            locationAlertTarget: locationAlertTarget,
            triggerType: triggerType,
            isOn: true,
            repeating: repeating,
            schedule: schedule,
            setByMe: true,
            setOnMe: locationAlertTarget == .alertFriends,
            updateTimestamp: Date(),
            acceptanceStatus: acceptanceStatus,
            muteEndDate: nil,
            ckRecordName: ckRecordName,
            ckRecordZoneOwnerName: ckRecordZoneOwnerName
        )
        self.addressType = addressType
        super.init()
    }
}

open class FMFShowHideLocationAction: FMFBaseAction {
    public let hideLocation: Bool

    public init(hideLocation: Bool) {
        self.hideLocation = hideLocation
        super.init()
    }
}

open class FMFRemoveLocationAlertAction: FMFBaseAction {
    public let locationAlert: FMFLocationAlert

    public init(locationAlert: FMFLocationAlert) {
        self.locationAlert = locationAlert
        super.init()
    }
}

open class FMFUpdateLocationAlertAction: FMFBaseAction {
    public let locationAlert: FMFLocationAlert

    public init(
        locationAlert: FMFLocationAlert,
        location: CLLocation?,
        radius: Double?,
        address: FMFAddress?,
        label: String?,
        triggerType: FMFLocationAlertTriggerType?,
        isOn: Bool?,
        repeating: Bool?,
        phoneNumbers: [String]?,
        emails: [String]?,
        schedule: FMFSchedule?,
        ckRecordName: String?,
        ckRecordZoneOwnerName: String?,
        acceptanceStatus: FMFLocationAlertAcceptanceStatus?
    ) {
        self.locationAlert = FMFLocationAlert(
            locationAlert: locationAlert,
            location: location,
            radius: radius,
            address: address,
            label: label,
            triggerType: triggerType,
            isOn: isOn,
            repeating: repeating,
            schedule: schedule,
            phoneNumbers: phoneNumbers,
            emails: emails,
            ckRecordName: ckRecordName,
            ckRecordZoneOwnerName: ckRecordZoneOwnerName,
            acceptanceStatus: acceptanceStatus,
            muteEndDate: locationAlert.muteEndDate
        )
        super.init()
    }
}
