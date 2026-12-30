// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

public extension FMIPManager {
    private func upsertSafeLocationLocked(_ location: FMIPSafeLocation, removing previousIdentifier: String? = nil) -> String {
        _safeLocations.removeAll { existing in
            existing.identifier == location.identifier ||
            (previousIdentifier != nil && existing.identifier == previousIdentifier)
        }
        _safeLocations.append(location)
        return location.identifier
    }

    func perform(
        action: FMIPDeviceAction,
        completion: @escaping (FMIPActionStatus, [FMIPDevice]?, Error?, FMIPDeviceAction?) -> Void
    ) {
        lock.lock()
        if action is FMIPRemoveDeviceAction {
            _devices.removeAll { $0.identifier == action.device.identifier }
        }
        let snapshot = _devices
        let currentDelegate = _delegate
        lock.unlock()
        if action is FMIPRemoveDeviceAction {
            currentDelegate?.fmipManager(self, deviceRemoved: action.device)
            currentDelegate?.fmipManager(self, devicesDidChange: snapshot)
        }
        let status: FMIPActionStatus = (action is FMIPCancelEraseAction) ? .eraseCancelled : .success
        completion(status, snapshot, nil, action)
    }

    func perform(
        action: FMIPItemAction,
        completion: @escaping (FMIPItemActionStatus, [FMIPItem]?, Error?) -> Void
    ) {
        lock.lock()
        if action is FMIPRemoveItemAction {
            _items.removeAll { $0.identifier == action.item.identifier }
        }
        let snapshot = _items
        let currentDelegate = _delegate
        lock.unlock()
        if action is FMIPRemoveItemAction {
            currentDelegate?.fmipManager(self, itemRemoved: action.item)
            currentDelegate?.fmipManager(self, itemsDidChange: snapshot)
        }
        completion(.success, snapshot, nil)
    }

    func perform(
        action: FMIPItemGroupAction,
        completion: @escaping (FMIPItemActionStatus, [FMIPItemGroup]?, Error?) -> Void
    ) {
        if let removeGroup = action as? FMIPRemoveItemGroupAction {
            let removedIDs = Set(removeGroup.itemGroup.items.map(\.identifier))
            lock.lock()
            _items.removeAll { removedIDs.contains($0.identifier) }
            let snapshot = _items
            let currentDelegate = _delegate
            lock.unlock()
            currentDelegate?.fmipManager(self, itemsDidChange: snapshot)
        }
        completion(.success, [], nil)
    }

    func perform(
        action: FMIPUTItemAction,
        completion: @escaping (FMIPItemActionStatus, URL?, Error?) -> Void
    ) {
        _ = action
        completion(.success, nil, nil)
    }

    func perform(
        action: FMIPUTItemAction,
        completion: @escaping (FMIPItemActionStatus, Error?) -> Void
    ) {
        if let ignore = action as? FMIPIgnoreItemAction {
            lock.lock()
            _unknownItems.removeAll { $0.identifier == ignore.unknownItem.identifier }
            let snapshot = _unknownItems
            let currentDelegate = _delegate
            lock.unlock()
            currentDelegate?.fmipManager(self, unknownItemsDidChange: snapshot)
        }
        completion(.success, nil)
    }

    func perform(
        action: FMIPPrewarmAction,
        completion: @escaping (FMIPItemActionStatus, [String]?, Error?) -> Void
    ) {
        if let connect = action as? FMIPPrewarmConnectAction {
            completion(.success, [connect.identifier], nil)
        } else {
            completion(.success, [], nil)
        }
    }

    func perform(
        action: FMIPSafeLocationAction,
        completion: @escaping (FMIPItemActionStatus, String?, Error?, Bool?) -> Void
    ) {
        var resultIdentifier: String?
        var mutated = false
        lock.lock()
        if let edit = action as? FMIPEditSafeLocationItemAction {
            resultIdentifier = upsertSafeLocationLocked(edit.safeLocation)
            mutated = true
        } else if let add = action as? FMIPAddMultipleSafeLocationsItemAction {
            resultIdentifier = upsertSafeLocationLocked(add.location, removing: add.originalIdentifier)
            mutated = true
        } else if let assign = action as? FMIPAssignMultipleSafeLocationsItemAction {
            resultIdentifier = upsertSafeLocationLocked(assign.location)
            mutated = true
        } else if let remove = action as? FMIPRemoveMultipleSafeLocationItemsAction {
            _safeLocations.removeAll { $0.identifier == remove.location.identifier }
            resultIdentifier = remove.location.identifier
            mutated = true
        } else if let addAll = action as? FMIPAddSafeLocationToAllSupportedBeaconsAction {
            resultIdentifier = upsertSafeLocationLocked(addAll.safeLocation)
            mutated = true
        } else if let assignAll = action as? FMIPAssignSafeLocationToAllSupportedBeaconsAction {
            resultIdentifier = upsertSafeLocationLocked(assignAll.location)
            mutated = true
        }
        let snapshot = _safeLocations
        let currentDelegate = _delegate
        lock.unlock()
        if mutated {
            currentDelegate?.fmipManager(self, safeLocationsDidChange: snapshot)
        }
        completion(.success, resultIdentifier, nil, mutated)
    }

    func perform(
        action: FMIPShareItemAction,
        completion: @escaping @Sendable (FMIPItemActionStatus, FMIPItem?, [String: Error]) -> Void
    ) {
        completion(.success, action.item, [:])
    }

    func perform(
        action: FMIPItemSharingAction,
        completion: @escaping @Sendable (FMIPItemActionStatus, Error?) -> Void
    ) {
        lock.lock()
        if action is FMIPDeclineShareAction || action is FMIPWithdrawShareAction {
            _shares = _shares.filter { $0.identifier != action.shareIdentifier }
        }
        let snapshot = Array(_shares)
        let currentDelegate = _delegate
        lock.unlock()
        currentDelegate?.fmipManager(self, sharesDidChange: snapshot)
        completion(.success, nil)
    }

    func perform(
        action: FMIPStopSharingAction,
        completion: @escaping @Sendable (FMIPItemActionStatus, Error?) -> Void
    ) {
        lock.lock()
        _shares = _shares.filter { $0.beaconIdentifier != action.beaconIdentifier }
        let snapshot = Array(_shares)
        let currentDelegate = _delegate
        lock.unlock()
        currentDelegate?.fmipManager(self, sharesDidChange: snapshot)
        completion(.success, nil)
    }

    func perform(
        action: FMIPRequestShareAction,
        completion: @escaping @Sendable (FMIPItemActionStatus, Error?) -> Void
    ) {
        _ = action
        completion(.success, nil)
    }

    func perform(
        action: FMIPStopDelegatedURLShareAction,
        completion: @escaping @Sendable (FMIPItemActionStatus, Error?) -> Void
    ) {
        lock.lock()
        _shares = _shares.filter { !($0.beaconIdentifier == action.beaconIdentifier && $0.delegationStatus) }
        let snapshot = Array(_shares)
        let currentDelegate = _delegate
        lock.unlock()
        currentDelegate?.fmipManager(self, sharesDidChange: snapshot)
        completion(.success, nil)
    }

    func perform(
        action: FMIPCreateDelegatedURLShareAction,
        completion: @escaping (FMIPItemActionStatus, URL?, Error?) -> Void
    ) {
        let url = URL(string: "https://findmy.apple.com/share/\(action.beaconIdentifier.uuidString)")
        completion(.success, url, nil)
    }
}
