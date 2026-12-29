// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import EventKit
import Foundation

/// What a program implements to show events and views of a calendar on request.
public protocol CalendarViewOpener {
    func composeEmail(event: EKEvent, recipients: [EKParticipant]) async throws
    func list(description: String, events: [EventEntity]) async throws
    func open(date: Date) async throws
    func open(view: CalendarAppView) async throws
    func open(event: EventEntity, withIdiom: OpenIdiom) async throws
    func open(calendar: EKCalendar, enableDoneInitially: Bool) async throws
    func highlight(event: EKEvent) async throws
}

extension CalendarViewOpener {
    // GUESS: what macOS does for a type without its own method is not known. Nothing here can show the list, so
    // this fails instead of reporting success.
    public func list(description: String, events: [EventEntity]) async throws {
        throw CocoaError(.featureUnsupported)
    }
}

public enum CalendarAppView {
    case day, week, month, splitMonth, year, list, inbox, search, calendars
}

// The type appears in a requirement above; none of its cases is known, so it has none.
public enum OpenIdiom {}

public enum CalendarLinkError: Error {
    case eventNotFound
    case failedToCreateEventStore
}

public struct EventEntity {
    public let id: String
}
