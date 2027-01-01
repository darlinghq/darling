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

/// Names one instance of an app entity: its type and its identifier as a string.
// The documented init?(activityIdentifier:) is not here: the format of such a string is not documented.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct EntityIdentifier: Hashable, Sendable, CustomStringConvertible {
    /// The most characters that an identifier should have.
    // Recorded: the number, and that nothing enforces it. Apple's documentation says that longer identifiers are
    // truncated, but macOS 26.7.3 keeps them whole: https://github.com/cristim/darling/actions/runs/51994315170
    public static let valueMaximumLength: Int = 4096

    /// The type of the entity.
    public let entityType: any AppEntity.Type

    /// The entity's identifier as a string.
    public let identifier: String

    /// Names an entity.
    public init<Entity>(for entity: Entity) where Entity: AppEntity {
        self.init(for: Entity.self, identifier: entity.id)
    }

    /// Names the entity of the given type that has the given identifier.
    public init<Entity>(for entityType: Entity.Type, identifier: Entity.ID) where Entity: AppEntity {
        self.entityType = entityType
        self.identifier = identifier.entityIdentifierString
    }

    /// Whether two identifiers have the same entity type and the same string.
    public static func == (lhs: EntityIdentifier, rhs: EntityIdentifier) -> Bool {
        return ObjectIdentifier(lhs.entityType) == ObjectIdentifier(rhs.entityType) && lhs.identifier == rhs.identifier
    }

    /// Hashes the entity type and the string.
    public func hash(into hasher: inout Hasher) {
        hasher.combine(ObjectIdentifier(entityType))
        hasher.combine(identifier)
    }

    /// The type's identifier and the entity's.
    // GUESS: the text is not documented.
    public var description: String { "\(entityType.persistentIdentifier)/\(identifier)" }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension EntityIdentifier: _IntentValue {
    /// No other type is converted to an identifier.
    public static var defaultResolverSpecification: EmptyResolverSpecification<EntityIdentifier> {
        EmptyResolverSpecification()
    }
}
