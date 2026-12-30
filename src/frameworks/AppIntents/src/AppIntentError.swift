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
// The keys, table, texts and descriptions of the predefined errors, restartPerform, needsValueError and
// needsDisambiguationError, that these compare equal by category and do not show their dialog, are what macOS 26.7.3
// does (black box). GUESS: the same for the categories that macOS has no public way to make, that custom errors
// compare equal by kind and description key, and that their description is that key.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct AppIntentError: Error, Equatable, Sendable {
    enum KindValue: Hashable, Sendable {
        case `default`
        case retryable
        case unsupported
        case interventionRequired
    }

    /// Classifies how the system handles a custom `AppIntentError`.
    // GUESS: availability matches the custom AppIntentError initializers (macOS 15 / iOS 18).
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public struct Kind: Hashable, Sendable {
        let value: KindValue

        public static var `default`: Kind { Kind(value: .default) }
        public static var retryable: Kind { Kind(value: .retryable) }
        public static var unsupported: Kind { Kind(value: .unsupported) }
        public static var interventionRequired: Kind { Kind(value: .interventionRequired) }
    }

    enum Category: Sendable {
        case needsValue, needsDisambiguation, restartPerform, bluetooth, contacts, localNetwork
        case photos, siri, location, preciseLocation, entityNotFound, featureCurrentlyRestricted
        case networkFailure, notAllowed, partialFailure, unknown, unsupportedOnDevice
        case accountSetup, confirmation, signin, custom

        /// Whether the error is one of the public predefined ones, which have a key in a strings table.
        var isPredefined: Bool {
            switch self {
            case .needsValue, .needsDisambiguation, .restartPerform, .custom: return false
            default: return true
            }
        }

        var resource: LocalizedStringResource {
            switch self {
            case .needsValue:
                return "\("AppIntent has missing parameter value. You may need to set a default value in the initializer of your @Parameter, or using the default method on your Query.")"
            case .needsDisambiguation:
                return "\("AppIntent needs to disambiguate a parameter value.")"
            case .restartPerform:
                return "\("AppIntent encountered an error.")"
            case .bluetooth:
                return LocalizedStringResource("BLUETOOTH_PERMISSION_ERROR",
                    defaultValue: "Please grant Bluetooth permission to the app", table: "PrebuiltAppIntentErrorMessages")
            case .contacts:
                return LocalizedStringResource("CONTACTS_PERMISSION_ERROR",
                    defaultValue: "Please grant Contacts permission to the app", table: "PrebuiltAppIntentErrorMessages")
            case .localNetwork:
                return LocalizedStringResource("LOCAL_NETWORK_PERMISSION_ERROR",
                    defaultValue: "Please grant Local Network permission to the app", table: "PrebuiltAppIntentErrorMessages")
            case .photos:
                return LocalizedStringResource("PHOTOS_PERMISSION_ERROR",
                    defaultValue: "Please grant Photos permission to the app", table: "PrebuiltAppIntentErrorMessages")
            case .siri:
                return LocalizedStringResource("SIRI_PERMISSION_ERROR",
                    defaultValue: "Please grant Siri permission to the app.", table: "PrebuiltAppIntentErrorMessages")
            case .location:
                return LocalizedStringResource("LOCATION_PERMISSION_ERROR",
                    defaultValue: "Please grant Location permission to the app", table: "PrebuiltAppIntentErrorMessages")
            case .preciseLocation:
                return LocalizedStringResource("PRECISE_LOCATION_PERMISSION_ERROR",
                    defaultValue: "Please grant Precise Location permission to the app", table: "PrebuiltAppIntentErrorMessages")
            case .entityNotFound:
                return LocalizedStringResource("ENTITY_NOT_FOUND_UNRECOVERABLE_ERROR",
                    defaultValue: "The entity was not found. Try changing your search criteria.", table: "PrebuiltAppIntentErrorMessages")
            case .featureCurrentlyRestricted:
                return LocalizedStringResource("FEATURE_CURRENTLY_RESTRICTED_UNRECOVERABLE_ERROR",
                    defaultValue: "This feature is currently restricted (due to screen time restrictions, MDM profiles etc.)", table: "PrebuiltAppIntentErrorMessages")
            case .networkFailure:
                return LocalizedStringResource("NETWORK_FAILURE_UNRECOVERABLE_ERROR",
                    defaultValue: "You need to be connected to internet for this action", table: "PrebuiltAppIntentErrorMessages")
            case .notAllowed:
                return LocalizedStringResource("ACTION_NOT_ALLOWED_UNRECOVERABLE_ERROR",
                    defaultValue: "This current action is not allowed", table: "PrebuiltAppIntentErrorMessages")
            case .partialFailure:
                return LocalizedStringResource("PARTIAL_FAILURE_UNRECOVERABLE_ERROR",
                    defaultValue: "Not every action was completed", table: "PrebuiltAppIntentErrorMessages")
            case .unknown:
                return LocalizedStringResource("UNKNOWN_ERROR_UNRECOVERABLE_ERROR",
                    defaultValue: "Something went wrong", table: "PrebuiltAppIntentErrorMessages")
            case .unsupportedOnDevice:
                return LocalizedStringResource("UNSUPPORTED_ON_DEVICE_UNRECOVERABLE_ERROR",
                    defaultValue: "This feature is not supported on this device", table: "PrebuiltAppIntentErrorMessages")
            case .accountSetup:
                return LocalizedStringResource("ACCOUNT_SETUP_ERROR",
                    defaultValue: "Please complete your account setup to continue", table: "PrebuiltAppIntentErrorMessages")
            case .confirmation:
                return LocalizedStringResource("USER_CONFIRMATION_ERROR",
                    defaultValue: "Please confirm the action on the device", table: "PrebuiltAppIntentErrorMessages")
            case .signin:
                return LocalizedStringResource("SIGNIN_ERROR",
                    defaultValue: "You need to be signed in to complete this action", table: "PrebuiltAppIntentErrorMessages")
            case .custom:
                return "\("An error occurred.")"
            }
        }
    }

    let category: Category
    var dialog: IntentDialog? = nil
    var customDescription: LocalizedStringResource? = nil
    var errorKind: KindValue? = nil

    init(kind category: Category, dialog: IntentDialog? = nil) {
        self.category = category
        self.dialog = dialog
    }

    /// Creates an error with a predefined system category and a custom localized description.
    // GUESS: copies the source error's category/kind/dialog without trapping if a non-predefined error is passed.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public init(predefinedError: AppIntentError, description: LocalizedStringResource) {
        self.category = predefinedError.category
        self.errorKind = predefinedError.errorKind
        self.dialog = predefinedError.dialog
        self.customDescription = description
    }

    /// Creates a custom error with a localized description and kind.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public init(description: LocalizedStringResource, kind: Kind = .default) {
        self.category = .custom
        self.customDescription = description
        self.errorKind = kind.value
    }

    /// Creates a custom error wrapping an underlying `CustomNSError`.
    // GUESS: the underlying error is dropped.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public init<E: CustomNSError>(description: LocalizedStringResource, underlyingError: E, kind: Kind = .default) {
        self.category = .custom
        self.customDescription = description
        self.errorKind = kind.value
    }

    /// The intent is to be performed again, with what was missing.
    public static var restartPerform: AppIntentError { AppIntentError(kind: .restartPerform) }

    /// Whether both errors represent the same category (and kind/description key for custom errors).
    public static func == (lhs: AppIntentError, rhs: AppIntentError) -> Bool {
        guard lhs.category == rhs.category else { return false }
        if lhs.category == .custom {
            return lhs.errorKind == rhs.errorKind && lhs.customDescription?.key == rhs.customDescription?.key
        }
        return true
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension AppIntentError: CustomLocalizedStringResourceConvertible, CustomStringConvertible {
    /// The custom description, the dialog of the error, or the text of its category.
    public var localizedStringResource: LocalizedStringResource {
        if let customDescription { return customDescription }
        if category != .needsValue, category != .needsDisambiguation, let dialog { return dialog.full }
        return category.resource
    }

    /// The custom description key if set, otherwise a text for the category of the error.
    public var description: String {
        if let customDescription { return customDescription.key }
        let text = String(localized: category.resource)
        return category.isPredefined ? "AppIntent encountered the following predefined error: \(text)" : text
    }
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

/// Internal prebuilt error value exported for legacy unrecoverable error constants.
// GUESS: Opaque struct wrapping an AppIntentError category; conforms to Error, Equatable, Sendable.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public struct _PrebuiltAppIntentError: Error, Equatable, Sendable {
    let category: AppIntentError.Category

    init(_ category: AppIntentError.Category) {
        self.category = category
    }
}

/// Legacy namespace of prebuilt unrecoverable app intent errors.
// GUESS: Provides static prebuilt error values matching imported symbols.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public struct _UnrecoverableError: Sendable {
    public static var unknownError: _PrebuiltAppIntentError { _PrebuiltAppIntentError(.unknown) }
    public static var entityNotFound: _PrebuiltAppIntentError { _PrebuiltAppIntentError(.entityNotFound) }
    public static var actionNotAllowed: _PrebuiltAppIntentError { _PrebuiltAppIntentError(.notAllowed) }
}
