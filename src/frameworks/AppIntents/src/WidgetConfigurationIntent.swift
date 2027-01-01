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

/// An interface for configuring a WidgetKit widget.
@available(macOS 14.0, iOS 17.0, watchOS 10.0, *)
@available(tvOS, unavailable)
public protocol WidgetConfigurationIntent: AppIntent {
    /// The result of the perform() that an intent without its own gets: there is none.
    associatedtype NeverResult where NeverResult == Never
}

@available(macOS 14.0, iOS 17.0, watchOS 10.0, *)
@available(tvOS, unavailable)
extension WidgetConfigurationIntent {
    /// Throws: an intent that only configures a widget has no action.
    // GUESS: the documentation says that such an intent needs no perform(), not what the default does. It cannot
    // return, and the documented default for the intents that configure controls throws; so does this one.
    public func perform() async throws -> NeverResult {
        throw AppIntentError.Unrecoverable.notAllowed
    }
}

// Without this, an intent that also opens an item does not conform: both protocols have a default. It is compiled into
// the caller, as the framework that applications know exports no such function.
@available(macOS 14.0, iOS 17.0, watchOS 10.0, *)
@available(tvOS, unavailable)
extension WidgetConfigurationIntent where Self: OpenIntent {
    /// Throws, as the default of an intent that configures a widget does.
    @_alwaysEmitIntoClient
    public func perform() async throws -> NeverResult {
        throw AppIntentError.Unrecoverable.notAllowed
    }
}
