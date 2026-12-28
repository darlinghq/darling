//
// This file is part of Darling.
//
// Copyright (C) 2026 Lubos Dolezel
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

// Public API of iOS, Mac Catalyst and tvOS 26, not of macOS. The version for macOS is here because Darling builds this
// module, which Mac Catalyst applications share, for macOS.

/// An intent that changes what a scene of the application shows, and names that content.
@available(macOS 26.0, iOS 26.0, tvOS 26.0, *)
public protocol TargetContentProvidingIntent: AppIntent {
    /// The string by which a scene says that it handles the intent.
    var contentIdentifier: String { get }
}

@available(macOS 26.0, iOS 26.0, tvOS 26.0, *)
extension TargetContentProvidingIntent {
    /// The name of the intent's type.
    // QUIRK: a nested type is named without the type around it. Tier 2 (black-box), macOS 26.7.3:
    // https://github.com/cristim/darling/actions/runs/52041648357, test appintents_uikit.
    public var contentIdentifier: String { String(describing: Self.self) }
}

// The two types below are not public API. Only their names and kinds are known, from the symbols applications import.
// They are here because declarations of _AppIntents_UIKit are written with them.

/// The application as the intents see it.
// GUESS: the versions of both types.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public class AppManager {
    init() {}
}

/// Stands for an intent whose parameters are not known yet.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct _AppIntentProjection<Intent> where Intent: AppIntent {
    // Only for _AppIntents_UIKit, which hands these out.
    @_spi(Darling)
    public init() {}
}
