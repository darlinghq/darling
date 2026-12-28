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

// Entities whose properties an intent can change. The protocols are not documented; their names and those of their
// members are the ones Mail imports.
// GUESS: the availability, what the types are for, and the constraints that the imports do not show: that an entity
// stands for itself, and that its Intent is the intent that the reference names. Whether updateIntent is asynchronous on
// macOS is not known either.

/// A type that stands for a value of an application.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol _AppValueRepresentable {
    /// The type of the value.
    associatedtype AppValueType: AppValue
}

/// A type that names the intent that changes it.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol UpdatingIntentReference {
    /// The type of the intent.
    associatedtype UpdateIntent: _EntityUpdatingIntent
}

/// An intent that changes entities.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol _EntityUpdatingIntent: AppIntent {
    /// The type of what is changed: an entity or an array of them.
    associatedtype Target: _AppValueRepresentable, UpdatingIntentReference

    /// What is changed.
    var target: Target { get set }
}

/// An entity that an intent can change.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol _IntentUpdatableAppEntity: AppEntity, _AppValueRepresentable, UpdatingIntentReference
    where AppValueType == Self {
    /// The type of the intent.
    associatedtype Intent where Intent == UpdateIntent

    /// The intent that changes the entity.
    static var updateIntent: Intent.Type { get }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension Array: _AppValueRepresentable where Element: _AppValueRepresentable {
    // GUESS: the type of one element, because an array is not an AppValue in Darling.
    public typealias AppValueType = Element.AppValueType
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension Array: UpdatingIntentReference where Element: UpdatingIntentReference {
    /// The intent that changes one element changes several.
    public typealias UpdateIntent = Element.UpdateIntent
}

/// An intent that starts in the background and can go on in the foreground.
// Deprecated since macOS 26.0. The documented needsToContinueInForegroundError(_:continuation:) and
// requestToContinueInForeground(_:continuation:) are not here.
@available(macOS 13.3, iOS 16.4, watchOS 9.4, tvOS 16.4, *)
public protocol ForegroundContinuableIntent: AppIntent {
}

@available(macOS 13.3, iOS 16.4, watchOS 9.4, tvOS 16.4, *)
extension ForegroundContinuableIntent {
    /// The error to throw when the intent has to go on in the foreground.
    // Nothing in Darling can ask a person or run the continuation, so the error says that this device cannot do it.
    // GUESS: the parameter requestConfirmation is not documented; its name and type are those Mail imports.
    public func needsToContinueInForegroundError(_ dialog: IntentDialog? = nil, requestConfirmation: Bool,
                                                 continuation: (@MainActor () async throws -> Void)? = nil)
        -> AppIntentError {
        AppIntentError(kind: .unsupportedOnDevice, dialog: dialog)
    }
}
