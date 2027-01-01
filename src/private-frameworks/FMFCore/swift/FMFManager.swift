// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

private let logUnsupportedActionOnce: Void = {
    NSLog("FMFCore: Find My actions are not implemented; nothing is sent to a server")
}()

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

    // Find My actions are requests to Apple's servers, which Darling does not make. Every action is answered as a failure and
    // leaves the manager's state and delegate alone.
    open func perform(
        action: FMFBaseAction,
        completion: @escaping (FMFActionStatus, Error?) -> Void
    ) {
        _ = action
        _ = logUnsupportedActionOnce
        completion(.error, NSError(domain: NSCocoaErrorDomain, code: NSFeatureUnsupportedError, userInfo: nil))
    }
}
