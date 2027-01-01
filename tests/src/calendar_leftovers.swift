// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// EKSpan.automaticChange, CalendarLink and CalendarUIKitInternal. Most of it pins what Darling does, not macOS.

import CalendarLink
import CalendarUIKitInternal
import EventKit
import Foundation
import ReminderKit

var failures = 0

func expect(_ condition: Bool, _ what: String) {
    if !condition {
        failures += 1
        print("failed: \(what)")
    }
}

final class Opener: CalendarViewOpener {
    var calls: [String] = []

    func composeEmail(event: EKEvent, recipients: [EKParticipant]) async throws { calls.append("email") }
    func open(date: Date) async throws { calls.append("date") }
    func open(view: CalendarAppView) async throws { calls.append("view") }
    // No value of OpenIdiom can be made, so nothing calls this.
    func open(event: EventEntity, withIdiom: OpenIdiom) async throws {}
    func open(calendar: EKCalendar, enableDoneInitially: Bool) async throws { calls.append("calendar") }
    func highlight(event: EKEvent) async throws { calls.append("highlight") }
}

func drive<T: CalendarViewOpener>(_ opener: T) async {
    do {
        try await opener.composeEmail(event: EKEvent(), recipients: [])
        try await opener.open(date: Date())
        try await opener.open(view: .week)
        try await opener.open(calendar: EKCalendar(), enableDoneInitially: true)
        try await opener.highlight(event: EKEvent())
    } catch {
        expect(false, "a requirement threw \(error)")
    }
    do {
        try await opener.list(description: "all", events: [])
        expect(false, "the default list reported success")
    } catch {
        expect((error as? CocoaError)?.code == .featureUnsupported, "the default list threw \(error)")
    }
}

expect(EKSpan.thisEvent.rawValue == 0 && EKSpan.futureEvents.rawValue == 1, "the documented spans")
let spans = [EKSpan.thisEvent, .futureEvents, .automaticChange]
expect(Set(spans.map { $0.rawValue }).count == 3, "the three spans are not distinct")

// EventEntity has no public initializer; a String has the layout Darling gives it.
expect(unsafeBitCast("one", to: EventEntity.self).id == "one", "the id of an event entity")

// The Objective-C classes, of which only the names are known.
for name in ["CalLinkREMStoreWrapper", "CUIKEventActionHandler", "CUIKIPendingReminderTracker",
             "CUIKIReminderDragProvider", "CUIKIReminderEditor"] {
    guard let type = NSClassFromString(name) as? NSObject.Type else {
        expect(false, "no class \(name)")
        continue
    }
    // As a raw value: Darling's headers let Swift assume that the result is never nil.
    let answer = unsafeBitCast(type.init().perform(NSSelectorFromString("darlingUnknownMessage")), to: UInt.self)
    expect(answer == 0, "\(name) answered")
}

let opener = Opener()
await drive(opener)
expect(opener.calls == ["email", "date", "view", "calendar", "highlight"], "calls: \(opener.calls)")

let views: [CalendarAppView] = [.day, .week, .month, .splitMonth, .year, .list, .inbox, .search, .calendars]
expect(Set(views).count == 9, "the views are not distinct")
for code in [CalendarLinkError.eventNotFound, .failedToCreateEventStore] {
    let error: Error = code
    expect(error as? CalendarLinkError == code, "\(code) is lost as an Error")
}

expect(EKRecurrenceRule.convert(nil) == nil, "no reminder rules")
expect(EKRecurrenceRule.convert([])?.count == 0, "an empty list of reminder rules")
expect(EKRecurrenceRule.convert([REMRecurrenceRule()]) == nil, "a reminder rule was said to be converted")
let account = REMObjectID(), reminder = REMObjectID()
expect(REMRecurrenceRule.convert(nil, account: account, reminder: reminder) == nil, "no event rules")
expect(REMRecurrenceRule.convert([], account: account, reminder: reminder)?.count == 0, "an empty list of event rules")
expect(REMRecurrenceRule.convert([EKRecurrenceRule()], account: account, reminder: reminder) == nil,
       "an event rule was said to be converted")

let event = EKEvent()
event.update(from: REMReminder(), updateDates: true, forSavingIntegrationEvent: false)
event.update(from: REMReminderChangeItem(), updateDates: false, forSavingIntegrationEvent: true)
expect(event.recurrentReminderOccurrenceDate == nil, "an occurrence date without a reminder")

expect(Notification.Name.reminderEventDeleted != .reminderEventCompleted, "the two notifications have one name")

let names = [
    "$s12CalendarLink0A10ViewOpenerMp",
    "$s12CalendarLink0A10ViewOpenerP12composeEmail5event10recipientsySo7EKEventC_SaySo13EKParticipantCGtYaKFTq",
    "$s12CalendarLink0A10ViewOpenerP4list11description6eventsySS_SayAA11EventEntityVGtYaKFTq",
    "$s12CalendarLink0A10ViewOpenerP4open4datey10Foundation4DateV_tYaKFTq",
    "$s12CalendarLink0A10ViewOpenerP4open4viewyAA0a3AppC0O_tYaKFTq",
    "$s12CalendarLink0A10ViewOpenerP4open5event9withIdiomyAA11EventEntityV_AA04OpenH0OtYaKFTq",
    "$s12CalendarLink0A10ViewOpenerP4open8calendar19enableDoneInitiallyySo10EKCalendarC_SbtYaKFTq",
    "$s12CalendarLink0A10ViewOpenerP9highlight5eventySo7EKEventC_tYaKFTq",
    "$s12CalendarLink0A10ViewOpenerPAAE4list11description6eventsySS_SayAA11EventEntityVGtYaKF",
    "$s12CalendarLink0A10ViewOpenerPAAE4list11description6eventsySS_SayAA11EventEntityVGtYaKFTu",
    "$s12CalendarLink0A7AppViewO10splitMonthyA2CmFWC",
    "$s12CalendarLink0A7AppViewO3dayyA2CmFWC",
    "$s12CalendarLink0A7AppViewO4listyA2CmFWC",
    "$s12CalendarLink0A7AppViewO4weekyA2CmFWC",
    "$s12CalendarLink0A7AppViewO4yearyA2CmFWC",
    "$s12CalendarLink0A7AppViewO5inboxyA2CmFWC",
    "$s12CalendarLink0A7AppViewO5monthyA2CmFWC",
    "$s12CalendarLink0A7AppViewO6searchyA2CmFWC",
    "$s12CalendarLink0A7AppViewO9calendarsyA2CmFWC",
    "$s12CalendarLink0A7AppViewOMa",
    "$s12CalendarLink0aB5ErrorO13eventNotFoundyA2CmFWC",
    "$s12CalendarLink0aB5ErrorO24failedToCreateEventStoreyA2CmFWC",
    "$s12CalendarLink0aB5ErrorOMa",
    "$s12CalendarLink0aB5ErrorOs0C0AAMc",
    "$s12CalendarLink11EventEntityV2idSSvg",
    "$sSo11REMReminderCSo7EKEventC21CalendarUIKitInternalE19ReminderConvertableAEWP",
    "$sSo16EKRecurrenceRuleC21CalendarUIKitInternalE7convertySayABGSgSaySo013REMRecurrenceB0CGSgFZ",
    "$sSo17REMRecurrenceRuleC21CalendarUIKitInternalE7convert_7account8reminderSayABGSgSaySo012EKRecurrenceB0CGSg_So11REMObjectIDCANtFZ",
    "$sSo18NSNotificationNamea21CalendarUIKitInternalE20reminderEventDeletedABvgZ",
    "$sSo18NSNotificationNamea21CalendarUIKitInternalE22reminderEventCompletedABvgZ",
    "$sSo21REMReminderChangeItemCSo7EKEventC21CalendarUIKitInternalE19ReminderConvertableAEWP",
    "$sSo7EKEventC21CalendarUIKitInternalE31recurrentReminderOccurrenceDate10Foundation0H10ComponentsVSgvg",
    "$sSo7EKEventC21CalendarUIKitInternalE6update4from0E5Dates25forSavingIntegrationEventyAbCE19ReminderConvertable_p_S2btF",
    "$sSo6EKSpanV8EventKitE15automaticChangeABvgZ",
    "CUIKITriggerReminderSync",
]
let everywhere = UnsafeMutableRawPointer(bitPattern: -2) // RTLD_DEFAULT
for name in names {
    expect(dlsym(everywhere, name) != nil, "missing \(name)")
}
if let symbol = dlsym(everywhere, "CUIKITriggerReminderSync") {
    unsafeBitCast(symbol, to: (@convention(c) () -> Void).self)()
}

print(failures == 0 ? "PASS calendar_leftovers" : "FAIL calendar_leftovers: \(failures) failed")
exit(failures == 0 ? 0 : 1)
