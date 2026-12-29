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

/// A type that a parameter or a property of an intent or an entity can have.
// The protocol has no documentation page. The associated types and the property are those which the documented types
// that conform to it list (EntityIdentifier, IntentPerson).
// GUESS: the constraints on the associated types, and Self as the default of the first two, which is what those types
// document for themselves.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol _IntentValue {
    /// The type of the value that is passed.
    associatedtype ValueType: _IntentValue = Self

    /// The type of the value when it is not optional.
    associatedtype UnwrappedType: _IntentValue = Self

    /// The type of the list of resolvers.
    associatedtype Specification: ResolverSpecification

    /// The resolvers that are used when a parameter does not name its own.
    static var defaultResolverSpecification: Specification { get }
}

/// A value that is a list of values.
// Not documented: the name is in the constraints of an initializer that applications import (ContainsComparator).
// GUESS: that arrays are the only such values.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol _SequenceIntentValue: _IntentValue {
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension Array: _SequenceIntentValue where Element: _IntentValue {
}

/// A type that can represent itself as one of several underlying intent value types (used by `@UnionValue`).
// GUESS: availability matches macOS 15 / iOS 18 union value parameters; protocol requirements match imported descriptors.
@available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
public protocol _IntentValueRepresentable: _IntentValue {
    static var allIntentValueTypes: [any _IntentValue.Type] { get }
    var asIntentValue: any _IntentValue { get }
}

/// Converts a value of one type to another.
// Nothing in Darling resolves values.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol Resolver: Hashable, Sendable {
    /// The type that is converted.
    associatedtype Input: _IntentValue

    /// The type that comes out.
    associatedtype Output: _IntentValue

    /// Converts a value, or gives nil if it cannot be converted.
    func resolve(from input: Input, context: IntentParameterContext<Output>) async throws -> Output?
}

/// What is known about the parameter whose value is resolved. Darling resolves none, so it holds nothing.
// The documented type also requires Value: Sendable, which Resolver.Output does not have to be here.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct IntentParameterContext<Value>: Sendable where Value: _IntentValue {
}

/// A list of resolvers with a common output type.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol ResolverSpecification: Hashable, Sendable, Sequence where Self.Element == any Resolver {
    /// The type that the resolvers give.
    associatedtype Output: _IntentValue
}

/// A list without resolvers, for a type that nothing is converted to.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct EmptyResolverSpecification<Value>: ResolverSpecification where Value: _IntentValue {
    /// The type that nothing is converted to.
    public typealias Output = Value

    /// Makes the empty list.
    public init() {}

    /// Iterates over no resolvers.
    public func makeIterator() -> EmptyCollection<any Resolver>.Iterator { EmptyCollection.Iterator() }
}

/// A type of an application's own that intents can use as a value.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol AppValue: PersistentlyIdentifiable, TypeDisplayRepresentable, _IntentValue, Sendable {
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension PersistentlyIdentifiable {
    /// The type's name.
    // GUESS: the documentation shows types that do not give an identifier, but not the default they get.
    public static var persistentIdentifier: String { String(describing: Self.self) }
}
