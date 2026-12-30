// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import FMIPCoreShims

public final class FMIPManager: CustomDebugStringConvertible {
    public let configuration: FMIPManagerConfiguration
    internal let _ownerSession: AnyObject
    internal let lock = NSLock()

    internal weak var _delegate: FMIPManagerDelegate?
    internal var _selectedDevice: FMIPDevice?

    public var delegate: FMIPManagerDelegate? {
        get { lock.lock(); defer { lock.unlock() }; return _delegate }
        set { lock.lock(); _delegate = newValue; lock.unlock() }
    }

    public var selectedDevice: FMIPDevice? {
        get { lock.lock(); defer { lock.unlock() }; return _selectedDevice }
        set { lock.lock(); _selectedDevice = newValue; lock.unlock() }
    }

    internal var _isInitialized: Bool = false
    internal var _owner: FMIPPerson?
    internal var _familyMembers: [FMIPPerson] = []
    internal var _devices: [FMIPDevice] = []
    internal var _items: [FMIPItem] = []
    internal var _unknownItems: [FMIPUnknownItem] = []
    internal var _safeLocations: [FMIPSafeLocation] = []
    internal var _shares: Set<FMIPBeaconShare> = []
    internal var _rangingParameters: FMIPRangingParameters? = FMIPRangingParameters()
    internal var _separationMonitoringState: FMIPSeparationMonitoringState = .disabled
    internal var _isRefreshing: Bool = false
    internal var _offlineRefreshPaused: Bool = false
    internal var _lastLocationEnabled: Bool = false
    internal var _lastActiveTimestamp: Date?

    public init(configuration: FMIPManagerConfiguration, ownerSession: SPOwnerSession) {
        self.configuration = configuration
        self._ownerSession = ownerSession
    }

    public var isInitialized: Bool {
        lock.lock(); defer { lock.unlock() }
        return _isInitialized
    }

    public var owner: FMIPPerson? {
        lock.lock(); defer { lock.unlock() }
        return _owner
    }

    public var familyMembers: [FMIPPerson] {
        lock.lock(); defer { lock.unlock() }
        return _familyMembers
    }

    public var devices: [FMIPDevice] {
        lock.lock(); defer { lock.unlock() }
        return _devices
    }

    public var items: [FMIPItem] {
        lock.lock(); defer { lock.unlock() }
        return _items
    }

    public var unknownItems: [FMIPUnknownItem] {
        lock.lock(); defer { lock.unlock() }
        return _unknownItems
    }

    public var safeLocations: [FMIPSafeLocation] {
        lock.lock(); defer { lock.unlock() }
        return _safeLocations
    }

    public var rangingParameters: FMIPRangingParameters? {
        lock.lock(); defer { lock.unlock() }
        return _rangingParameters
    }

    public var separationMonitoringState: FMIPSeparationMonitoringState {
        lock.lock(); defer { lock.unlock() }
        return _separationMonitoringState
    }

    public var debugDescription: String {
        lock.lock()
        let summary = "FMIPManager(initialized: \(_isInitialized), devices: \(_devices.count), items: \(_items.count), unknownItems: \(_unknownItems.count), safeLocations: \(_safeLocations.count))"
        lock.unlock()
        return summary
    }

    public func initialize() {
        lock.lock()
        let alreadyInitialized = _isInitialized
        _isInitialized = true
        let currentDelegate = _delegate
        lock.unlock()
        if !alreadyInitialized {
            currentDelegate?.fmipManagerDidLoadCache(self)
            currentDelegate?.fmipManagerDidInitialize(self)
        }
    }

    public func startRefreshing() {
        let start = Date()
        lock.lock()
        _isRefreshing = true
        let currentDelegate = _delegate
        lock.unlock()
        currentDelegate?.fmipManagerDidRefresh(self, startDate: start, endDate: Date(), tapContext: [])
    }

    public func forceStartRefreshing() {
        startRefreshing()
    }

    public func stopRefreshing() {
        lock.lock()
        _isRefreshing = false
        lock.unlock()
    }

    public func isCompanion(completion: @escaping (Bool) -> Void) {
        completion(false)
    }

    public func refreshBeacons(completion: (() -> Void)?) {
        completion?()
    }

    public func refreshSafeLocations(completion: (() -> Void)?) {
        completion?()
    }

    public func refreshUnknownBeacons(completion: (() -> Void)?) {
        completion?()
    }

    public func refreshShares(completion: @escaping (Set<FMIPBeaconShare>) -> Void) {
        lock.lock()
        let current = _shares
        lock.unlock()
        completion(current)
    }

    public func updateLastLocationStatus(enabled: Bool) {
        lock.lock()
        _lastLocationEnabled = enabled
        lock.unlock()
    }

    public func updateLastActiveTimestamp() {
        lock.lock()
        _lastActiveTimestamp = Date()
        lock.unlock()
    }

    public func pauseThrottleOfflineLocationRefreshing(pause: Bool) {
        lock.lock()
        _offlineRefreshPaused = pause
        lock.unlock()
    }

    public func handle(url: URL, completion: @escaping (FMIPURLInfo?, Error?) -> Void) {
        let components = URLComponents(url: url, resolvingAgainstBaseURL: true)
        let host = components?.host.flatMap { $0.isEmpty ? nil : $0.lowercased() }
        let queryItems = components?.queryItems ?? []
        func query(_ name: String) -> String? {
            guard let value = queryItems.first(where: { $0.name == name })?.value, !value.isEmpty else {
                return nil
            }
            return value
        }

        let actionName = (query("action") ?? host ?? "").lowercased()
        let action: FMIPURLAction?
        switch actionName {
        case "selectdevice", "device": action = .selectDevice
        case "selectitem", "item": action = .selectItem
        case "selectitemserial": action = .selectItemSerial
        case "showallitems", "items": action = .showAllItems
        case "showactions": action = .showActions
        case "playsound": action = .playSound
        case "lostmode": action = .lostMode
        case "notify": action = .notify
        case "localnotifywhenfound": action = .localnotifywhenfound
        case "remove": action = .remove
        case "setup": action = .setup
        case "separation": action = .separation
        case "safelocation": action = .safeLocation
        case "lowbattery": action = .lowBattery
        case "addshareditem": action = .addSharedItem
        default: action = nil
        }

        let sharingUUID = query("sharingUUID").flatMap(UUID.init(uuidString:))
        let manufacturer = query("manufacturer")
        let info = FMIPURLInfo(
            originalURL: url,
            action: action,
            identifier: query("id") ?? query("identifier"),
            partIdentifier: query("partId") ?? query("partIdentifier"),
            sharingUUID: sharingUUID,
            manufacturer: manufacturer,
            isPartnerURL: manufacturer != nil
        )
        completion(info, nil)
    }

    public func enqueue(actionEvent: FMIPActionEvent) { _ = actionEvent }
    public func enqueue(separationEvent: FMIPSeparationEvent) { _ = separationEvent }
    public func enqueue(mapInteractionEvent: FMIPMapInteractionEvent) { _ = mapInteractionEvent }
    public func enqueue(airpodsPlaySoundEvent: FMIPAirPodsPlaySoundEvent) { _ = airpodsPlaySoundEvent }
    public func enqueue(notificationLaunchEvent: FMIPNotificationAuthLaunchEvent) { _ = notificationLaunchEvent }
    public func enqueue(notificationPromptEvent: FMIPNotificationAuthPromptEvent) { _ = notificationPromptEvent }
    public func enqueue(UTEvent: FMIPUTAlertEvent, item: FMIPUnknownItem) { _ = (UTEvent, item) }
}
