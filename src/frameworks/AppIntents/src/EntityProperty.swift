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

/// A property of an entity that the system can read.
// Not here yet: the initializers with a getter, an identifier or an indexing key, and the
// conformances to Codable and CustomStringConvertible.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
@propertyWrapper
public final class EntityProperty<Value>: AnyIntentValue, Sendable where Value: _IntentValue, Value: Sendable {
    /// The name that people see.
    public let title: LocalizedStringResource

    private let storage = ValueStorage<Value>()

    // GUESS: a property without a title has an empty one.
    init(named title: LocalizedStringResource?) { self.title = title ?? "" }

    /// Whether the property can be without a value.
    public var isOptional: Bool { Value.self is any ExpressibleByNilLiteral.Type }

    /// The property's value.
    public var wrappedValue: Value {
        get { storage.value }
        set { storage.value = newValue }
    }

    /// The property itself.
    public var projectedValue: EntityProperty<Value> { self }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension EntityProperty where Value.ValueType == String {
    /// A property with a title.
    public convenience init(title: LocalizedStringResource) { self.init(named: title) }

    /// A property without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init() { self.init(named: nil) }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension EntityProperty where Value.ValueType == Int {
    /// A property with a title.
    public convenience init(title: LocalizedStringResource) { self.init(named: title) }

    /// A property without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init() { self.init(named: nil) }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension EntityProperty where Value.ValueType == Double {
    /// A property with a title.
    public convenience init(title: LocalizedStringResource) { self.init(named: title) }

    /// A property without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init() { self.init(named: nil) }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension EntityProperty where Value.ValueType == Bool {
    /// A property with a title.
    public convenience init(title: LocalizedStringResource) { self.init(named: title) }

    /// A property without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init() { self.init(named: nil) }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension EntityProperty where Value.ValueType == IntentPerson {
    /// A property with a title.
    public convenience init(title: LocalizedStringResource) { self.init(named: title) }

    /// A property without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init() { self.init(named: nil) }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension EntityProperty where Value.ValueType == Date {
    /// A property with a title.
    public convenience init(title: LocalizedStringResource) { self.init(named: title) }

    /// A property without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init() { self.init(named: nil) }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension EntityProperty where Value.ValueType == AttributedString {
    /// A property with a title.
    public convenience init(title: LocalizedStringResource) { self.init(named: title) }

    /// A property without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init() { self.init(named: nil) }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension EntityProperty where Value.ValueType == IntentFile {
    /// A property with a title.
    public convenience init(title: LocalizedStringResource) { self.init(named: title) }

    /// A property without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init() { self.init(named: nil) }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension EntityProperty where Value.ValueType: AppEnum {
    /// A property with a title.
    public convenience init(title: LocalizedStringResource) { self.init(named: title) }

    /// A property without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init() { self.init(named: nil) }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension EntityProperty where Value.ValueType: AppEntity {
    /// A property with a title.
    public convenience init(title: LocalizedStringResource) { self.init(named: title) }

    /// A property without a title.
    @available(macOS 15.0, iOS 18.0, watchOS 11.0, tvOS 18.0, *)
    public convenience init() { self.init(named: nil) }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension AppEntity {
    /// A property of the entity.
    public typealias Property = EntityProperty
}
