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

/// A property that a query can compare, whatever its type.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public class EntityQueryPropertyDeclaration<Entity, ComparatorMappingType> {
    init() {}
}

/// A property that a query can compare, with the comparisons it offers.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public final class EntityQueryProperty<Entity, Subject, Property, PropertyType, ComparatorMappingType>:
    EntityQueryPropertyDeclaration<Entity, ComparatorMappingType>
    where Entity: AppEntity, Subject: AppEntity, Property: EntityProperty<PropertyType>, PropertyType: _IntentValue,
          PropertyType: Sendable {
    /// The comparisons that a property offers.
    public typealias QueryComparators =
        [AnyEntityQueryComparator<Entity, Subject, Property, PropertyType, ComparatorMappingType>]

    let keyPath: KeyPath<Subject, Property>
    let entityProvider: (Entity) -> Subject
    let comparators: QueryComparators

    /// A property of another entity, which the closure finds.
    public init(
        _ keyPath: KeyPath<Subject, Property>, entityProvider: @escaping (Entity) -> Subject,
        @EntityQueryComparatorsBuilder<Entity, Subject, Property, PropertyType, ComparatorMappingType>
        comparators: () -> QueryComparators
    ) {
        self.keyPath = keyPath
        self.entityProvider = entityProvider
        self.comparators = comparators()
        super.init()
    }

    /// A property of the entity that is searched for.
    public convenience init(
        _ keyPath: KeyPath<Subject, Property>,
        @EntityQueryComparatorsBuilder<Entity, Entity, Property, PropertyType, ComparatorMappingType>
        comparators: () -> QueryComparators
    ) where Entity == Subject {
        self.init(keyPath, entityProvider: { $0 }, comparators: comparators)
    }
}

/// Builds the list of properties that a query can compare.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
@resultBuilder
public enum EntityQueryPropertiesBuilder<Entity, ComparatorMappingType> where Entity: AppEntity {
    /// All the properties.
    public static func buildBlock(_ components: EntityQueryPropertyDeclaration<Entity, ComparatorMappingType>...)
        -> [EntityQueryPropertyDeclaration<Entity, ComparatorMappingType>] { components }

    /// One property.
    public static func buildExpression(_ expression: EntityQueryPropertyDeclaration<Entity, ComparatorMappingType>)
        -> EntityQueryPropertyDeclaration<Entity, ComparatorMappingType> { expression }
}

/// The properties that a query can compare.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct EntityQueryProperties<Entity, ComparatorMappingType> where Entity: AppEntity {
    let properties: [EntityQueryPropertyDeclaration<Entity, ComparatorMappingType>]

    /// Lists the properties.
    public init(@EntityQueryPropertiesBuilder<Entity, ComparatorMappingType>
                properties: () -> [EntityQueryPropertyDeclaration<Entity, ComparatorMappingType>]) {
        self.properties = properties()
    }

    /// The property at the index.
    public subscript(index: Int) -> EntityQueryPropertyDeclaration<Entity, ComparatorMappingType> { properties[index] }
}
