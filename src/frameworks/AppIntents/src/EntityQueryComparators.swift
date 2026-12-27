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

// The comparisons that a property query offers. The system calls the closure of the one that was chosen, with the value
// to compare with; nothing in Darling runs queries, so the closures are kept and never called. The initializers with
// resolvers are not here yet.

/// A comparison of a property with a value, which it turns into something that the query understands.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public class EntityQueryComparator<Property, PropertyType, InputType, ComparatorMappingType>
    where Property: EntityProperty<PropertyType>, PropertyType: _IntentValue, PropertyType: Sendable,
          InputType: _IntentValue {
    // What the system would call: with one value, or with the two ends of a range.
    enum Transform {
        case value((InputType) -> ComparatorMappingType)
        case range((InputType, InputType) -> ComparatorMappingType)
    }

    let transform: Transform

    init(mappingTransform: @escaping (InputType) -> ComparatorMappingType) {
        transform = .value(mappingTransform)
    }

    init(rangeTransform: @escaping (InputType, InputType) -> ComparatorMappingType) {
        transform = .range(rangeTransform)
    }
}

/// Whether a property has the value.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public final class EqualToComparator<Property, PropertyType, ComparatorMappingType>:
    EntityQueryComparator<Property, PropertyType, PropertyType, ComparatorMappingType>
    where Property: EntityProperty<PropertyType>, PropertyType: _IntentValue, PropertyType: Equatable,
          PropertyType: Sendable {
    /// Offers the comparison.
    public override init(mappingTransform: @escaping (PropertyType) -> ComparatorMappingType) {
        super.init(mappingTransform: mappingTransform)
    }
}

/// Whether a property does not have the value.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public final class NotEqualToComparator<Property, PropertyType, ComparatorMappingType>:
    EntityQueryComparator<Property, PropertyType, PropertyType, ComparatorMappingType>
    where Property: EntityProperty<PropertyType>, PropertyType: _IntentValue, PropertyType: Equatable,
          PropertyType: Sendable {
    /// Offers the comparison.
    public override init(mappingTransform: @escaping (PropertyType) -> ComparatorMappingType) {
        super.init(mappingTransform: mappingTransform)
    }
}

/// Whether a property is less than the value.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public final class LessThanComparator<Property, PropertyType, ComparatorMappingType>:
    EntityQueryComparator<Property, PropertyType, PropertyType.UnwrappedType, ComparatorMappingType>
    where Property: EntityProperty<PropertyType>, PropertyType: _IntentValue, PropertyType: Sendable,
          PropertyType.UnwrappedType: Comparable {
    /// Offers the comparison.
    public override init(mappingTransform: @escaping (PropertyType.UnwrappedType) -> ComparatorMappingType) {
        super.init(mappingTransform: mappingTransform)
    }
}

/// Whether a property is at most the value.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public final class LessThanOrEqualToComparator<Property, PropertyType, ComparatorMappingType>:
    EntityQueryComparator<Property, PropertyType, PropertyType.UnwrappedType, ComparatorMappingType>
    where Property: EntityProperty<PropertyType>, PropertyType: _IntentValue, PropertyType: Sendable,
          PropertyType.UnwrappedType: Comparable {
    /// Offers the comparison.
    public override init(mappingTransform: @escaping (PropertyType.UnwrappedType) -> ComparatorMappingType) {
        super.init(mappingTransform: mappingTransform)
    }
}

/// Whether a property is greater than the value.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public final class GreaterThanComparator<Property, PropertyType, ComparatorMappingType>:
    EntityQueryComparator<Property, PropertyType, PropertyType.UnwrappedType, ComparatorMappingType>
    where Property: EntityProperty<PropertyType>, PropertyType: _IntentValue, PropertyType: Sendable,
          PropertyType.UnwrappedType: Comparable {
    /// Offers the comparison.
    public override init(mappingTransform: @escaping (PropertyType.UnwrappedType) -> ComparatorMappingType) {
        super.init(mappingTransform: mappingTransform)
    }
}

/// Whether a property is at least the value.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public final class GreaterThanOrEqualToComparator<Property, PropertyType, ComparatorMappingType>:
    EntityQueryComparator<Property, PropertyType, PropertyType.UnwrappedType, ComparatorMappingType>
    where Property: EntityProperty<PropertyType>, PropertyType: _IntentValue, PropertyType: Sendable,
          PropertyType.UnwrappedType: Comparable {
    /// Offers the comparison.
    public override init(mappingTransform: @escaping (PropertyType.UnwrappedType) -> ComparatorMappingType) {
        super.init(mappingTransform: mappingTransform)
    }
}

/// Whether a property is between two values.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public final class IsBetweenComparator<Property, PropertyType, InputType, ComparatorMappingType>:
    EntityQueryComparator<Property, PropertyType, InputType, ComparatorMappingType>
    where Property: EntityProperty<PropertyType>, PropertyType: _IntentValue, PropertyType: Sendable,
          InputType: Comparable, InputType == PropertyType.UnwrappedType {
    /// Offers the comparison.
    public init(mappingTransform: @escaping (InputType, InputType) -> ComparatorMappingType) {
        super.init(rangeTransform: mappingTransform)
    }
}

/// Whether a property contains the value.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public final class ContainsComparator<Property, PropertyType, InputType, ComparatorMappingType>:
    EntityQueryComparator<Property, PropertyType, InputType, ComparatorMappingType>
    where Property: EntityProperty<PropertyType>, PropertyType: _IntentValue, PropertyType: Sendable,
          InputType: _IntentValue {
    /// Offers the comparison for text.
    public init(mappingTransform: @escaping (InputType) -> ComparatorMappingType)
        where Property: EntityProperty<String>, PropertyType == String, InputType == String {
        super.init(mappingTransform: mappingTransform)
    }

    /// Offers the comparison for optional text.
    public init(mappingTransform: @escaping (InputType) -> ComparatorMappingType)
        where PropertyType: ExpressibleByNilLiteral, InputType == String, PropertyType.UnwrappedType == String {
        super.init(mappingTransform: mappingTransform)
    }

    /// Offers the comparison for attributed text.
    public init(mappingTransform: @escaping (InputType) -> ComparatorMappingType)
        where Property: EntityProperty<AttributedString>, PropertyType == AttributedString,
              InputType == AttributedString {
        super.init(mappingTransform: mappingTransform)
    }

    /// Offers the comparison for optional attributed text.
    public init(mappingTransform: @escaping (InputType) -> ComparatorMappingType)
        where PropertyType: ExpressibleByNilLiteral, InputType == AttributedString,
              PropertyType.UnwrappedType == AttributedString {
        super.init(mappingTransform: mappingTransform)
    }

    /// Offers the comparison for a list, with one of its elements.
    public init(mappingTransform: @escaping (InputType) -> ComparatorMappingType)
        where PropertyType: _SequenceIntentValue, PropertyType: Sequence, InputType: Equatable,
              InputType == PropertyType.Element {
        super.init(mappingTransform: mappingTransform)
    }
}

/// Any comparison that a property of the type can have.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct AnyEntityQueryComparator<Entity, Subject, Property, PropertyType, ComparatorMappingType>
    where Property: EntityProperty<PropertyType>, PropertyType: _IntentValue, PropertyType: Sendable {
    let comparator: AnyObject
}

/// Builds the list of comparisons for a property.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
@resultBuilder
public enum EntityQueryComparatorsBuilder<Entity, Subject, Property, PropertyType, ComparatorMappingType>
    where Entity: AppEntity, Subject: AppEntity, Property: EntityProperty<PropertyType>, PropertyType: _IntentValue,
          PropertyType: Sendable {
    /// All the comparisons.
    public static func buildBlock(
        _ components: AnyEntityQueryComparator<Entity, Subject, Property, PropertyType, ComparatorMappingType>...
    ) -> [AnyEntityQueryComparator<Entity, Subject, Property, PropertyType, ComparatorMappingType>] { components }

    /// A comparison with a value of the property's type.
    public static func buildExpression(
        _ expression: EntityQueryComparator<Property, PropertyType, PropertyType, ComparatorMappingType>
    ) -> AnyEntityQueryComparator<Entity, Subject, Property, PropertyType, ComparatorMappingType> {
        AnyEntityQueryComparator(comparator: expression)
    }

    /// A comparison of an optional property with a value.
    public static func buildExpression(
        _ expression: EntityQueryComparator<Property, PropertyType, PropertyType.UnwrappedType, ComparatorMappingType>
    ) -> AnyEntityQueryComparator<Entity, Subject, Property, PropertyType, ComparatorMappingType>
        where PropertyType: ExpressibleByNilLiteral {
        AnyEntityQueryComparator(comparator: expression)
    }

    /// A comparison with something that the property may contain.
    public static func buildExpression<InputType>(
        _ expression: ContainsComparator<Property, PropertyType, InputType, ComparatorMappingType>
    ) -> AnyEntityQueryComparator<Entity, Subject, Property, PropertyType, ComparatorMappingType>
        where InputType: _IntentValue {
        AnyEntityQueryComparator(comparator: expression)
    }
}
