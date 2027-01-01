// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Contacts
import Dispatch
import Foundation
import ReminderKit
import UserNotifications

public enum REMRDLUserOperationDetail: Equatable, Hashable {
    case rdl_tapToRecover
    case rdl_dragToRecover
    case rdl_displayMenuToDelete
    case rdl_displayMenuToRecover
    case rdl_permanentlyDeleteAll
    case rdl_swipeToPermanentlyDelete
    case rdl_multiSelectPermanentlyDelete(isDeleteAll: Bool)
}

public enum REMSharedListUserOperationDetail: Equatable, Hashable {
    case cloudKitShare
    case calDAVShare
}

public enum REMUserOperation: Equatable, Hashable {
    case permanentlyDeleteReminder(detail: REMRDLUserOperationDetail?)
    case markReminderCompletedUI
    case createReminder
    case recoverReminder(detail: REMRDLUserOperationDetail?)
    case viewAsColumns
    case openGroceryList
    case startSharedList(detail: REMSharedListUserOperationDetail?)
    case manageSharedList(detail: REMSharedListUserOperationDetail?)
    case createGroceryList
    case autoCategorizeEnable
    case autoCategorizeDisable
    case openRecentlyDeletedList
    case showSubtasksInParentList
}

public enum REMRemindersOpenUserOperation: Equatable, Hashable {
    public enum SmartListType: Equatable, Hashable {
        case all
        case today
        case scheduled
        case flagged
        case assigned
        case completed
        case tagged
        case siriFoundInApps
        case urgent
    }

    case list(Bool, Bool)
    case group
    case smartList(SmartListType)
    case customSmartList
    case recentlyDeleted
    case search
}

public enum REMRemindersCreateListUserOperation: Equatable, Hashable {
    case list
    case groceryList
    case customSmartList
}

public enum REMAnalyticsEvent {
    case userOperation(REMUserOperation, String?, Date?, String?)
    case appBecameActive
    case openListUserOperation(REMRemindersOpenUserOperation, String?, Date?, String?)
    case createListUserOperation(REMRemindersCreateListUserOperation, String?, Date?, String?)
}

public final class REMAnalyticsManager {
    public static let shared = REMAnalyticsManager()

    private init() {
    }

    public func post(event: REMAnalyticsEvent) {
        _ = event
    }
}

public final class Analytics {
    public static func postEvent(
        _ name: String,
        payload: [String: NSObject]? = nil,
        duration: Double? = nil
    ) {
        _ = name
        _ = payload
        _ = duration
    }
}

public protocol REMAsyncOperationParams {
    associatedtype CacheKey: Hashable
    var cacheKey: CacheKey { get }
}

public enum REMAsyncOperationState<ResultType> {
    case running(Promise<ResultType>)
    case succeeded(ResultType)
    case failed(Error)
}

public final class REMAsyncOperationManager<Params: REMAsyncOperationParams, ResultType> {
    private let queue: DispatchQueue
    private let backgroundQueue: DispatchQueue
    private let syncPerformOperationFunc: (Params) -> Result<ResultType, Error>
    private let operationDidFinish: ((Params, Result<ResultType, Error>) -> Void)?
    private let lock = NSLock()
    private var states: [Params.CacheKey: REMAsyncOperationState<ResultType>] = [:]

    public init(
        queue: DispatchQueue,
        backgroundQueue: DispatchQueue,
        syncPerformOperationFunc: @escaping (Params) -> Result<ResultType, Error>,
        operationDidFinish: ((Params, Result<ResultType, Error>) -> Void)? = nil
    ) {
        self.queue = queue
        self.backgroundQueue = backgroundQueue
        self.syncPerformOperationFunc = syncPerformOperationFunc
        self.operationDidFinish = operationDidFinish
    }

    public func operationStateStartingIfNeeded(for params: Params) -> REMAsyncOperationState<ResultType> {
        let key = params.cacheKey
        lock.lock()
        if let existing = states[key] {
            switch existing {
            case .running, .succeeded:
                lock.unlock()
                return existing
            case .failed:
                break
            }
        }
        var fulfillFn: ((ResultType) -> Void)?
        var rejectFn: ((Error) -> Void)?
        let promise = Promise<ResultType> { fulfill, reject in
            fulfillFn = fulfill
            rejectFn = reject
        }
        let runningState: REMAsyncOperationState<ResultType> = .running(promise)
        states[key] = runningState
        lock.unlock()

        let perform = syncPerformOperationFunc
        let finishHandler = operationDidFinish
        let callbackQueue = queue
        backgroundQueue.async { [weak self] in
            let outcome = perform(params)
            if let self {
                self.lock.lock()
                switch outcome {
                case .success(let value):
                    self.states[key] = .succeeded(value)
                case .failure(let error):
                    self.states[key] = .failed(error)
                }
                self.lock.unlock()
            }
            switch outcome {
            case .success(let value):
                fulfillFn?(value)
            case .failure(let error):
                rejectFn?(error)
            }
            if let finishHandler {
                _rkiDispatch(on: callbackQueue) {
                    finishHandler(params, outcome)
                }
            }
        }
        return runningState
    }
}

public protocol REMContactsProviderType {
}

public class REMContactsProvider: REMContactsProviderType {
    private let contactStoreCreator: () -> CNContactStore
    private let queue: DispatchQueue
    private let backgroundQueue: DispatchQueue

    public init(
        contactStoreCreator: @escaping () -> CNContactStore,
        queue: DispatchQueue,
        backgroundQueue: DispatchQueue
    ) {
        self.contactStoreCreator = contactStoreCreator
        self.queue = queue
        self.backgroundQueue = backgroundQueue
    }
}

public enum RDUserNotificationAction: String, Equatable, Hashable {
    case declineAssignment = "com.apple.reminders.action.declineAssignment"
    case viewAssignmentInList = "com.apple.reminders.action.viewAssignmentInList"
}

public enum REMNotificationIdentifier: Equatable, Hashable {
    case reminder(REMObjectID)
    case identifier(String)
}

public enum RDUserNotificationType {
    case assignmentNotification([REMObjectID])
    case sharedListAddedReminderNotification([REMObjectID])
    case todayNotification([REMObjectID])
    case todayNotificationBadge
    case todayNotificationForSingleReminder(REMNotificationIdentifier)
    case reminderAlarm(REMNotificationIdentifier)
    case caldavSharedList(REMObjectID)
    case beforeFirstUnlock
    case dueDateDeltaAlarm(REMNotificationIdentifier)

    public init?(notificationContent: UNNotificationContent) {
        let category = notificationContent.categoryIdentifier ?? ""
        let userInfo = notificationContent.userInfo ?? [:]
        if let kind = userInfo["type"] as? String {
            switch kind {
            case "beforeFirstUnlock":
                self = .beforeFirstUnlock
                return
            case "todayBadge":
                self = .todayNotificationBadge
                return
            case "reminderAlarm":
                if let objectID = userInfo["objectID"] as? REMObjectID {
                    self = .reminderAlarm(.reminder(objectID))
                } else {
                    let id = (userInfo["identifier"] as? String) ?? ""
                    self = .reminderAlarm(.identifier(id))
                }
                return
            case "dueDateDeltaAlarm":
                if let objectID = userInfo["objectID"] as? REMObjectID {
                    self = .dueDateDeltaAlarm(.reminder(objectID))
                } else {
                    let id = (userInfo["identifier"] as? String) ?? ""
                    self = .dueDateDeltaAlarm(.identifier(id))
                }
                return
            case "todaySingle":
                if let objectID = userInfo["objectID"] as? REMObjectID {
                    self = .todayNotificationForSingleReminder(.reminder(objectID))
                } else {
                    let id = (userInfo["identifier"] as? String) ?? ""
                    self = .todayNotificationForSingleReminder(.identifier(id))
                }
                return
            case "today":
                let ids = (userInfo["objectIDs"] as? [REMObjectID]) ?? []
                self = .todayNotification(ids)
                return
            case "assignment":
                let ids = (userInfo["objectIDs"] as? [REMObjectID]) ?? []
                self = .assignmentNotification(ids)
                return
            case "sharedListAdded":
                let ids = (userInfo["objectIDs"] as? [REMObjectID]) ?? []
                self = .sharedListAddedReminderNotification(ids)
                return
            case "caldavSharedList":
                if let objectID = userInfo["objectID"] as? REMObjectID {
                    self = .caldavSharedList(objectID)
                    return
                }
            default:
                break
            }
        }
        switch category {
        case "beforeFirstUnlock":
            self = .beforeFirstUnlock
        case "todayNotificationBadge":
            self = .todayNotificationBadge
        default:
            return nil
        }
    }
}
