// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// Reminders inside a calendar. Darling keeps no reminders, so the editors only say so and never save anything.
// GUESS (all behaviour here): the framework is private and undocumented; only the signatures are known.

import AppKit
import Foundation
import RemindersAppIntentsShim

public enum RemindersInCalendarUtilities {
    public struct ReminderSpecifier {
        let reminderID: REMObjectID
        let dueDateOfRecurrentInstance: DateComponents?

        public init(reminderID: REMObjectID, dueDateOfRecurrentInstance: DateComponents?) {
            self.reminderID = reminderID
            self.dueDateOfRecurrentInstance = dueDateOfRecurrentInstance
        }
    }

    public struct ReminderEditingConfiguration {
        public enum ReminderSpecifier {
            case reminder(RemindersInCalendarUtilities.ReminderSpecifier)
            case optimisticReminder(REMReminder)
        }

        public var reminderSpecifier: ReminderSpecifier
        public var isInResizableContainer = false
        public var undoManager: UndoManager?
        public var layoutMargins = NSDirectionalEdgeInsets()
        public var hasCommitCancelButtons = false
        public var newUserInterfaceStyleEnabled = false

        public init(reminderSpecifier: ReminderSpecifier) {
            self.reminderSpecifier = reminderSpecifier
        }
    }

    public struct ReminderCreationConfiguration {
        public var reminderID: REMObjectID?
        public var initialProperties = RemindersInCalendarEditingReminderProperties()
        public var isInResizableContainer = false
        public var undoManager: UndoManager?
        public var layoutMargins = NSDirectionalEdgeInsets()
        public var newUserInterfaceStyleEnabled = false

        public init() {}
    }

    public struct ReminderEditingModule {
        private let controller: ReminderEditingController

        public var viewController: NSViewController { controller }
        public var moduleInterface: any RemindersInCalendarReminderEditingModuleInterface { controller }

        init() { controller = ReminderEditingController() }
    }

    public struct ReminderCreationModule {
        private let controller: ReminderCreationController

        public var viewController: NSViewController { controller }
        public var moduleInterface: any RemindersInCalendarReminderCreationModuleInterface { controller }

        init() { controller = ReminderCreationController() }
    }

    public static func makeReminderEditingModule(configuration: ReminderEditingConfiguration) -> ReminderEditingModule {
        ReminderEditingModule()
    }

    public static func makeReminderCreationModule(configuration: ReminderCreationConfiguration)
        -> ReminderCreationModule {
        ReminderCreationModule()
    }

    // Nothing to ask for: there is no reminder store to grant access to.
    public static func checkAndRequestAuthorizationIfNeeded(presentingWith: NSViewController) async {}
}

public struct RemindersInCalendarEditingReminderProperties {
    public var title: String?
    public var notes: String?
    public var url: URL?
    public var dueDateComponents: DateComponents?
    public var recurrenceRules: [REMRecurrenceRule]?

    public init() {}
}

public protocol RemindersInCalendarReminderEditingModuleDelegate: AnyObject {
    func reminderEditingModuleDidCancel(_: any RemindersInCalendarReminderEditingModuleInterface)
    func reminderEditingModuleDidCommit(_: any RemindersInCalendarReminderEditingModuleInterface,
                                        optimisticReminder: REMReminder)
    func reminderEditingModuleEditingDidChange(_: any RemindersInCalendarReminderEditingModuleInterface)
}

public protocol RemindersInCalendarReminderCreationModuleDelegate: AnyObject {
    func reminderCreationModuleDidCancel(_: any RemindersInCalendarReminderCreationModuleInterface)
    func reminderCreationModuleDidCommit(_: any RemindersInCalendarReminderCreationModuleInterface,
                                         optimisticReminder: REMReminder)
    func reminderCreationModuleEditingDidChange(_: any RemindersInCalendarReminderCreationModuleInterface)
}

public protocol RemindersInCalendarReminderEditingModuleInterface: AnyObject {
    var moduleDelegate: (any RemindersInCalendarReminderEditingModuleDelegate)? { get set }
    var reminder: REMReminderChangeItem? { get }
    func commitEditing(canShowUserConfirmation: Bool)
    func cancelEditing(canShowUserConfirmation: Bool)
}

public protocol RemindersInCalendarReminderCreationModuleInterface: AnyObject {
    var moduleDelegate: (any RemindersInCalendarReminderCreationModuleDelegate)? { get set }
    var reminder: REMReminderChangeItem? { get }
    func editReminder(with: RemindersInCalendarEditingReminderProperties)
    func commitEditing(canShowUserConfirmation: Bool)
    func cancelEditing(canShowUserConfirmation: Bool)
}

class UnavailableReminderController: NSViewController {
    private var ended = false

    override func loadView() {
        view = NSTextField(labelWithString: "Reminders are not available")
    }

    // Commit and cancel both end an edit that saved nothing. Once, because the delegate may cancel again while closing.
    func end(_ report: () -> Void) {
        if ended { return }
        ended = true
        report()
    }
}

final class ReminderEditingController: UnavailableReminderController, RemindersInCalendarReminderEditingModuleInterface {
    weak var moduleDelegate: (any RemindersInCalendarReminderEditingModuleDelegate)?
    var reminder: REMReminderChangeItem? { nil }

    func commitEditing(canShowUserConfirmation: Bool) { cancelEditing(canShowUserConfirmation: canShowUserConfirmation) }

    func cancelEditing(canShowUserConfirmation: Bool) {
        end { moduleDelegate?.reminderEditingModuleDidCancel(self) }
    }
}

final class ReminderCreationController: UnavailableReminderController, RemindersInCalendarReminderCreationModuleInterface {
    weak var moduleDelegate: (any RemindersInCalendarReminderCreationModuleDelegate)?
    var reminder: REMReminderChangeItem? { nil }

    func editReminder(with: RemindersInCalendarEditingReminderProperties) {}

    func commitEditing(canShowUserConfirmation: Bool) { cancelEditing(canShowUserConfirmation: canShowUserConfirmation) }

    func cancelEditing(canShowUserConfirmation: Bool) {
        end { moduleDelegate?.reminderCreationModuleDidCancel(self) }
    }
}
