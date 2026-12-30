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

/// A singleton entity identified by a string identifier whose default query
/// fetches that single instance.
// The protocol signatures are read from the symbols applications import; not in Apple's public documentation.
// GUESS: availability matches AppEntity/EnumerableEntityQuery; Self.ID == String is inferred from
// `_UniqueEntityQuery.entities(for: [String])` mangling (SaySSG).
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol _UniqueEntity: AppEntity
    where Self.ID == String, Self.DefaultQuery: _UniqueEntityQuery {}

/// A query for a `_UniqueEntity` that fetches its single instance and derives
/// `allEntities()`, `suggestedEntities()`, and `entities(for:)` from `uniqueEntity()`.
// GUESS: availability matches EnumerableEntityQuery; Self.Result == [Self.Entity] is inferred from
// unconstrained PAAE extension manglings returning [Entity] (Say0D0QzG).
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol _UniqueEntityQuery: EnumerableEntityQuery
    where Self.Entity: _UniqueEntity, Self.Result == [Self.Entity] {
    /// Returns the unique entity managed by this query.
    func uniqueEntity() async throws -> Entity
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension _UniqueEntityQuery {
    /// Returns the unique entity as the complete list of entities.
    public func allEntities() async throws -> [Entity] {
        [try await uniqueEntity()]
    }

    /// Returns the unique entity as the suggested entities.
    public func suggestedEntities() async throws -> [Entity] {
        [try await uniqueEntity()]
    }

    /// Returns the unique entity when `identifiers` contains its `id`, or an
    /// empty array otherwise.
    // GUESS: matches EntityQuery.entities(for:) contract by filtering on `entity.id` and
    // returning [] immediately when `identifiers` is empty.
    public func entities(for identifiers: [String]) async throws -> [Entity] {
        guard !identifiers.isEmpty else {
            return []
        }
        let entity = try await uniqueEntity()
        return identifiers.contains(entity.id) ? [entity] : []
    }
}
