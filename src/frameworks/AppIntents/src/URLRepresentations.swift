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

/// A property whose value is found when it is asked for.
// The class and the protocol are not documented; DeferredProperty() makes them. The names are those Mail imports.
// GUESS: availability (that of DeferredProperty()), the requirements, and ValueType forwarding on
// _EntityDeferredPropertyValue.
@available(macOS 26.0, iOS 26.0, watchOS 26.0, tvOS 26.0, *)
public protocol _DeferredIntentValue: _IntentValue {
    associatedtype Entity
    associatedtype Value: _IntentValue
}

/// The value of an entity's property that is found when it is asked for.
@available(macOS 26.0, iOS 26.0, watchOS 26.0, tvOS 26.0, *)
public final class _EntityDeferredPropertyValue<Entity, Value: _IntentValue>: _DeferredIntentValue, @unchecked Sendable {
    public typealias ValueType = Value.ValueType
    public typealias UnwrappedType = Value.UnwrappedType
    public typealias Specification = Value.Specification
    public static var defaultResolverSpecification: Specification { Value.defaultResolverSpecification }

    private let get: (Entity) async throws -> Value

    /// A property with the function that finds its value.
    public init(get: @escaping (Entity) async throws -> Value) { self.get = get }
}

/// A type with a text form for URLs.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public protocol CustomURLRepresentationParameterConvertible {
    /// The text that stands for the value in a URL.
    var urlRepresentationParameter: String? { get async }
}

/// The URL of an entity, with key paths where the values of its properties go.
// Nothing in Darling makes the URL yet, so the text and the key paths are not kept.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public struct EntityURLRepresentation<Entity>: ExpressibleByStringInterpolation, Sendable where Entity: AppEntity {
    /// Collects the parts of the URL.
    public struct StringInterpolation: StringInterpolationProtocol {
        /// Placeholder tokens that can be interpolated into an entity URL representation.
        public enum Token: Hashable, Sendable {
            case id
        }

        /// Starts without parts.
        public init(literalCapacity: Int, interpolationCount: Int) {}

        /// Adds text.
        public mutating func appendLiteral(_ literal: String) {}

        /// Adds a token such as `.id`.
        public mutating func appendInterpolation(_ token: Token) {}

        /// Adds the value of an entity property.
        public mutating func appendInterpolation<Value, Path>(_ keyPath: Path)
            where Value: _IntentValue, Value: Sendable, Path: KeyPath<Entity, EntityProperty<Value>> {}

        /// Adds the value of a deferred property.
        @available(macOS 26.0, iOS 26.0, watchOS 26.0, tvOS 26.0, *)
        public mutating func appendInterpolation<Property, Path>(_ keyPath: Path)
            where Property: _DeferredIntentValue, Path: KeyPath<Entity, Property> {}
    }

    /// A URL that is the same for all entities.
    public init(_ value: String) {}

    /// A URL that is the same for all entities.
    public init(stringLiteral value: String) {}

    /// A URL with values of the entity.
    public init(stringInterpolation: StringInterpolation) {}
}

/// An entity that has a URL.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public protocol URLRepresentableEntity: AppEntity, CustomURLRepresentationParameterConvertible {
    /// The type of the URL.
    typealias URLRepresentation = EntityURLRepresentation<Self>

    /// The entity's URL.
    static var urlRepresentation: URLRepresentation { get }
}

@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
extension URLRepresentableEntity {
    /// The entity's identifier as text.
    // GUESS: that there is a default is read from the imports, not what it is.
    public var urlRepresentationParameter: String? { id.entityIdentifierString }
}

/// The URL of an intent, with key paths where parameter values go.
// Nothing in Darling materializes the URL yet, so the template parts are not kept.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public struct IntentURLRepresentation<Intent>: ExpressibleByStringInterpolation, Sendable where Intent: AppIntent {
    /// Collects the parts of an intent URL template.
    public struct StringInterpolation: StringInterpolationProtocol {
        /// Starts without parts.
        public init(literalCapacity: Int, interpolationCount: Int) {}

        /// Adds literal URL text.
        public mutating func appendLiteral(_ literal: String) {}

        /// Adds the value of an intent parameter.
        public mutating func appendInterpolation<Value, Path>(_ keyPath: Path)
            where Value: _IntentValue, Value: Sendable, Path: KeyPath<Intent, IntentParameter<Value>> {}
    }

    /// A URL that is always the same.
    public init(_ value: String) {}

    /// A URL that is always the same.
    public init(stringLiteral value: String) {}

    /// A URL interpolated with intent parameters.
    public init(stringInterpolation: StringInterpolation) {}

    init() {}
}

/// An intent that has a URL.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public protocol URLRepresentableIntent: AppIntent {
    /// The type of the URL.
    typealias URLRepresentation = IntentURLRepresentation<Self>

    /// The intent's URL.
    static var urlRepresentation: URLRepresentation { get }
}

@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
extension URLRepresentableIntent {
    /// Fails. Darling cannot open a URL-representable intent yet.
    public func perform() async throws -> Never { throw AppIntentError(kind: .unsupportedOnDevice) }
}

@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
extension URLRepresentableIntent where Self: OpenIntent, Self.Value: URLRepresentableEntity {
    /// The URL of the entity that is opened.
    public static var urlRepresentation: URLRepresentation { IntentURLRepresentation() }

    /// Fails. The documentation says that the application gets the URL of the entity to open; Darling cannot make that
    /// URL yet.
    public func perform() async throws -> Never { throw AppIntentError(kind: .unsupportedOnDevice) }
}
