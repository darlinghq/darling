//
// This file is part of Darling.
//
// Copyright (C) 2026 Darling Developers
//
// Darling is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Darling is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Darling.  If not, see <http://www.gnu.org/licenses/>.

import Foundation

// Confirmation before an intent does something. Darling has no interface that could ask anybody.

/// The action that the confirming button names.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct ConfirmationActionName: Sendable {
    let name: String
    // Kept as given; nothing in Darling shows them.
    private var labels: (accept: [LocalizedStringResource], deny: [LocalizedStringResource], destructive: Bool)?

    /// An action with the application's own words for confirming and denying.
    public static func custom(acceptLabel: LocalizedStringResource, acceptAlternatives: [LocalizedStringResource],
                              denyLabel: LocalizedStringResource, denyAlternatives: [LocalizedStringResource],
                              destructive: Bool = false) -> ConfirmationActionName {
        ConfirmationActionName(name: "custom", labels: ([acceptLabel] + acceptAlternatives,
                                                        [denyLabel] + denyAlternatives, destructive))
    }

    public static var add: ConfirmationActionName { ConfirmationActionName(name: "add") }
    public static var addData: ConfirmationActionName { ConfirmationActionName(name: "addData") }
    public static var book: ConfirmationActionName { ConfirmationActionName(name: "book") }
    public static var buy: ConfirmationActionName { ConfirmationActionName(name: "buy") }
    public static var call: ConfirmationActionName { ConfirmationActionName(name: "call") }
    public static var checkIn: ConfirmationActionName { ConfirmationActionName(name: "checkIn") }
    public static var `continue`: ConfirmationActionName { ConfirmationActionName(name: "continue") }
    public static var create: ConfirmationActionName { ConfirmationActionName(name: "create") }
    public static var `do`: ConfirmationActionName { ConfirmationActionName(name: "do") }
    public static var download: ConfirmationActionName { ConfirmationActionName(name: "download") }
    public static var filter: ConfirmationActionName { ConfirmationActionName(name: "filter") }
    public static var find: ConfirmationActionName { ConfirmationActionName(name: "find") }
    public static var get: ConfirmationActionName { ConfirmationActionName(name: "get") }
    public static var go: ConfirmationActionName { ConfirmationActionName(name: "go") }
    public static var log: ConfirmationActionName { ConfirmationActionName(name: "log") }
    public static var open: ConfirmationActionName { ConfirmationActionName(name: "open") }
    public static var order: ConfirmationActionName { ConfirmationActionName(name: "order") }
    public static var pay: ConfirmationActionName { ConfirmationActionName(name: "pay") }
    public static var play: ConfirmationActionName { ConfirmationActionName(name: "play") }
    public static var playSound: ConfirmationActionName { ConfirmationActionName(name: "playSound") }
    public static var post: ConfirmationActionName { ConfirmationActionName(name: "post") }
    public static var request: ConfirmationActionName { ConfirmationActionName(name: "request") }
    public static var run: ConfirmationActionName { ConfirmationActionName(name: "run") }
    public static var search: ConfirmationActionName { ConfirmationActionName(name: "search") }
    public static var send: ConfirmationActionName { ConfirmationActionName(name: "send") }
    public static var set: ConfirmationActionName { ConfirmationActionName(name: "set") }
    public static var share: ConfirmationActionName { ConfirmationActionName(name: "share") }
    public static var start: ConfirmationActionName { ConfirmationActionName(name: "start") }
    public static var startNavigation: ConfirmationActionName { ConfirmationActionName(name: "startNavigation") }
    public static var toggle: ConfirmationActionName { ConfirmationActionName(name: "toggle") }
    public static var turnOff: ConfirmationActionName { ConfirmationActionName(name: "turnOff") }
    public static var turnOn: ConfirmationActionName { ConfirmationActionName(name: "turnOn") }
    public static var view: ConfirmationActionName { ConfirmationActionName(name: "view") }
}

/// The conditions under which confirmation is asked for.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public struct ConfirmationConditions: OptionSet, Sendable {
    // GUESS: the documentation does not give the raw values.
    public let rawValue: Int

    public init(rawValue: Int) { self.rawValue = rawValue }

    /// Only for an action that comes from a source of low confidence.
    public static let lowConfidenceSource = ConfirmationConditions(rawValue: 1)
}

// A request returns when the person confirms and throws when they do not. Nobody can be asked, so these throw the
// error for something that the device cannot do, as the requests of a parameter do. That also holds with conditions,
// as nothing is known about the source of a run.
// GUESS: the documentation does not say what happens then.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension AppIntent {
    /// Asks for confirmation with a text.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public func requestConfirmation(conditions: ConfirmationConditions = [],
                                    actionName: ConfirmationActionName = .`continue`, dialog: IntentDialog)
        async throws {
        throw AppIntentError(kind: .unsupportedOnDevice)
    }

    /// Asks for confirmation of a result.
    public func requestConfirmation<Result>(result: Result, confirmationActionName: ConfirmationActionName = .`continue`,
                                            showPrompt: Bool = true) async throws where Result: IntentResult {
        throw AppIntentError(kind: .unsupportedOnDevice)
    }

    /// Asks for confirmation of an output.
    // Deprecated by Apple in favour of the form with a dialog. The error is the one of macOS 26 for a request outside an
    // intent that the system runs, as no intent in Darling is: https://github.com/cristim/darling/actions/runs/53094177693
    public func requestConfirmation<Result>(output: Result, confirmationActionName: ConfirmationActionName = .`continue`,
                                            showPrompt: Bool = true) async throws where Result: IntentResult {
        throw NSError(domain: "LNContextErrorDomain", code: 2004)
    }
}
