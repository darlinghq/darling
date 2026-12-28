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

// Intents that adopt a behavior of the system. Nothing in Darling runs intents, so adopting one has no effect.

/// An intent that plays audio.
@available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
public protocol AudioPlaybackIntent: SystemIntent {
}

/// An intent that records audio.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public protocol AudioRecordingIntent: SystemIntent {
}

/// An intent that sets a value.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public protocol SetValueIntent<ValueType>: AppIntent {
    /// The type of the value.
    associatedtype ValueType: _IntentValue

    /// The value to set.
    var value: ValueType { get set }
}

/// An intent that searches the application for a phrase.
// The protocol has no documentation page. GUESS: the availability, and that it has no other requirements or defaults
// than the names which applications import show.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol SearchIntent: SystemIntent {
    /// What to search for.
    var searchPhrase: String { get set }
}

/// An intent that replaces a custom SiriKit intent.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol CustomIntentMigratedAppIntent: AppIntent {
    /// The name of the class of the SiriKit intent.
    static var intentClassName: String { get }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension CustomIntentMigratedAppIntent {
    // GUESS: the documentation does not give this default. The class's name is what existing shortcuts and donations
    // know the intent by.
    public static var persistentIdentifier: String { intentClassName }
}
