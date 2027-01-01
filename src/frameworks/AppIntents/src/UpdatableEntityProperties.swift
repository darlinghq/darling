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

// Deferred and updatable entity property APIs plus generated dialog builder types.
// These underscored symbols are undocumented SPI; their names, generic layouts, and constraints
// are derived from symbol demand analysis.
// GUESS: availability of the property API (that of DeferredProperty(), whose values it takes), runtime storage
// behavior, and default empty/fallback dialog construction.

// A property holds its getter in the deferred value that is its value.
@available(macOS 26.0, iOS 26.0, watchOS 26.0, tvOS 26.0, *)
private func deferredValue<Value: _DeferredIntentValue>(
    _ get: @escaping (Value.Entity) async throws -> Value.Value
) -> Value {
    // _DeferredIntentValue says nothing about how to make one. Another conformance than ours would lose the getter,
    // so stop here rather than when the property is read.
    guard let value = _EntityDeferredPropertyValue<Value.Entity, Value.Value>(get: get) as? Value else {
        fatalError("AppIntents: \(Value.self) cannot keep a getter, only _EntityDeferredPropertyValue can")
    }
    return value
}

@available(macOS 26.0, iOS 26.0, watchOS 26.0, tvOS 26.0, *)
extension EntityProperty where Value: _DeferredIntentValue {
    /// A property with a title. Reading it gives the deferred value, which has no way yet to run its getter.
    public convenience init(
        title: LocalizedStringResource,
        _get: @escaping (Value.Entity) async throws -> Value.Value
    ) {
        self.init(named: title)
        wrappedValue = deferredValue(_get)
    }
}

/// Marker protocol for updatable entity property references bound to an entity and value type.
@available(macOS 26.0, iOS 26.0, watchOS 26.0, tvOS 26.0, *)
public protocol _IntentUpdatableEntityPropertyRepresentable: Sendable {
    associatedtype Entity: AppEntity
    associatedtype Value: _IntentValue, Sendable
}

/// An intent that updates a single updatable property on an entity.
@available(macOS 26.0, iOS 26.0, watchOS 26.0, tvOS 26.0, *)
public protocol _EntityPropertyUpdatingIntent: AppIntent {
    associatedtype PropertyReference: _IntentUpdatableEntityPropertyRepresentable

    var entity: PropertyReference.Entity { get set }
    var property: PropertyReference.Value.ValueType { get set }
    static var binding: KeyPath<PropertyReference.Entity, PropertyReference> { get }
}

/// An entity property with an updating intent. Its setter can be run; reading it gives the deferred value, which has
/// no way yet to run its getter.
@available(macOS 26.0, iOS 26.0, watchOS 26.0, tvOS 26.0, *)
@propertyWrapper
public final class _IntentUpdatableEntityProperty<
    Entity: AppEntity,
    Value: _IntentValue & Sendable,
    Intent: _EntityPropertyUpdatingIntent
>: AnyIntentValue, _IntentUpdatableEntityPropertyRepresentable, @unchecked Sendable {
    public let title: LocalizedStringResource
    public let intentType: Intent.Type

    private let storage = ValueStorage<Value>()
    private let setBlock: (Any, Any) async throws -> Void

    private init(
        named title: LocalizedStringResource,
        intentType: Intent.Type,
        setBlock: @escaping (Any, Any) async throws -> Void
    ) {
        self.title = title
        self.intentType = intentType
        self.setBlock = setBlock
    }

    public var isOptional: Bool { Value.self is any ExpressibleByNilLiteral.Type }

    public var wrappedValue: Value {
        get { storage.value }
        set { storage.value = newValue }
    }

    public var projectedValue: _IntentUpdatableEntityProperty<Entity, Value, Intent> { self }

    func _invokeSet(_ entity: Any, _ value: Any) async throws {
        try await setBlock(entity, value)
    }

    fileprivate static func makeSetBlock<E, V>(
        _ set: @escaping (E, V) async throws -> Void
    ) -> (Any, Any) async throws -> Void {
        { anyEntity, anyValue in
            guard let typedEntity = anyEntity as? E,
                  let typedValue = anyValue as? V else {
                throw AppIntentError(kind: .unsupportedOnDevice)
            }
            try await set(typedEntity, typedValue)
        }
    }
}

@available(macOS 26.0, iOS 26.0, watchOS 26.0, tvOS 26.0, *)
extension _IntentUpdatableEntityProperty where Value: _DeferredIntentValue, Value.ValueType: AppEnum {
    /// AppEntity._setValue(_:for:) calls the setter. The value keeps the getter, which has no way yet to be run.
    public convenience init(
        title: LocalizedStringResource,
        get: @escaping (Value.Entity) async throws -> Value.Value,
        set: @escaping (Value.Entity, Value.Value) async throws -> Void,
        intent: Intent.Type
    ) {
        self.init(named: title, intentType: intent, setBlock: Self.makeSetBlock(set))
        wrappedValue = deferredValue(get)
    }
}

@available(macOS 26.0, iOS 26.0, watchOS 26.0, tvOS 26.0, *)
extension _IntentUpdatableEntityProperty where Value: _DeferredIntentValue, Value.ValueType == Bool {
    /// AppEntity._setValue(_:for:) calls the setter. The value keeps the getter, which has no way yet to be run.
    public convenience init(
        title: LocalizedStringResource,
        get: @escaping (Value.Entity) async throws -> Value.Value,
        set: @escaping (Value.Entity, Value.Value) async throws -> Void,
        intent: Intent.Type
    ) {
        self.init(named: title, intentType: intent, setBlock: Self.makeSetBlock(set))
        wrappedValue = deferredValue(get)
    }
}

@available(macOS 26.0, iOS 26.0, watchOS 26.0, tvOS 26.0, *)
extension AppEntity {
    public func _setValue<
        NewValue,
        Deferred: _DeferredIntentValue & Sendable,
        UpdatingIntent: _EntityPropertyUpdatingIntent
    >(
        _ value: NewValue,
        for keyPath: KeyPath<Self, _IntentUpdatableEntityProperty<Self, Deferred, UpdatingIntent>>
    ) async throws
    where
        Deferred.Entity == Self,
        Deferred.Value == NewValue,
        NewValue.ValueType == UpdatingIntent.PropertyReference.Value.ValueType,
        Deferred.Entity == UpdatingIntent.PropertyReference.Entity
    {
        try await self[keyPath: keyPath]._invokeSet(self, value)
    }
}

// No documented API corresponds to the dialog types below. GUESS, weaker than the one above: they have the same
// versions because _DialogBuilderEntity reads updatable properties.

/// Representation of an entity or property participating in generated dialog construction.
@available(macOS 26.0, iOS 26.0, watchOS 26.0, tvOS 26.0, *)
public protocol _NLGRepresentation: Sendable {}

/// Natural-language generation representation referencing an entity.
@available(macOS 26.0, iOS 26.0, watchOS 26.0, tvOS 26.0, *)
public struct _NLGRepresentationEntity<Entity>: _NLGRepresentation, Sendable {
    // GUESS: carries a diagnostic description of the referenced entity property.
    public let description: String

    public init(description: String = "") {
        self.description = description
    }
}

/// Options controlling generated dialog content.
@available(macOS 26.0, iOS 26.0, watchOS 26.0, tvOS 26.0, *)
public struct _GeneratedContentOptions: Sendable {
    public init() {}
}

/// Fallback dialog used when generated content is unavailable.
@available(macOS 26.0, iOS 26.0, watchOS 26.0, tvOS 26.0, *)
public struct _GeneratedContentFallback: Sendable {
    public let dialog: IntentDialog?

    public init(_ dialog: IntentDialog? = nil) {
        self.dialog = dialog
    }
}

@available(macOS 26.0, iOS 26.0, watchOS 26.0, tvOS 26.0, *)
extension IntentDialog {
    /// Container produced by `_DialogBuilderEntity` result builder blocks.
    public struct _GeneratedContainer: Sendable {
        public init() {}
    }

    /// Deferred generated dialog content parameterized by intent and value types.
    public struct _GeneratedDialogContent<Intent, Value>: Sendable {
        public let options: _GeneratedContentOptions?
        public let fallbackDialog: _GeneratedContentFallback?

        public init(
            fromResult: () -> IntentDialog._GeneratedContainer,
            options: _GeneratedContentOptions? = nil,
            fallbackDialog: _GeneratedContentFallback? = nil
        ) {
            _ = fromResult()
            self.options = options
            self.fallbackDialog = fallbackDialog
        }
    }

    /// Captured entity context for generated dialog rendering.
    public struct _CapturedContent<Entity: _IntentValue>: Sendable {
        public init(
            entity: Entity,
            _ content: () -> IntentDialog._GeneratedContainer
        ) async where Entity: AppEntity {
            _ = entity
            _ = content()
        }
    }

    /// Creates an `IntentDialog` from generated dialog content and captured entity context.
    // GUESS: uses the fallback dialog when present; otherwise defaults to an empty dialog.
    public init<Intent: AppIntent, Value: _IntentValue>(
        from generatedContent: IntentDialog._GeneratedDialogContent<Intent, Value>,
        capturedContent: IntentDialog._CapturedContent<Value>
    ) {
        _ = capturedContent
        if let fallback = generatedContent.fallbackDialog?.dialog {
            self = fallback
        } else {
            self.init(LocalizedStringResource(stringLiteral: ""))
        }
    }
}

/// Result builder for constructing generated dialog containers from entity properties.
@available(macOS 26.0, iOS 26.0, watchOS 26.0, tvOS 26.0, *)
@resultBuilder
public enum _DialogBuilderEntity<Entity> {
    public static func buildBlock<Representation: _NLGRepresentation>(
        _ component: Representation
    ) -> IntentDialog._GeneratedContainer {
        _ = component
        return IntentDialog._GeneratedContainer()
    }

    public static func buildExpression<
        UpdatingIntent: _EntityPropertyUpdatingIntent,
        Value: _IntentValue & Sendable
    >(
        _ keyPath: KeyPath<Entity, _IntentUpdatableEntityProperty<Entity, Value, UpdatingIntent>>
    ) -> _NLGRepresentationEntity<Entity>
    where Entity: AppEntity {
        _NLGRepresentationEntity<Entity>(description: String(describing: keyPath))
    }
}
