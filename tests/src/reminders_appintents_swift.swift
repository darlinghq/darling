// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// RemindersAppIntents without reminders: an edit ends without a change, and the smart lists are ReminderKit's.
import AppIntents
import AppKit
import Foundation
import RemindersAppIntents
import RemindersAppIntentsShim

// Everything here holds in Darling only; without the flag the test must not pass empty.
#if !DARLING
#error("build with -D DARLING")
#endif

var failures = 0
func expect(_ condition: Bool, _ what: String) {
    if !condition { print("FAIL: \(what)"); failures += 1 }
}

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

var withButtons = RemindersInCalendarUtilities.ReminderEditingConfiguration(
    reminderSpecifier: .optimisticReminder(REMReminder()))
withButtons.hasCommitCancelButtons = true
let module = RemindersInCalendarUtilities.makeReminderEditingModule(configuration: withButtons)
module.moduleInterface.moduleDelegate = delegate
let button = (module.viewController.view as? NSStackView)?.views.compactMap { $0 as? NSButton }.first
expect(button != nil, "the editor has a button")
if let button {
    for _ in 1...2 { _ = (button.target as? NSObject)?.perform(button.action, with: button) }
}
expect(delegate.cancels == 3, "the button cancels, once")

for type in [SmartListType.all, .today, .flagged, .assigned, .completed, .scheduled] {
    expect(SmartListType(remSmartListType: type.remSmartListType) == type, "\(type) is read back")
}
expect(SmartListType.today.remSmartListType != SmartListType.all.remSmartListType, "the lists differ")

struct Reader {
    @AppDependency(key: AppIntentsDependencyKey.remStore) var store: REMStore
}
let store = REMStore()
AppDependencyManager.shared.ttrAdd(dependency: store)
expect(Reader().store === store, "the store is registered under its key")

let found = try await ListEntity.defaultQuery.entities(for: [AppEntityID(objectID: REMObjectID())])
expect(found.isEmpty, "a query finds nothing")

for section in [SectionEntity.sectioned(from: REMListSection(), deferredPropertyPerformer: nil),
                SectionEntity.sectioned(from: REMSmartListSection(), parentList: nil, deferredPropertyPerformer: nil)] {
    if case .sectioned = section.id {} else { expect(false, "a section is a sectioned one") }
    expect(String(localized: section.displayRepresentation.title).isEmpty, "a section has no name")
}

exit(failures == 0 ? 0 : 1)
