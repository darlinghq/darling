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

// Entities that can be copied or shared. Neither protocol has a documentation page: the members are those which the
// names that applications import show. Nothing in Darling copies or shares entities.

/// An entity that can be put on the pasteboard.
// GUESS: the availability.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol CopyableEntity: AppEntity {
    /// What is copied.
    var itemProvider: NSItemProvider { get }
}

/// A copyable entity that can also be shared.
// GUESS: the availability, and that Provider has no constraint beyond what the names show.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol ShareableEntity: CopyableEntity {
    /// What describes the sharing of entities.
    associatedtype Provider

    /// The description for the entities.
    static func configuration(from entities: [Self]) -> Provider
}
