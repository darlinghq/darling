// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The editors of reminders that a calendar shows: with no reminders, an edit ends without a change.
import Foundation
import RemindersAppIntents

var failures = 0
func expect(_ condition: Bool, _ what: String) {
    if !condition { print("FAIL: \(what)"); failures += 1 }
}

#if DARLING
final class Delegate: RemindersInCalendarReminderEditingModuleDelegate,
    RemindersInCalendarReminderCreationModuleDelegate {
    var cancels = 0, commits = 0
    func reminderEditingModuleDidCancel(_: any RemindersInCalendarReminderEditingModuleInterface) { cancels += 1 }
    func reminderEditingModuleDidCommit(_: any RemindersInCalendarReminderEditingModuleInterface,
                                        optimisticReminder: REMReminder) { commits += 1 }
    func reminderEditingModuleEditingDidChange(_: any RemindersInCalendarReminderEditingModuleInterface) {}
    func reminderCreationModuleDidCancel(_: any RemindersInCalendarReminderCreationModuleInterface) { cancels += 1 }
    func reminderCreationModuleDidCommit(_: any RemindersInCalendarReminderCreationModuleInterface,
                                         optimisticReminder: REMReminder) { commits += 1 }
    func reminderCreationModuleEditingDidChange(_: any RemindersInCalendarReminderCreationModuleInterface) {}
}

let delegate = Delegate()
let creation = RemindersInCalendarUtilities.makeReminderCreationModule(configuration: .init()).moduleInterface
creation.moduleDelegate = delegate
creation.commitEditing(canShowUserConfirmation: false)
creation.cancelEditing(canShowUserConfirmation: false)
expect(delegate.cancels == 1 && delegate.commits == 0, "a commit saves nothing and ends the creation once")
expect(creation.reminder == nil, "no reminder is made")

let configuration = RemindersInCalendarUtilities.ReminderEditingConfiguration(
    reminderSpecifier: .reminder(.init(reminderID: REMObjectID(), dueDateOfRecurrentInstance: nil)))
let editing = RemindersInCalendarUtilities.makeReminderEditingModule(configuration: configuration).moduleInterface
editing.moduleDelegate = delegate
editing.cancelEditing(canShowUserConfirmation: false)
expect(delegate.cancels == 2, "a cancel ends the editing")
#endif

exit(failures == 0 ? 0 : 1)
