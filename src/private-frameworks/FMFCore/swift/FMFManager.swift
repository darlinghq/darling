// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

open class FMFManagerConfiguration {
    public static var `default`: FMFManagerConfiguration {
        FMFManagerConfiguration()
    }

    public init() {}
}

public protocol FMFManagerDelegate: AnyObject {
    func fmfManager(_ manager: FMFManager, didReceive devices: [FMFDevice], fromServer: Bool)
    func fmfManager(_ manager: FMFManager, didReceive friends: [FMFFriend], fromServer: Bool)
    func fmfManager(_ manager: FMFManager, didReceive urlInfo: FMFActionURLInfo?, for url: URL)
    func fmfManager(_ manager: FMFManager, didReceive myLocation: FMFLocation?)
    func fmfManager(_ manager: FMFManager, didReceive preferences: FMFPreferences)
    func fmfManager(_ manager: FMFManager, didReceive alert: FMFAlert)
    func fmfManager(_ manager: FMFManager, didReceive myInfo: FMFMyInfo)
    func fmfManager(_ manager: FMFManager, didReceive locations: [FMFLocation])
    func fmfManager(_ manager: FMFManager, didReceive locationAlerts: [FMFLocationAlert])
    func fmfManager(_ manager: FMFManager, didReceive labelledLocations: [FMFLabelledLocation])
    func fmfManager(_ manager: FMFManager, meDeviceChanged deviceId: String?)
    func fmfManager(_ manager: FMFManager, initializationDidFail error: Error?)
    func fmfManager(_ manager: FMFManager, friendsToShallowLocate friends: [FMFFriend]) -> [FMFFriend]
    func fmfManager(_ manager: FMFManager, legacyFallbackFriendIdentifiers identifiers: [String], didFallback: Bool)
    func fmfManager(_ manager: FMFManager, friendsOperationsRestrictionChanged restricted: Bool)
    func fmfManagerDidInitialize(_ manager: FMFManager)
    func fmfManagerDidCompleteFirstFetch(_ manager: FMFManager)
}

extension FMFManagerDelegate {
    public func fmfManager(_ manager: FMFManager, didReceive labelledLocations: [FMFLabelledLocation]) {
        _ = (manager, labelledLocations)
    }

    public func fmfManager(_ manager: FMFManager, friendsToShallowLocate friends: [FMFFriend]) -> [FMFFriend] {
        _ = manager
        return friends
    }

    public func fmfManager(_ manager: FMFManager, legacyFallbackFriendIdentifiers identifiers: [String], didFallback: Bool) {
        _ = (manager, identifiers, didFallback)
    }

    public func fmfManagerDidCompleteFirstFetch(_ manager: FMFManager) {
        _ = manager
    }
}

open class FMFManager {
    public let configuration: FMFManagerConfiguration
    public let tabInfo: InitialTabInfo
    open weak var delegate: (any FMFManagerDelegate)?
    open var isInitialized: Bool = false
    open var myLocation: FMFLocation?
    open var myUnshiftedLocation: FMFLocation?
    open var preferences: FMFPreferences? = FMFPreferences()
    open var config: FMFConfig? = FMFConfig()
    open var myInfo: FMFMyInfo?
    open var devices: [FMFDevice]? = []
    open var friends: [FMFFriend] = []
    open var selectedFriend: FMFFriend?
    open var pendingDeleteFriends: [FMFFriend] = []
    open var pendingUpdateFriends: [FMFFriend] = []
    open var locationAlerts: [FMFLocationAlert]? = []
    open var labelledLocations: [FMFLabelledLocation]? = []
    open var labels: [FMFLabel]? = []
    open var friendsOperationsRestricted: Bool = false
    open var contactsController: FMFContactsDataController = FMFContactsDataController(isSnapshotMode: false)
    private var liveLocationFriendIDs: Set<String> = []
    private var isRefreshing: Bool = false
    private var lastActiveTimestamp: Date?

    public init(configuration: FMFManagerConfiguration, tabInfo: InitialTabInfo) {
        self.configuration = configuration
        self.tabInfo = tabInfo
    }

    open func initialize() {
        guard !isInitialized else { return }
        isInitialized = true
        delegate?.fmfManagerDidInitialize(self)
        delegate?.fmfManagerDidCompleteFirstFetch(self)
    }

    open func startRefreshing() {
        isRefreshing = true
    }

    open func stopRefreshing() {
        isRefreshing = false
    }

    open func startLiveLocation(for friend: FMFFriend, clientApp: String?) {
        _ = clientApp
        liveLocationFriendIDs.insert(friend.identifier)
    }

    open func stopLiveLocation(for friend: FMFFriend) {
        liveLocationFriendIDs.remove(friend.identifier)
    }

    open func unshiftedLocation(for friend: FMFFriend) -> FMFLocation? {
        friends.first(where: { $0.identifier == friend.identifier })?.location ?? friend.location
    }

    open func updateLastActiveTimestamp() {
        lastActiveTimestamp = Date()
    }

    open func perform(
        action: FMFBaseAction,
        completion: @escaping (FMFActionStatus, Error?) -> Void
    ) {
        switch action {
        case let updatePrefs as FMFUpdatePrefsAction:
            preferences = updatePrefs.prefs
            delegate?.fmfManager(self, didReceive: updatePrefs.prefs)
            completion(.success, nil)
        case let showHide as FMFShowHideLocationAction:
            let cur = preferences ?? FMFPreferences()
            let updated = FMFPreferences(
                hideLocation: showHide.hideLocation,
                primaryEmail: cur.primaryEmail,
                allowFriendRequests: cur.allowFriendRequests
            )
            preferences = updated
            delegate?.fmfManager(self, didReceive: updated)
            completion(.success, nil)
        case let addAlert as FMFAddLocationAlertAction:
            var alerts = locationAlerts ?? []
            alerts.append(addAlert.locationAlert)
            locationAlerts = alerts
            delegate?.fmfManager(self, didReceive: alerts)
            completion(.success, nil)
        case let removeAlert as FMFRemoveLocationAlertAction:
            var alerts = locationAlerts ?? []
            if let targetID = removeAlert.locationAlert.identifier {
                alerts.removeAll { $0.identifier == targetID }
            } else {
                alerts.removeAll { $0 == removeAlert.locationAlert }
            }
            locationAlerts = alerts
            delegate?.fmfManager(self, didReceive: alerts)
            completion(.success, nil)
        case let updateAlert as FMFUpdateLocationAlertAction:
            var alerts = locationAlerts ?? []
            if let targetID = updateAlert.locationAlert.identifier,
               let idx = alerts.firstIndex(where: { $0.identifier == targetID }) {
                alerts[idx] = updateAlert.locationAlert
            } else {
                alerts.append(updateAlert.locationAlert)
            }
            locationAlerts = alerts
            delegate?.fmfManager(self, didReceive: alerts)
            completion(.success, nil)
        case let updateMe as FMFUpdateMeDeviceAction:
            let cur = myInfo ?? FMFMyInfo(deviceId: updateMe.meDevice.identifier, meDeviceId: nil, emails: [])
            let updated = FMFMyInfo(deviceId: cur.deviceId, meDeviceId: updateMe.meDevice.identifier, emails: cur.emails)
            myInfo = updated
            delegate?.fmfManager(self, meDeviceChanged: updateMe.meDevice.identifier)
            delegate?.fmfManager(self, didReceive: updated)
            completion(.success, nil)
        case let setFav as FMFSetFavoriteAction:
            if let idx = friends.firstIndex(where: { $0.identifier == setFav.friend.identifier }) {
                let f = friends[idx]
                friends[idx] = FMFFriend(
                    identifier: f.identifier, name: f.name, properName: f.properName, shortName: f.shortName,
                    contact: f.contact, contactHandles: f.contactHandles, location: f.location,
                    relationshipType: f.relationshipType, shareExpires: f.shareExpires,
                    favoriteOrder: setFav.order ?? 0, optedNotToShare: f.optedNotToShare,
                    fallbackToLegacy: f.fallbackToLegacy, isWaitingForShallowLocation: f.isWaitingForShallowLocation,
                    supportsShallowOrLiveLocations: f.supportsShallowOrLiveLocations,
                    pendingUpdateReason: f.pendingUpdateReason,
                    locationAlertsOnMe: f.locationAlertsOnMe, locationAlertsOnFriend: f.locationAlertsOnFriend
                )
            }
            delegate?.fmfManager(self, didReceive: friends, fromServer: false)
            completion(.success, nil)
        case let addLabel as FMFAddUpdateLabelAction:
            if let labelStr = addLabel.label, let lbl = FMFLabel(value: labelStr, labelSaveType: .custom, labelSourceType: .premises) {
                var curLabels = labels ?? []
                curLabels.removeAll { $0.value == lbl.value }
                curLabels.append(lbl)
                labels = curLabels
                var curLL = labelledLocations ?? []
                curLL.append(FMFLabelledLocation(label: lbl, userId: nil, latitude: nil, longitude: nil))
                labelledLocations = curLL
                delegate?.fmfManager(self, didReceive: curLL)
            }
            completion(.success, nil)
        case let remLabels as FMFRemoveLabelsAction:
            let removeSet = Set(remLabels.labels)
            if var curLabels = labels {
                curLabels.removeAll { removeSet.contains($0.value) }
                labels = curLabels
            }
            if var curLL = labelledLocations {
                curLL.removeAll { entry in entry.label.map { removeSet.contains($0.value) } ?? false }
                labelledLocations = curLL
                delegate?.fmfManager(self, didReceive: curLL)
            }
            completion(.success, nil)
        case let removeFriend as FMFRemoveFriendAction:
            friends.removeAll { $0.identifier == removeFriend.friend.identifier }
            delegate?.fmfManager(self, didReceive: friends, fromServer: false)
            completion(.success, nil)
        case let getURL as FMFGetURLInfoAction:
            delegate?.fmfManager(self, didReceive: nil, for: getURL.url)
            completion(.success, nil)
        default:
            completion(.success, nil)
        }
    }
}
