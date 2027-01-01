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

// GUESS: _IntentTarget and _AllowedTargetsProvidingV1 are undocumented SPI known only from imported
// symbols; availability, Hashable/Sendable conformances, and internal representation are inferred.

/// Execution target descriptor for an intent.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public struct _IntentTarget: Hashable, Sendable {
    private let rawValue: String

    private init(rawValue: String) {
        self.rawValue = rawValue
    }

    /// The primary application target.
    public static var main: _IntentTarget { _IntentTarget(rawValue: "main") }
}

/// Protocol adopted by intents that declare which execution targets may run them.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public protocol _AllowedTargetsProvidingV1 {
    static var _allowedTargets: [_IntentTarget] { get }
}
