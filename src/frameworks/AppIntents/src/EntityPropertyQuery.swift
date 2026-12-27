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

/// A property that results can be sorted by.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct EntityQuerySortableByProperty<Entity> where Entity: AppEntity {
    let keyPath: PartialKeyPath<Entity>

    /// The property at the key path.
    public init<Property>(_ keyPath: KeyPath<Entity, Property>) where Property: AnyIntentValue {
        self.keyPath = keyPath
    }
}

/// Builds the list of properties that results can be sorted by.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
@resultBuilder
public enum EntityQuerySortingOptionsBuilder<Entity> where Entity: AppEntity {
    /// All the properties.
    public static func buildBlock(_ components: EntityQuerySortableByProperty<Entity>...)
        -> [EntityQuerySortableByProperty<Entity>] { components }

    /// One property.
    public static func buildExpression(_ expression: EntityQuerySortableByProperty<Entity>)
        -> EntityQuerySortableByProperty<Entity> { expression }
}

/// The properties that results can be sorted by.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct EntityQuerySortingOptions<Entity> where Entity: AppEntity {
    let content: [EntityQuerySortableByProperty<Entity>]

    /// No property.
    public init() { content = [] }

    /// Lists the properties.
    public init(@EntityQuerySortingOptionsBuilder<Entity> content: () -> [EntityQuerySortableByProperty<Entity>]) {
        self.content = content()
    }

    /// The property at the index.
    public subscript(index: Int) -> EntityQuerySortableByProperty<Entity> { content[index] }
}

/// The property that results are sorted by, and the order.
// The query gets it from the system; there is no documented initializer.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct EntityQuerySort<Entity> where Entity: AppEntity {
    /// The order of the results.
    // Recorded: the order of the cases, which is part of a frozen type's layout. It is not documented; ascending is 0
    // and descending is 1 in a test compiled with Apple's SDK (macOS 26.7.3).
    @frozen
    public enum Ordering: Hashable, Sendable {
        /// The smallest first.
        case ascending
        /// The largest first.
        case descending
    }

    /// The property.
    public let by: PartialKeyPath<Entity>

    /// The order.
    public let order: Ordering
}

/// How the comparisons of a query are combined.
// Recorded: the order of the cases, which is part of a frozen type's layout. It is not documented; and is 0 and or is 1
// in a test compiled with Apple's SDK (macOS 26.7.3).
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
@frozen
public enum EntityQueryComparatorMode: Hashable, Sendable {
    /// All of them hold.
    case and
    /// At least one holds.
    case or
}

/// A query that finds entities by text, such as their name.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol EntityStringQuery: EntityQuery {
    /// Finds the entities that match the text.
    func entities(matching string: String) async throws -> Result
}

/// A query that finds entities by their properties.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol EntityPropertyQuery: EntityQuery {
    /// What the comparisons of the query give.
    associatedtype ComparatorMappingType

    /// The type of the list of properties.
    typealias QueryProperties = EntityQueryProperties<Entity, ComparatorMappingType>
    /// A property that the query can compare.
    typealias Property = EntityQueryProperty
    /// The type of the list of properties to sort by.
    typealias SortingOptions = EntityQuerySortingOptions<Entity>
    /// A property that results can be sorted by.
    typealias SortableBy = EntityQuerySortableByProperty<Entity>
    /// The property that results are sorted by.
    typealias Sort = EntityQuerySort
    /// How the comparisons are combined.
    typealias ComparatorMode = EntityQueryComparatorMode

    /// The properties that the query can compare.
    static var properties: QueryProperties { get }

    /// The properties that results can be sorted by.
    static var sortingOptions: SortingOptions { get }

    /// The description of the action that runs the query.
    @available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
    static var findIntentDescription: IntentDescription? { get }

    /// Finds the entities for which the comparisons hold.
    func entities(matching comparators: [ComparatorMappingType], mode: ComparatorMode,
                  sortedBy: [EntityQuerySort<Entity>], limit: Int?) async throws -> Result
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension EntityPropertyQuery {
    /// No description.
    // Recorded: the default is not documented; it is nil on macOS 26.7.3, in the test of queries:
    // https://github.com/cristim/darling/actions/runs/51993251089
    @available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
    public static var findIntentDescription: IntentDescription? { nil }
}
