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

// The standard types that a parameter or a property can have. The documentation gives the associated types.
// GUESS (String, Int, Double, Bool): it hides which resolvers they have. Nothing in Darling resolves values, so there
// are none.

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension String: _IntentValue {
    /// The resolvers for the type.
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<String>() }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension Int: _IntentValue {
    /// The resolvers for the type.
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<Int>() }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension Double: _IntentValue {
    /// The resolvers for the type.
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<Double>() }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension Bool: _IntentValue {
    /// The resolvers for the type.
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<Bool>() }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension Date: _IntentValue {
    /// The resolvers for the type.
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<Date>() }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension URL: _IntentValue {
    /// The resolvers for the type.
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<URL>() }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension AttributedString: _IntentValue {
    /// The resolvers for the type.
    public static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<AttributedString>() }
}

// GUESS: Measurement's built-in resolvers are omitted because Darling does not resolve values.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension Measurement: _IntentValue {
    /// The resolvers for the type.
    public static var defaultResolverSpecification: some ResolverSpecification {
        EmptyResolverSpecification<Measurement<UnitType>>()
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension Never: _IntentValue {
    /// No other type is converted to Never.
    public static var defaultResolverSpecification: EmptyResolverSpecification<Never> { EmptyResolverSpecification() }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension Array: _IntentValue where Element: _IntentValue {
    /// The type of an element.
    public typealias ValueType = Element

    /// No other type is converted to an array.
    public static var defaultResolverSpecification: EmptyResolverSpecification<[Element]> {
        EmptyResolverSpecification()
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension Set: _IntentValue where Element: _IntentValue {
    /// The type of an element.
    public typealias ValueType = Element

    /// No other type is converted to a set.
    public static var defaultResolverSpecification: EmptyResolverSpecification<Set<Element>> {
        EmptyResolverSpecification()
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension Optional: _IntentValue where Wrapped: _IntentValue {
    /// The value type of the wrapped type.
    public typealias ValueType = Wrapped.ValueType

    /// The wrapped type.
    public typealias UnwrappedType = Wrapped.UnwrappedType

    /// The resolvers of the wrapped type.
    public static var defaultResolverSpecification: Wrapped.UnwrappedType.Specification {
        Wrapped.UnwrappedType.defaultResolverSpecification
    }
}
