// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

// Find My actions are requests to Apple's servers and to devices, which Darling does not make. Every action is answered as a
// failure and leaves the manager's state and delegate alone: nothing has been removed, changed or shared.
private let logUnsupportedActionOnce: Void = {
    NSLog("FMIPCore: Find My actions are not implemented; nothing is sent to a server or device")
}()

private func unsupportedActionError() -> NSError {
    _ = logUnsupportedActionOnce
    return NSError(domain: NSCocoaErrorDomain, code: NSFeatureUnsupportedError, userInfo: nil)
}

public extension FMIPManager {
    func perform(
        action: FMIPDeviceAction,
        completion: @escaping (FMIPActionStatus, [FMIPDevice]?, Error?, FMIPDeviceAction?) -> Void
    ) {
        completion(.error, nil, unsupportedActionError(), action)
    }

    func perform(
        action: FMIPItemAction,
        completion: @escaping (FMIPItemActionStatus, [FMIPItem]?, Error?) -> Void
    ) {
        _ = action
        completion(.failed, nil, unsupportedActionError())
    }

    func perform(
        action: FMIPItemGroupAction,
        completion: @escaping (FMIPItemActionStatus, [FMIPItemGroup]?, Error?) -> Void
    ) {
        _ = action
        completion(.failed, nil, unsupportedActionError())
    }

    func perform(
        action: FMIPUTItemAction,
        completion: @escaping (FMIPItemActionStatus, URL?, Error?) -> Void
    ) {
        _ = action
        completion(.failed, nil, unsupportedActionError())
    }

    func perform(
        action: FMIPUTItemAction,
        completion: @escaping (FMIPItemActionStatus, Error?) -> Void
    ) {
        _ = action
        completion(.failed, unsupportedActionError())
    }

    func perform(
        action: FMIPPrewarmAction,
        completion: @escaping (FMIPItemActionStatus, [String]?, Error?) -> Void
    ) {
        _ = action
        completion(.failed, nil, unsupportedActionError())
    }

    func perform(
        action: FMIPSafeLocationAction,
        completion: @escaping (FMIPItemActionStatus, String?, Error?, Bool?) -> Void
    ) {
        _ = action
        completion(.failed, nil, unsupportedActionError(), false)
    }

    func perform(
        action: FMIPShareItemAction,
        completion: @escaping @Sendable (FMIPItemActionStatus, FMIPItem?, [String: Error]) -> Void
    ) {
        let error = unsupportedActionError()
        var errors: [String: Error] = [:]
        for handle in action.handles {
            errors[handle] = error
        }
        completion(.failed, action.item, errors)
    }

    func perform(
        action: FMIPItemSharingAction,
        completion: @escaping @Sendable (FMIPItemActionStatus, Error?) -> Void
    ) {
        _ = action
        completion(.failed, unsupportedActionError())
    }

    func perform(
        action: FMIPStopSharingAction,
        completion: @escaping @Sendable (FMIPItemActionStatus, Error?) -> Void
    ) {
        _ = action
        completion(.failed, unsupportedActionError())
    }

    func perform(
        action: FMIPRequestShareAction,
        completion: @escaping @Sendable (FMIPItemActionStatus, Error?) -> Void
    ) {
        _ = action
        completion(.failed, unsupportedActionError())
    }

    func perform(
        action: FMIPStopDelegatedURLShareAction,
        completion: @escaping @Sendable (FMIPItemActionStatus, Error?) -> Void
    ) {
        _ = action
        completion(.failed, unsupportedActionError())
    }

    func perform(
        action: FMIPCreateDelegatedURLShareAction,
        completion: @escaping (FMIPItemActionStatus, URL?, Error?) -> Void
    ) {
        _ = action
        completion(.failed, nil, unsupportedActionError())
    }
}
