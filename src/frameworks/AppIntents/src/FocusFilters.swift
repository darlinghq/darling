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

/// What an application tells the system about a Focus.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct FocusFilterAppContext {
    /// Selects the notifications that are shown during the Focus.
    public let notificationFilterPredicate: NSPredicate?

    /// What the identifiers of the content for the Focus begin with.
    public let targetContentIdentifierPrefix: String?

    /// A context with a filter for notifications.
    public init(notificationFilterPredicate: NSPredicate? = nil) {
        self.notificationFilterPredicate = notificationFilterPredicate
        targetContentIdentifierPrefix = nil
    }

    /// A context with a filter for notifications and a prefix.
    @available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
    public init(notificationFilterPredicate: NSPredicate? = nil, targetContentIdentifierPrefix: String? = nil) {
        self.notificationFilterPredicate = notificationFilterPredicate
        self.targetContentIdentifierPrefix = targetContentIdentifierPrefix
    }
}

/// The Focus that an application suggests filters for.
// The documentation lists no members. Nothing in Darling makes one.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct FocusFilterSuggestionContext {
}

/// An intent that adapts the application to a Focus.
// The documented static members current and invalidateFocusFilterAppContext() are not here: Darling has no Focus.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol SetFocusFilterIntent: AppIntent, InstanceDisplayRepresentable {
    /// What the system needs to know while the filter is in use.
    var appContext: FocusFilterAppContext { get }

    /// The filters to suggest for a Focus, the best one first.
    static func suggestedFocusFilters(for context: FocusFilterSuggestionContext) async -> [Self]
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension SetFocusFilterIntent {
    /// A context without a filter and without a prefix.
    // GUESS: the documentation says that there is a default, not what it is.
    public var appContext: FocusFilterAppContext { FocusFilterAppContext() }

    /// No filters.
    // GUESS: that there is a default is read from the names Mail imports. The documentation gives an empty array the
    // meaning that nothing is suggested.
    public static func suggestedFocusFilters(for context: FocusFilterSuggestionContext) async -> [Self] { [] }
}
