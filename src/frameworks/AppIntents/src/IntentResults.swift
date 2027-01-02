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

// The results with a value, a dialog or an intent to open. Those with a view, a snippet or an action button are not
// here yet. Nothing in Darling runs intents: a result keeps what it is given, and whoever performs the intent reads it.

/// A result that has a value.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol ReturnsValue<Value>: IntentResult {
}

/// A result after which another intent is opened.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol OpensIntent: IntentResult {
}

/// A result that has a dialog.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol ProvidesDialog: IntentResult where Self.Dialog == IntentDialog {
}

/// Whether the system shows that the result opens another intent.
// The type, this case and the factory that takes it are not in the public SDK; the names are those Notes imports.
// GUESS: what the hint means, and the versions.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public enum OpensIntentHint: Sendable {
    /// It is not shown.
    case disable
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentResultContainer: ReturnsValue, OpensIntent {
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentResultContainer: ProvidesDialog where Dialog == IntentDialog {
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension IntentResult {
    /// A result with a value.
    public static func result<Value>(value: Value) -> Self
        where Self == IntentResultContainer<Value, Never, Never, Never>, Value: _IntentValue {
        IntentResultContainer(value: value)
    }

    /// A result with a dialog.
    public static func result(dialog: IntentDialog) -> Self
        where Self == IntentResultContainer<Never, Never, Never, IntentDialog> {
        IntentResultContainer(dialog: dialog)
    }

    /// A result with a value and a dialog.
    public static func result<Value>(value: Value, dialog: IntentDialog) -> Self
        where Self == IntentResultContainer<Value, Never, Never, IntentDialog>, Value: _IntentValue {
        IntentResultContainer(value: value, dialog: dialog)
    }

    // The forms of macOS 13 name the type of the intent in the result, those of macOS 15.2 do not. A call that fits both
    // takes the newer one, as in the applications whose imported names are known. All of them keep the intent only for
    // whoever performs the intent, and leave opensIntent nil, as macOS does.

    /// A result with a value and an intent to open, and a hint about showing that.
    // There is no system interface, so the hint changes nothing.
    public static func result<Value, OpensAppIntent>(value: Value, opensIntent: OpensAppIntent, hint: OpensIntentHint)
        -> Self where Self == IntentResultContainer<Value, Never, Never, Never>, Value: _IntentValue,
                      OpensAppIntent: AppIntent {
        IntentResultContainer(value: value, nextIntent: opensIntent)
    }

    /// A result with an intent to open.
    @_disfavoredOverload
    public static func result<OpensAppIntent>(opensIntent: OpensAppIntent) -> Self
        where Self == IntentResultContainer<Never, OpensAppIntent, Never, Never>, OpensAppIntent: AppIntent {
        IntentResultContainer(nextIntent: opensIntent)
    }

    /// A result with an intent to open and a dialog.
    @available(macOS 13.3, iOS 16.4, watchOS 9.4, tvOS 16.4, *)
    @_disfavoredOverload
    public static func result<OpensAppIntent>(opensIntent: OpensAppIntent, dialog: IntentDialog) -> Self
        where Self == IntentResultContainer<Never, OpensAppIntent, Never, IntentDialog>, OpensAppIntent: AppIntent {
        IntentResultContainer(dialog: dialog, nextIntent: opensIntent)
    }

    /// A result with a value and an intent to open.
    @_disfavoredOverload
    public static func result<Value, OpensAppIntent>(value: Value, opensIntent: OpensAppIntent) -> Self
        where Self == IntentResultContainer<Value, OpensAppIntent, Never, Never>, Value: _IntentValue,
              OpensAppIntent: AppIntent {
        IntentResultContainer(value: value, nextIntent: opensIntent)
    }

    /// A result with a value, an intent to open and a dialog.
    @_disfavoredOverload
    public static func result<Value, OpensAppIntent>(value: Value, opensIntent: OpensAppIntent, dialog: IntentDialog)
        -> Self where Self == IntentResultContainer<Value, OpensAppIntent, Never, IntentDialog>, Value: _IntentValue,
                      OpensAppIntent: AppIntent {
        IntentResultContainer(value: value, dialog: dialog, nextIntent: opensIntent)
    }

    /// A result with an intent to open.
    @available(macOS 15.2, iOS 18.2, watchOS 11.2, tvOS 18.2, *)
    public static func result(opensIntent: some AppIntent) -> Self
        where Self == IntentResultContainer<Never, Never, Never, Never> {
        IntentResultContainer(nextIntent: opensIntent)
    }

    /// A result with an intent to open and a dialog.
    @available(macOS 15.2, iOS 18.2, watchOS 11.2, tvOS 18.2, *)
    public static func result(opensIntent: some AppIntent, dialog: IntentDialog) -> Self
        where Self == IntentResultContainer<Never, Never, Never, IntentDialog> {
        IntentResultContainer(dialog: dialog, nextIntent: opensIntent)
    }

    /// A result with a value and an intent to open.
    @available(macOS 15.2, iOS 18.2, watchOS 11.2, tvOS 18.2, *)
    public static func result<Value>(value: Value, opensIntent: some AppIntent) -> Self
        where Self == IntentResultContainer<Value, Never, Never, Never>, Value: _IntentValue {
        IntentResultContainer(value: value, nextIntent: opensIntent)
    }

    /// A result with a value, an intent to open and a dialog.
    @available(macOS 15.2, iOS 18.2, watchOS 11.2, tvOS 18.2, *)
    public static func result<Value>(value: Value, opensIntent: some AppIntent, dialog: IntentDialog) -> Self
        where Self == IntentResultContainer<Value, Never, Never, IntentDialog>, Value: _IntentValue {
        IntentResultContainer(value: value, dialog: dialog, nextIntent: opensIntent)
    }
}

// Never stands for the part that a result does not have, so it is an intent and a result. There is no value of it, and
// none of this is ever called.
// GUESS: the documentation only names the conformances.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension Never: AppIntent, IntentResult, ParameterSummary {
    /// The intent of the summary that does not exist.
    public typealias Intent = Never

    /// An empty title.
    public static var title: LocalizedStringResource { "" }

    /// Cannot be called without ending the process, as there is no value to make.
    public init() { fatalError("AppIntents: Never has no value") }

    /// No value.
    public var value: Never? { nil }

    /// Cannot be called.
    public func perform() async throws -> Never { switch self {} }
}
