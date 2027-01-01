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

/// A type of an application's own that the system can name, show and look up.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol AppEntity: AppValue, DisplayRepresentable, Identifiable
    where Self == Self.ValueType, Self.ID: EntityIdentifierConvertible, Self.ID: Sendable {
    /// The type of the query that finds entities of this type.
    associatedtype DefaultQuery: EntityQuery where ValueType == DefaultQuery.Entity

    /// The query that finds entities of this type.
    static var defaultQuery: DefaultQuery { get }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension AppEntity {
    /// No other type is converted to an entity.
    public static var defaultResolverSpecification: EmptyResolverSpecification<Self> { EmptyResolverSpecification() }

    /// The entity's type and identifier.
    // GUESS: not documented; the name and the type are those Tips imports.
    public var fullyQualifiedIdentifier: EntityIdentifier { EntityIdentifier(for: self) }
}
