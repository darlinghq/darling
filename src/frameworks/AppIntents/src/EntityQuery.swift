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

// Queries for entities. Nothing in Darling runs a query by itself.

/// A list of values that options are offered from.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol ResultsCollection<Result> {
    /// The type of one result.
    associatedtype Result: _IntentValue
    /// All values.
    var items: [Result.ValueType] { get }
    /// The text above the list.
    var promptLabel: LocalizedStringResource? { get }
    /// Whether the list has an alphabetical index.
    var usesIndexedCollation: Bool { get }
    /// The collection without results.
    static var empty: Self { get }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension Array: ResultsCollection where Element: _IntentValue {
    /// An element of the array.
    public typealias Result = Element

    /// The elements.
    // GUESS: an element that is its own value type, as an entity is, is its own item; no other element is listed.
    public var items: [Element.ValueType] { compactMap { $0 as? Element.ValueType } }
    /// An array has no text.
    // GUESS: not documented for an array.
    public var promptLabel: LocalizedStringResource? { nil }
    /// An array has no index.
    // GUESS: not documented for an array.
    public var usesIndexedCollation: Bool { false }
    /// The empty array.
    public static var empty: [Element] { [] }
}

/// Offers the values a parameter can take.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol DynamicOptionsProvider: _SupportsAppDependencies {
    /// The type of the collection of values.
    associatedtype Result: ResultsCollection
    /// The type of the value for a parameter that has none.
    associatedtype DefaultValue: _IntentValue = Result.Result where DefaultValue.ValueType == Result.Result.ValueType

    /// Returns the values.
    func results() async throws -> Result
    /// Returns the value for a parameter that has none, if there is one.
    func defaultResult() async -> DefaultValue?
    /// Whether the values are used to resolve a parameter.
    // The signature is not in Apple's documentation; it is read from the names applications import.
    static var useForParameterResolution: Bool { get }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension DynamicOptionsProvider {
    /// No value.
    // GUESS: the default is not documented.
    public func defaultResult() async -> DefaultValue? { nil }

    /// Not used.
    // GUESS: the default is not documented.
    public static var useForParameterResolution: Bool { false }
}

/// Looks up entities by identifier and suggests some.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol EntityQuery: DynamicOptionsProvider, PersistentlyIdentifiable, Sendable {
    /// The type of the entities.
    associatedtype Entity: AppEntity = Result.Result.ValueType where Entity == Result.Result
    /// The type of the collection of suggestions.
    associatedtype Result = [Entity]

    /// Makes the query.
    init()
    /// Finds the entities with the given identifiers; one that is not found is left out.
    func entities(for identifiers: [Entity.ID]) async throws -> [Entity]
    /// Returns the entities to offer first.
    func suggestedEntities() async throws -> Result
    /// Returns what to show for the entities with the given identifiers.
    // The signature is not in Apple's documentation; it is read from the names applications import.
    func displayRepresentations(for identifiers: [Entity.ID], requestedComponents: DisplayRepresentation.Components)
        async throws -> [Entity.ID: DisplayRepresentation]
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension EntityQuery {
    /// No entities.
    // GUESS (the three defaults): a query that does not answer itself suggests nothing, offers what it suggests, and
    // shows the entities it finds.
    public func suggestedEntities() async throws -> Result { Result.empty }

    /// The suggested entities.
    public func results() async throws -> Result { try await suggestedEntities() }

    /// The representations of the entities that are found.
    public func displayRepresentations(for identifiers: [Entity.ID], requestedComponents: DisplayRepresentation.Components)
        async throws -> [Entity.ID: DisplayRepresentation] {
        var representations: [Entity.ID: DisplayRepresentation] = [:]
        for entity in try await entities(for: identifiers) {
            representations[entity.id] = await entity.displayRepresentation(with: requestedComponents)
        }
        return representations
    }
}

/// A query that can enumerate all entities of its type.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol EnumerableEntityQuery: EntityQuery {
    /// Returns every entity of the query's type.
    func allEntities() async throws -> Result

    /// Optional description for the automatically generated Find intent.
    static var findIntentDescription: IntentDescription? { get }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension EnumerableEntityQuery {
    /// Returns all entities as suggestions by default.
    public func suggestedEntities() async throws -> Result { try await allEntities() }

    // GUESS: nil when no custom Find intent description is supplied.
    public static var findIntentDescription: IntentDescription? { nil }
}
