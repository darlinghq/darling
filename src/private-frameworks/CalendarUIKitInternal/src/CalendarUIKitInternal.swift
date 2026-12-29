// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import EventKit
import Foundation
import ReminderKit

// The reminders and events of Darling hold no data yet, so nothing here can be converted or copied. Each entry point
// says so once.
private enum Stub {
    static let rulesToEvents: Void = NSLog("CalendarUIKitInternal: cannot read the recurrence rules of reminders")
    static let rulesToReminders: Void = NSLog("CalendarUIKitInternal: cannot read the recurrence rules of events")
    static let update: Void = NSLog("CalendarUIKitInternal: cannot read the reminder, the event is not changed")
    static let occurrenceDate: Void = NSLog("CalendarUIKitInternal: the event has no reminder occurrence date")
}

extension EKEvent {
    /// A reminder or a reminder change that an event can take its values from.
    // GUESS: macOS has requirements here and may limit the protocol to classes; neither is known.
    public protocol ReminderConvertable {}

    public func update(from reminder: any ReminderConvertable, updateDates: Bool, forSavingIntegrationEvent: Bool) {
        _ = Stub.update
    }

    public var recurrentReminderOccurrenceDate: DateComponents? {
        _ = Stub.occurrenceDate
        return nil
    }
}

extension REMReminder: EKEvent.ReminderConvertable {}

extension REMReminderChangeItem: EKEvent.ReminderConvertable {}

extension EKRecurrenceRule {
    public static func convert(_ rules: [REMRecurrenceRule]?) -> [EKRecurrenceRule]? {
        guard let rules, !rules.isEmpty else { return rules == nil ? nil : [] }
        _ = Stub.rulesToEvents
        return nil
    }
}

extension REMRecurrenceRule {
    public static func convert(_ rules: [EKRecurrenceRule]?, account: REMObjectID, reminder: REMObjectID)
        -> [REMRecurrenceRule]? {
        guard let rules, !rules.isEmpty else { return rules == nil ? nil : [] }
        _ = Stub.rulesToReminders
        return nil
    }
}

extension Notification.Name {
    // GUESS: the values macOS uses are not known.
    public static let reminderEventDeleted = Notification.Name("reminderEventDeleted")
    public static let reminderEventCompleted = Notification.Name("reminderEventCompleted")
}
