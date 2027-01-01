// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreLocation
import FMFCoreShims
import Foundation

public struct FMFContact: Equatable, Hashable, Sendable {
    public let displayName: String
    public let storeUUID: String

    public init(displayName: String, storeUUID: String) {
        self.displayName = displayName
        self.storeUUID = storeUUID
    }
}

public struct FMFDevice: Equatable, Hashable, Sendable {
    public let identifier: String
    public let name: String
    public let autoMeCapable: Bool

    public init(identifier: String, name: String, autoMeCapable: Bool = false) {
        self.identifier = identifier
        self.name = name
        self.autoMeCapable = autoMeCapable
    }
}

public struct FMFMyInfo: Equatable, Sendable {
    public let deviceId: String
    public let meDeviceId: String?
    public let emails: [String]

    public var debugDescription: String {
        "FMFMyInfo(deviceId: \(deviceId), meDeviceId: \(meDeviceId ?? "nil"), emails: \(emails.count))"
    }

    public init(deviceId: String, meDeviceId: String?, emails: [String]) {
        self.deviceId = deviceId
        self.meDeviceId = meDeviceId
        self.emails = emails
    }
}

public struct FMFPreferences: Equatable, Sendable {
    public let hideLocation: Bool
    public let primaryEmail: String
    public let allowFriendRequests: Bool

    public var debugDescription: String {
        "FMFPreferences(hideLocation: \(hideLocation), allowFriendRequests: \(allowFriendRequests))"
    }

    public init(hideLocation: Bool = false, primaryEmail: String = "", allowFriendRequests: Bool = true) {
        self.hideLocation = hideLocation
        self.primaryEmail = primaryEmail
        self.allowFriendRequests = allowFriendRequests
    }

    public init(prefs: FMFPreferences, allowFriendRequests: Bool) {
        self.hideLocation = prefs.hideLocation
        self.primaryEmail = prefs.primaryEmail
        self.allowFriendRequests = allowFriendRequests
    }
}

public struct FMFActionURLInfo: Equatable {
    public let email: String?
    public let actionURL: URL?

    public init(email: String?, actionURL: URL?) {
        self.email = email
        self.actionURL = actionURL
    }
}

public struct FMFLocationAlert: Equatable {
    public let identifier: String?
    public let friendId: String?
    public let followerIds: [String]?
    public let emails: [String]?
    public let phoneNumbers: [String]?
    public let location: FMFLocation?
    public let address: String?
    public let label: FMFLabel?
    public let displayLabel: String?
    public let radius: Double
    public let locationAlertTarget: FMFLocationAlertTarget
    public let triggerType: FMFLocationAlertTriggerType
    public let isOn: Bool
    public let repeating: Bool
    public let schedule: FMFSchedule?
    public let setByMe: Bool
    public let setOnMe: Bool
    public let updateTimestamp: Date?
    public let acceptanceStatus: FMFLocationAlertAcceptanceStatus?
    public let muteEndDate: Date?
    public let ckRecordName: String?
    public let ckRecordZoneOwnerName: String?
    public let fence: FMFFence

    public var debugDescription: String {
        "FMFLocationAlert(id: \(identifier ?? "nil"), target: \(locationAlertTarget), trigger: \(triggerType.rawValue))"
    }

    public init(
        identifier: String? = nil,
        friendId: String? = nil,
        followerIds: [String]? = nil,
        emails: [String]? = nil,
        phoneNumbers: [String]? = nil,
        location: FMFLocation? = nil,
        address: String? = nil,
        label: FMFLabel? = nil,
        displayLabel: String? = nil,
        radius: Double = 100.0,
        locationAlertTarget: FMFLocationAlertTarget = .alertMe,
        triggerType: FMFLocationAlertTriggerType = .arriving,
        isOn: Bool = true,
        repeating: Bool = false,
        schedule: FMFSchedule? = nil,
        setByMe: Bool = true,
        setOnMe: Bool = false,
        updateTimestamp: Date? = nil,
        acceptanceStatus: FMFLocationAlertAcceptanceStatus? = nil,
        muteEndDate: Date? = nil,
        ckRecordName: String? = nil,
        ckRecordZoneOwnerName: String? = nil,
        fence: FMFFence = FMFFence()
    ) {
        self.identifier = identifier
        self.friendId = friendId
        self.followerIds = followerIds
        self.emails = emails
        self.phoneNumbers = phoneNumbers
        self.location = location
        self.address = address
        self.label = label
        self.displayLabel = displayLabel ?? label?.value
        self.radius = radius.isFinite ? max(0, radius) : 0
        self.locationAlertTarget = locationAlertTarget
        self.triggerType = triggerType
        self.isOn = isOn
        self.repeating = repeating
        self.schedule = schedule
        self.setByMe = setByMe
        self.setOnMe = setOnMe
        self.updateTimestamp = updateTimestamp
        self.acceptanceStatus = acceptanceStatus
        self.muteEndDate = muteEndDate
        self.ckRecordName = ckRecordName
        self.ckRecordZoneOwnerName = ckRecordZoneOwnerName
        self.fence = fence
    }

    public init(
        locationAlert: FMFLocationAlert,
        location: CLLocation?,
        radius: Double?,
        address: FMFAddress?,
        label: String?,
        triggerType: FMFLocationAlertTriggerType?,
        isOn: Bool?,
        repeating: Bool?,
        schedule: FMFSchedule?,
        phoneNumbers: [String]?,
        emails: [String]?,
        ckRecordName: String?,
        ckRecordZoneOwnerName: String?,
        acceptanceStatus: FMFLocationAlertAcceptanceStatus?,
        muteEndDate: Date?
    ) {
        let nonEmptyLabel = label.flatMap { $0.isEmpty ? nil : $0 }
        let updatedLabel = nonEmptyLabel.flatMap { FMFLabel(value: $0, labelSaveType: .custom, labelSourceType: nil) } ?? locationAlert.label
        let updatedLocation: FMFLocation?
        if let loc = location {
            updatedLocation = FMFLocation(from: loc, address: address ?? locationAlert.location?.address, label: updatedLabel, labels: nil)
        } else {
            updatedLocation = locationAlert.location
        }
        self.init(
            identifier: locationAlert.identifier,
            friendId: locationAlert.friendId,
            followerIds: locationAlert.followerIds,
            emails: emails ?? locationAlert.emails,
            phoneNumbers: phoneNumbers ?? locationAlert.phoneNumbers,
            location: updatedLocation,
            address: address?.displayAddress ?? locationAlert.address,
            label: updatedLabel,
            displayLabel: nonEmptyLabel ?? locationAlert.displayLabel,
            radius: radius ?? locationAlert.radius,
            locationAlertTarget: locationAlert.locationAlertTarget,
            triggerType: triggerType ?? locationAlert.triggerType,
            isOn: isOn ?? locationAlert.isOn,
            repeating: repeating ?? locationAlert.repeating,
            schedule: schedule ?? locationAlert.schedule,
            setByMe: locationAlert.setByMe,
            setOnMe: locationAlert.setOnMe,
            updateTimestamp: Date(),
            acceptanceStatus: acceptanceStatus ?? locationAlert.acceptanceStatus,
            muteEndDate: muteEndDate ?? locationAlert.muteEndDate,
            ckRecordName: ckRecordName ?? locationAlert.ckRecordName,
            ckRecordZoneOwnerName: ckRecordZoneOwnerName ?? locationAlert.ckRecordZoneOwnerName,
            fence: locationAlert.fence
        )
    }

    public static func == (lhs: FMFLocationAlert, rhs: FMFLocationAlert) -> Bool {
        lhs.identifier == rhs.identifier
            && lhs.friendId == rhs.friendId
            && lhs.followerIds == rhs.followerIds
            && lhs.emails == rhs.emails
            && lhs.phoneNumbers == rhs.phoneNumbers
            && lhs.location == rhs.location
            && lhs.radius == rhs.radius
            && lhs.address == rhs.address
            && lhs.label == rhs.label
            && lhs.displayLabel == rhs.displayLabel
            && lhs.locationAlertTarget == rhs.locationAlertTarget
            && lhs.triggerType == rhs.triggerType
            && lhs.isOn == rhs.isOn
            && lhs.repeating == rhs.repeating
            && lhs.schedule == rhs.schedule
            && lhs.setByMe == rhs.setByMe
            && lhs.setOnMe == rhs.setOnMe
            && lhs.acceptanceStatus == rhs.acceptanceStatus
            && lhs.muteEndDate == rhs.muteEndDate
            && lhs.ckRecordName == rhs.ckRecordName
            && lhs.ckRecordZoneOwnerName == rhs.ckRecordZoneOwnerName
    }
}

public struct FMFFriend: Equatable, Hashable {
    public let identifier: String
    public let name: String
    public let properName: String?
    public let shortName: String?
    public let contact: FMFContact?
    public let contactHandles: Set<String>
    public let location: FMFLocation?
    public let relationshipType: FMFRelationshipType
    public let shareExpires: Date?
    public let favoriteOrder: Int
    public let optedNotToShare: Bool?
    public let fallbackToLegacy: Bool
    public let isWaitingForShallowLocation: Bool
    public let supportsShallowOrLiveLocations: Bool?
    public let pendingUpdateReason: FMFPendingUpdateReason?
    public let locationAlertsOnMe: [FMFLocationAlert]?
    public let locationAlertsOnFriend: [FMFLocationAlert]?

    public var debugDescription: String {
        "FMFFriend(id: \(identifier), name: \(name))"
    }

    public init(
        identifier: String,
        name: String,
        properName: String? = nil,
        shortName: String? = nil,
        contact: FMFContact? = nil,
        contactHandles: Set<String> = [],
        location: FMFLocation? = nil,
        relationshipType: FMFRelationshipType = .none,
        shareExpires: Date? = nil,
        favoriteOrder: Int = 0,
        optedNotToShare: Bool? = nil,
        fallbackToLegacy: Bool = false,
        isWaitingForShallowLocation: Bool = false,
        supportsShallowOrLiveLocations: Bool? = nil,
        pendingUpdateReason: FMFPendingUpdateReason? = nil,
        locationAlertsOnMe: [FMFLocationAlert]? = nil,
        locationAlertsOnFriend: [FMFLocationAlert]? = nil
    ) {
        self.identifier = identifier
        self.name = name
        self.properName = properName
        self.shortName = shortName
        self.contact = contact
        self.contactHandles = contactHandles
        self.location = location
        self.relationshipType = relationshipType
        self.shareExpires = shareExpires
        self.favoriteOrder = favoriteOrder
        self.optedNotToShare = optedNotToShare
        self.fallbackToLegacy = fallbackToLegacy
        self.isWaitingForShallowLocation = isWaitingForShallowLocation
        self.supportsShallowOrLiveLocations = supportsShallowOrLiveLocations
        self.pendingUpdateReason = pendingUpdateReason
        self.locationAlertsOnMe = locationAlertsOnMe
        self.locationAlertsOnFriend = locationAlertsOnFriend
    }

    public static func == (lhs: FMFFriend, rhs: FMFFriend) -> Bool {
        lhs.identifier == rhs.identifier
            && lhs.name == rhs.name
            && lhs.properName == rhs.properName
            && lhs.shortName == rhs.shortName
            && lhs.contact == rhs.contact
            && lhs.contactHandles == rhs.contactHandles
            && lhs.location == rhs.location
            && lhs.relationshipType == rhs.relationshipType
            && lhs.shareExpires == rhs.shareExpires
            && lhs.favoriteOrder == rhs.favoriteOrder
            && lhs.optedNotToShare == rhs.optedNotToShare
            && lhs.fallbackToLegacy == rhs.fallbackToLegacy
            && lhs.isWaitingForShallowLocation == rhs.isWaitingForShallowLocation
            && lhs.supportsShallowOrLiveLocations == rhs.supportsShallowOrLiveLocations
            && lhs.pendingUpdateReason == rhs.pendingUpdateReason
            && lhs.locationAlertsOnMe == rhs.locationAlertsOnMe
            && lhs.locationAlertsOnFriend == rhs.locationAlertsOnFriend
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(identifier)
        hasher.combine(name)
        hasher.combine(relationshipType)
        hasher.combine(favoriteOrder)
    }
}

open class FMFAlert {
    public final let alertType: FMFAlertType?
    open var title: String?
    open var message: String?
    open var okButtonLabel: String?
    open var cancelButtonLabel: String?
    private let okButtonURL: URL?
    private let cancelButtonURL: URL?

    open var debugDescription: String {
        "FMFAlert(type: \(String(describing: alertType)), title: \(title ?? "nil"))"
    }

    public init(
        alertType: FMFAlertType? = nil,
        title: String? = nil,
        message: String? = nil,
        okButtonLabel: String? = nil,
        cancelButtonLabel: String? = nil,
        okButtonURL: URL? = nil,
        cancelButtonURL: URL? = nil
    ) {
        self.alertType = alertType
        self.title = title
        self.message = message
        self.okButtonLabel = okButtonLabel
        self.cancelButtonLabel = cancelButtonLabel
        self.okButtonURL = okButtonURL
        self.cancelButtonURL = cancelButtonURL
    }

    open func handleOkAction(urlHandler: (URL) -> Void) {
        if let url = okButtonURL {
            urlHandler(url)
        }
    }

    open func handleCancelAction(urlHandler: (URL) -> Void) {
        if let url = cancelButtonURL {
            urlHandler(url)
        }
    }
}
