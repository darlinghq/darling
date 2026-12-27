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

/// An error that an intent throws to tell the system what is wrong.
// The initializers of macOS 27 are not here.
// GUESS: the texts, and that two errors are equal when they are of the same kind, whatever dialog they carry. Measured:
// restartPerform is not equal to the error of needsValueError() (macOS 26.7.3, Swift 6.3.3,
// https://github.com/cristim/darling/actions/runs/52049124150). That needsDisambiguationError has a kind of its own is a
// GUESS by analogy.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct AppIntentError: Error, Equatable, Sendable {
    enum Kind: String, Sendable {
        case restartPerform = "The action has to run again."
        case needsValue = "A value is needed."
        case needsDisambiguation = "One of several values has to be chosen."
        case bluetooth = "Bluetooth may not be used."
        case contacts = "The contacts may not be read."
        case localNetwork = "The local network may not be used."
        case photos = "The photo library may not be read."
        case siri = "Siri may not be used."
        case location = "The location may not be used."
        case preciseLocation = "The precise location may not be used."
        case entityNotFound = "No entity was found."
        case featureCurrentlyRestricted = "A restriction forbids this."
        case networkFailure = "There is no network connection."
        case notAllowed = "This is not allowed."
        case partialFailure = "Only a part was done."
        case unknown = "An unknown error occurred."
        case unsupportedOnDevice = "This device cannot do this."
        case accountSetup = "An account has to be set up."
        case confirmation = "The action has to be confirmed."
        case signin = "Someone has to sign in."
    }

    let kind: Kind
    var dialog: IntentDialog? = nil

    /// The intent is to be performed again, with what was missing.
    public static var restartPerform: AppIntentError { AppIntentError(kind: .restartPerform) }

    /// Whether both errors are of the same kind.
    public static func == (lhs: AppIntentError, rhs: AppIntentError) -> Bool { lhs.kind == rhs.kind }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension AppIntentError: CustomLocalizedStringResourceConvertible, CustomStringConvertible {
    /// The dialog of the error, or a text for its kind.
    public var localizedStringResource: LocalizedStringResource {
        dialog?.full ?? LocalizedStringResource(stringLiteral: kind.rawValue)
    }

    /// A text for the kind of the error.
    public var description: String { kind.rawValue }
}

@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
extension AppIntentError {
    /// The application lacks a permission.
    public enum PermissionRequired {
        /// Bluetooth may not be used.
        public static let bluetooth = AppIntentError(kind: .bluetooth)
        /// The contacts may not be read.
        public static let contacts = AppIntentError(kind: .contacts)
        /// The local network may not be used.
        public static let localNetwork = AppIntentError(kind: .localNetwork)
        /// The photo library may not be read.
        public static let photos = AppIntentError(kind: .photos)
        /// Siri may not be used.
        public static let siri = AppIntentError(kind: .siri)

        /// The location, or the precise one, may not be used.
        public static func location(precise: Bool = false) -> AppIntentError {
            AppIntentError(kind: precise ? .preciseLocation : .location)
        }
    }

    /// Nothing can be done about the error now.
    public enum Unrecoverable {
        /// No entity was found.
        public static let entityNotFound = AppIntentError(kind: .entityNotFound)
        /// A restriction forbids this.
        public static let featureCurrentlyRestricted = AppIntentError(kind: .featureCurrentlyRestricted)
        /// There is no network connection.
        public static let networkFailure = AppIntentError(kind: .networkFailure)
        /// This is not allowed.
        public static let notAllowed = AppIntentError(kind: .notAllowed)
        /// Only a part was done.
        public static let partialFailure = AppIntentError(kind: .partialFailure)
        /// An unknown error occurred.
        public static let unknown = AppIntentError(kind: .unknown)
        /// This device cannot do this.
        public static let unsupportedOnDevice = AppIntentError(kind: .unsupportedOnDevice)
    }

    /// Someone has to do something first.
    public enum UserActionRequired {
        /// An account has to be set up.
        public static let accountSetup = AppIntentError(kind: .accountSetup)
        /// The action has to be confirmed.
        public static let confirmation = AppIntentError(kind: .confirmation)
        /// Someone has to sign in.
        public static let signin = AppIntentError(kind: .signin)
    }
}
