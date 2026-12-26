// Copyright (C) 2026 Lubos Dolezel
//
// This file is part of Darling. Darling is free software under the GNU General Public License, version 3 or later.
//
// Trait definitions, mutable traits, trait overrides and trait change registration. The built-in traits are
// stored by the Objective-C UITraitCollection; custom traits are kept beside it.

import Foundation
import ObjectiveC

public protocol UITraitDefinition {
    associatedtype Value
    static var defaultValue: Value { get }
    static var identifier: String { get }
    static var name: String { get }
    static var affectsColorAppearance: Bool { get }
    static var _defaultValueRepresentsUnspecified: Bool { get }
    static var _isPrivate: Bool { get }
}

public typealias UITrait = any UITraitDefinition.Type

extension UITraitDefinition {
    public static var identifier: String { return String(reflecting: Self.self) }
    public static var name: String { return String(describing: Self.self) }
    public static var affectsColorAppearance: Bool { return false }
    public static var _defaultValueRepresentsUnspecified: Bool { return true }
    public static var _isPrivate: Bool { return false }
}

public protocol _UICustomRawRepresentableTraitDefinition: UITraitDefinition {
    associatedtype _CustomRawValue
    static func _customRawValue(for value: Value) -> _CustomRawValue
    static func _value(from customRawValue: _CustomRawValue) -> Value?
}

// A trait the Objective-C trait collection stores.
protocol _UIBuiltinTrait {
    associatedtype Value: Equatable
    static var objcTrait: AnyClass { get }
    static func read(_ traits: UITraitCollection) -> Value
    static func single(_ value: Any) -> UITraitCollection?
}

extension _UIBuiltinTrait {
    static func differs(_ a: UITraitCollection, _ b: UITraitCollection) -> Bool { return read(a) != read(b) }
}

public protocol UIMutableTraits {
    subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition { get set }
    subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == CGFloat { get set }
    subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == CGFloat? { get set }
    subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == Double { get set }
    subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == Double? { get set }
    subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == Int { get set }
    subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == Int? { get set }
    subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == Bool { get set }
    subscript<T>(trait: T.Type) -> T.Value where T: _UICustomRawRepresentableTraitDefinition { get set }
    subscript<T>(trait: T.Type) -> T.Value where T: _UICustomRawRepresentableTraitDefinition, T._CustomRawValue == CGFloat { get set }
    subscript<T>(trait: T.Type) -> T.Value where T: _UICustomRawRepresentableTraitDefinition, T._CustomRawValue == Double { get set }
    subscript<T>(trait: T.Type) -> T.Value where T: _UICustomRawRepresentableTraitDefinition, T._CustomRawValue == Int { get set }
    subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value: RawRepresentable { get set }
    subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value: RawRepresentable, T.Value.RawValue == CGFloat { get set }
    subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value: RawRepresentable, T.Value.RawValue == Double { get set }
    subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value: RawRepresentable, T.Value.RawValue == Int { get set }
}

private var customTraitsKey: UInt8 = 0

final class _UITraitValues: NSObject {
    var values: [ObjectIdentifier: Any]
    var names: [ObjectIdentifier: Any.Type]
    override init() {
        values = [:]
        names = [:]
        super.init()
    }
    init(copying other: _UITraitValues?) {
        values = other?.values ?? [:]
        names = other?.names ?? [:]
        super.init()
    }
}

extension UITraitCollection {
    var _customValues: _UITraitValues? {
        get { return objc_getAssociatedObject(self, &customTraitsKey) as? _UITraitValues }
        set { objc_setAssociatedObject(self, &customTraitsKey, newValue, .OBJC_ASSOCIATION_RETAIN_NONATOMIC) }
    }

    func _value<T: UITraitDefinition>(_ trait: T.Type) -> T.Value {
        if let value = _customValues?.values[ObjectIdentifier(T.self)] as? T.Value {
            return value
        }
        if let builtin = T.self as? _UIBuiltinTrait.Type, let value = builtin.read(self) as? T.Value {
            return value
        }
        return T.defaultValue
    }

    func _replacing<T: UITraitDefinition>(_ trait: T.Type, _ value: T.Value) -> UITraitCollection {
        let custom = _UITraitValues(copying: _customValues)
        let result: UITraitCollection
        if let builtin = T.self as? _UIBuiltinTrait.Type, let single = builtin.single(value) {
            // Merging alone would keep the old value when the new one is unspecified.
            result = UITraitCollection(traitsFrom: [darlingTraitsWithoutTrait(builtin.objcTrait), single])
        } else {
            result = UITraitCollection(traitsFrom: [self])
            custom.values[ObjectIdentifier(T.self)] = value
            custom.names[ObjectIdentifier(T.self)] = T.self
        }
        result._customValues = custom
        return result
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition {
        return _value(trait)
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == CGFloat {
        return _value(trait)
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == CGFloat? {
        return _value(trait)
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == Double {
        return _value(trait)
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == Double? {
        return _value(trait)
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == Int {
        return _value(trait)
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == Int? {
        return _value(trait)
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == Bool {
        return _value(trait)
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: _UICustomRawRepresentableTraitDefinition {
        return _value(trait)
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: _UICustomRawRepresentableTraitDefinition, T._CustomRawValue == CGFloat {
        return _value(trait)
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: _UICustomRawRepresentableTraitDefinition, T._CustomRawValue == Double {
        return _value(trait)
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: _UICustomRawRepresentableTraitDefinition, T._CustomRawValue == Int {
        return _value(trait)
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value: RawRepresentable {
        return _value(trait)
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value: RawRepresentable, T.Value.RawValue == CGFloat {
        return _value(trait)
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value: RawRepresentable, T.Value.RawValue == Double {
        return _value(trait)
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value: RawRepresentable, T.Value.RawValue == Int {
        return _value(trait)
    }

    public func replacing<T>(_ trait: T.Type, value: T.Value) -> UITraitCollection where T: UITraitDefinition {
        return _replacing(trait, value)
    }

    public convenience init<T>(_ trait: T.Type, value: T.Value) where T: UITraitDefinition {
        self.init(traitsFrom: [UITraitCollection()._replacing(trait, value)])
        _customValues = UITraitCollection()._replacing(trait, value)._customValues
    }

    public func replacing<T>(_ trait: T.Type, value: T.Value) -> UITraitCollection where T: UITraitDefinition, T.Value == CGFloat {
        return _replacing(trait, value)
    }

    public convenience init<T>(_ trait: T.Type, value: T.Value) where T: UITraitDefinition, T.Value == CGFloat {
        self.init(traitsFrom: [UITraitCollection()._replacing(trait, value)])
        _customValues = UITraitCollection()._replacing(trait, value)._customValues
    }

    public func replacing<T>(_ trait: T.Type, value: T.Value) -> UITraitCollection where T: UITraitDefinition, T.Value == CGFloat? {
        return _replacing(trait, value)
    }

    public convenience init<T>(_ trait: T.Type, value: T.Value) where T: UITraitDefinition, T.Value == CGFloat? {
        self.init(traitsFrom: [UITraitCollection()._replacing(trait, value)])
        _customValues = UITraitCollection()._replacing(trait, value)._customValues
    }

    public func replacing<T>(_ trait: T.Type, value: T.Value) -> UITraitCollection where T: UITraitDefinition, T.Value == Double {
        return _replacing(trait, value)
    }

    public convenience init<T>(_ trait: T.Type, value: T.Value) where T: UITraitDefinition, T.Value == Double {
        self.init(traitsFrom: [UITraitCollection()._replacing(trait, value)])
        _customValues = UITraitCollection()._replacing(trait, value)._customValues
    }

    public func replacing<T>(_ trait: T.Type, value: T.Value) -> UITraitCollection where T: UITraitDefinition, T.Value == Double? {
        return _replacing(trait, value)
    }

    public convenience init<T>(_ trait: T.Type, value: T.Value) where T: UITraitDefinition, T.Value == Double? {
        self.init(traitsFrom: [UITraitCollection()._replacing(trait, value)])
        _customValues = UITraitCollection()._replacing(trait, value)._customValues
    }

    public func replacing<T>(_ trait: T.Type, value: T.Value) -> UITraitCollection where T: UITraitDefinition, T.Value == Int {
        return _replacing(trait, value)
    }

    public convenience init<T>(_ trait: T.Type, value: T.Value) where T: UITraitDefinition, T.Value == Int {
        self.init(traitsFrom: [UITraitCollection()._replacing(trait, value)])
        _customValues = UITraitCollection()._replacing(trait, value)._customValues
    }

    public func replacing<T>(_ trait: T.Type, value: T.Value) -> UITraitCollection where T: UITraitDefinition, T.Value == Int? {
        return _replacing(trait, value)
    }

    public convenience init<T>(_ trait: T.Type, value: T.Value) where T: UITraitDefinition, T.Value == Int? {
        self.init(traitsFrom: [UITraitCollection()._replacing(trait, value)])
        _customValues = UITraitCollection()._replacing(trait, value)._customValues
    }

    public func replacing<T>(_ trait: T.Type, value: T.Value) -> UITraitCollection where T: UITraitDefinition, T.Value == Bool {
        return _replacing(trait, value)
    }

    public convenience init<T>(_ trait: T.Type, value: T.Value) where T: UITraitDefinition, T.Value == Bool {
        self.init(traitsFrom: [UITraitCollection()._replacing(trait, value)])
        _customValues = UITraitCollection()._replacing(trait, value)._customValues
    }

    public func replacing<T>(_ trait: T.Type, value: T.Value) -> UITraitCollection where T: _UICustomRawRepresentableTraitDefinition {
        return _replacing(trait, value)
    }

    public convenience init<T>(_ trait: T.Type, value: T.Value) where T: _UICustomRawRepresentableTraitDefinition {
        self.init(traitsFrom: [UITraitCollection()._replacing(trait, value)])
        _customValues = UITraitCollection()._replacing(trait, value)._customValues
    }

    public func replacing<T>(_ trait: T.Type, value: T.Value) -> UITraitCollection where T: _UICustomRawRepresentableTraitDefinition, T._CustomRawValue == CGFloat {
        return _replacing(trait, value)
    }

    public convenience init<T>(_ trait: T.Type, value: T.Value) where T: _UICustomRawRepresentableTraitDefinition, T._CustomRawValue == CGFloat {
        self.init(traitsFrom: [UITraitCollection()._replacing(trait, value)])
        _customValues = UITraitCollection()._replacing(trait, value)._customValues
    }

    public func replacing<T>(_ trait: T.Type, value: T.Value) -> UITraitCollection where T: _UICustomRawRepresentableTraitDefinition, T._CustomRawValue == Double {
        return _replacing(trait, value)
    }

    public convenience init<T>(_ trait: T.Type, value: T.Value) where T: _UICustomRawRepresentableTraitDefinition, T._CustomRawValue == Double {
        self.init(traitsFrom: [UITraitCollection()._replacing(trait, value)])
        _customValues = UITraitCollection()._replacing(trait, value)._customValues
    }

    public func replacing<T>(_ trait: T.Type, value: T.Value) -> UITraitCollection where T: _UICustomRawRepresentableTraitDefinition, T._CustomRawValue == Int {
        return _replacing(trait, value)
    }

    public convenience init<T>(_ trait: T.Type, value: T.Value) where T: _UICustomRawRepresentableTraitDefinition, T._CustomRawValue == Int {
        self.init(traitsFrom: [UITraitCollection()._replacing(trait, value)])
        _customValues = UITraitCollection()._replacing(trait, value)._customValues
    }

    public func replacing<T>(_ trait: T.Type, value: T.Value) -> UITraitCollection where T: UITraitDefinition, T.Value: RawRepresentable {
        return _replacing(trait, value)
    }

    public convenience init<T>(_ trait: T.Type, value: T.Value) where T: UITraitDefinition, T.Value: RawRepresentable {
        self.init(traitsFrom: [UITraitCollection()._replacing(trait, value)])
        _customValues = UITraitCollection()._replacing(trait, value)._customValues
    }

    public func replacing<T>(_ trait: T.Type, value: T.Value) -> UITraitCollection where T: UITraitDefinition, T.Value: RawRepresentable, T.Value.RawValue == CGFloat {
        return _replacing(trait, value)
    }

    public convenience init<T>(_ trait: T.Type, value: T.Value) where T: UITraitDefinition, T.Value: RawRepresentable, T.Value.RawValue == CGFloat {
        self.init(traitsFrom: [UITraitCollection()._replacing(trait, value)])
        _customValues = UITraitCollection()._replacing(trait, value)._customValues
    }

    public func replacing<T>(_ trait: T.Type, value: T.Value) -> UITraitCollection where T: UITraitDefinition, T.Value: RawRepresentable, T.Value.RawValue == Double {
        return _replacing(trait, value)
    }

    public convenience init<T>(_ trait: T.Type, value: T.Value) where T: UITraitDefinition, T.Value: RawRepresentable, T.Value.RawValue == Double {
        self.init(traitsFrom: [UITraitCollection()._replacing(trait, value)])
        _customValues = UITraitCollection()._replacing(trait, value)._customValues
    }

    public func replacing<T>(_ trait: T.Type, value: T.Value) -> UITraitCollection where T: UITraitDefinition, T.Value: RawRepresentable, T.Value.RawValue == Int {
        return _replacing(trait, value)
    }

    public convenience init<T>(_ trait: T.Type, value: T.Value) where T: UITraitDefinition, T.Value: RawRepresentable, T.Value.RawValue == Int {
        self.init(traitsFrom: [UITraitCollection()._replacing(trait, value)])
        _customValues = UITraitCollection()._replacing(trait, value)._customValues
    }

    public typealias TraitMutations = (_ mutableTraits: inout any UIMutableTraits) -> Void

    public convenience init(mutations: TraitMutations) {
        let changed = UITraitCollection().modifyingTraits(mutations)
        self.init(traitsFrom: [changed])
        _customValues = changed._customValues
    }

    public func modifyingTraits(_ mutations: TraitMutations) -> UITraitCollection {
        var traits: any UIMutableTraits = _UICollectionMutator(collection: self)
        mutations(&traits)
        return (traits as! _UICollectionMutator).collection
    }
}

struct _UICollectionMutator: UIMutableTraits {
    var collection: UITraitCollection

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition {
        get { return collection._value(trait) }
        set { collection = collection._replacing(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == CGFloat {
        get { return collection._value(trait) }
        set { collection = collection._replacing(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == CGFloat? {
        get { return collection._value(trait) }
        set { collection = collection._replacing(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == Double {
        get { return collection._value(trait) }
        set { collection = collection._replacing(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == Double? {
        get { return collection._value(trait) }
        set { collection = collection._replacing(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == Int {
        get { return collection._value(trait) }
        set { collection = collection._replacing(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == Int? {
        get { return collection._value(trait) }
        set { collection = collection._replacing(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == Bool {
        get { return collection._value(trait) }
        set { collection = collection._replacing(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: _UICustomRawRepresentableTraitDefinition {
        get { return collection._value(trait) }
        set { collection = collection._replacing(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: _UICustomRawRepresentableTraitDefinition, T._CustomRawValue == CGFloat {
        get { return collection._value(trait) }
        set { collection = collection._replacing(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: _UICustomRawRepresentableTraitDefinition, T._CustomRawValue == Double {
        get { return collection._value(trait) }
        set { collection = collection._replacing(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: _UICustomRawRepresentableTraitDefinition, T._CustomRawValue == Int {
        get { return collection._value(trait) }
        set { collection = collection._replacing(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value: RawRepresentable {
        get { return collection._value(trait) }
        set { collection = collection._replacing(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value: RawRepresentable, T.Value.RawValue == CGFloat {
        get { return collection._value(trait) }
        set { collection = collection._replacing(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value: RawRepresentable, T.Value.RawValue == Double {
        get { return collection._value(trait) }
        set { collection = collection._replacing(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value: RawRepresentable, T.Value.RawValue == Int {
        get { return collection._value(trait) }
        set { collection = collection._replacing(trait, newValue) }
    }
}

// MARK: - Overrides

final class _UITraitOverrideStore: NSObject {
    var values: [ObjectIdentifier: Any] = [:]
}

public struct UITraitOverrides: UIMutableTraits {
    var store: _UITraitOverrideStore
    let base: () -> UITraitCollection
    let changed: (ObjectIdentifier, Any?) -> Void

    public func contains(_ trait: UITrait) -> Bool {
        return store.values[ObjectIdentifier(trait)] != nil
    }

    public mutating func remove(_ trait: UITrait) {
        store.values[ObjectIdentifier(trait)] = nil
        changed(ObjectIdentifier(trait), nil)
    }

    func _get<T: UITraitDefinition>(_ trait: T.Type) -> T.Value {
        if let value = store.values[ObjectIdentifier(T.self)] as? T.Value {
            return value
        }
        return base()._value(trait)
    }

    mutating func _set<T: UITraitDefinition>(_ trait: T.Type, _ value: T.Value) {
        store.values[ObjectIdentifier(T.self)] = value
        changed(ObjectIdentifier(T.self), value)
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition {
        get { return _get(trait) }
        set { _set(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == CGFloat {
        get { return _get(trait) }
        set { _set(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == CGFloat? {
        get { return _get(trait) }
        set { _set(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == Double {
        get { return _get(trait) }
        set { _set(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == Double? {
        get { return _get(trait) }
        set { _set(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == Int {
        get { return _get(trait) }
        set { _set(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == Int? {
        get { return _get(trait) }
        set { _set(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value == Bool {
        get { return _get(trait) }
        set { _set(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: _UICustomRawRepresentableTraitDefinition {
        get { return _get(trait) }
        set { _set(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: _UICustomRawRepresentableTraitDefinition, T._CustomRawValue == CGFloat {
        get { return _get(trait) }
        set { _set(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: _UICustomRawRepresentableTraitDefinition, T._CustomRawValue == Double {
        get { return _get(trait) }
        set { _set(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: _UICustomRawRepresentableTraitDefinition, T._CustomRawValue == Int {
        get { return _get(trait) }
        set { _set(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value: RawRepresentable {
        get { return _get(trait) }
        set { _set(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value: RawRepresentable, T.Value.RawValue == CGFloat {
        get { return _get(trait) }
        set { _set(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value: RawRepresentable, T.Value.RawValue == Double {
        get { return _get(trait) }
        set { _set(trait, newValue) }
    }

    public subscript<T>(trait: T.Type) -> T.Value where T: UITraitDefinition, T.Value: RawRepresentable, T.Value.RawValue == Int {
        get { return _get(trait) }
        set { _set(trait, newValue) }
    }
}

extension UITraitOverrides: CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    public var description: String { return "UITraitOverrides(\(store.values.count))" }
    public var debugDescription: String { return description }
    public var customMirror: Mirror { return Mirror(self, children: ["count": store.values.count]) }
}

public struct UITraitUserInterfaceIdiom: UITraitDefinition {
    public static let defaultValue: UIUserInterfaceIdiom = .unspecified
    public static let name: String = "UserInterfaceIdiom"
    public static let identifier: String = "UITraitUserInterfaceIdiom"
    public static let affectsColorAppearance: Bool = true
    public static let _defaultValueRepresentsUnspecified: Bool = true
    public static let _isPrivate: Bool = false
    public typealias Value = UIUserInterfaceIdiom
}

extension UITraitUserInterfaceIdiom: _UIBuiltinTrait {
    static var objcTrait: AnyClass { return __UITraitUserInterfaceIdiom.self }
    static func read(_ traits: UITraitCollection) -> Value { return traits.userInterfaceIdiom }
    static func single(_ value: Any) -> UITraitCollection? {
        return (value as? UIUserInterfaceIdiom).map { UITraitCollection(userInterfaceIdiom: $0) }
    }
}

extension UIMutableTraits {
    public var userInterfaceIdiom: UIUserInterfaceIdiom {
        get { return self[UITraitUserInterfaceIdiom.self] }
        set { self[UITraitUserInterfaceIdiom.self] = newValue }
    }
}

public struct UITraitUserInterfaceStyle: UITraitDefinition {
    public static let defaultValue: UIUserInterfaceStyle = .unspecified
    public static let name: String = "UserInterfaceStyle"
    public static let identifier: String = "UITraitUserInterfaceStyle"
    public static let affectsColorAppearance: Bool = true
    public static let _defaultValueRepresentsUnspecified: Bool = true
    public static let _isPrivate: Bool = false
    public typealias Value = UIUserInterfaceStyle
}

extension UITraitUserInterfaceStyle: _UIBuiltinTrait {
    static var objcTrait: AnyClass { return __UITraitUserInterfaceStyle.self }
    static func read(_ traits: UITraitCollection) -> Value { return traits.userInterfaceStyle }
    static func single(_ value: Any) -> UITraitCollection? {
        return (value as? UIUserInterfaceStyle).map { UITraitCollection(userInterfaceStyle: $0) }
    }
}

extension UIMutableTraits {
    public var userInterfaceStyle: UIUserInterfaceStyle {
        get { return self[UITraitUserInterfaceStyle.self] }
        set { self[UITraitUserInterfaceStyle.self] = newValue }
    }
}

public struct UITraitUserInterfaceLevel: UITraitDefinition {
    public static let defaultValue: UIUserInterfaceLevel = .unspecified
    public static let name: String = "UserInterfaceLevel"
    public static let identifier: String = "UITraitUserInterfaceLevel"
    public static let affectsColorAppearance: Bool = true
    public static let _defaultValueRepresentsUnspecified: Bool = true
    public static let _isPrivate: Bool = false
    public typealias Value = UIUserInterfaceLevel
}

extension UITraitUserInterfaceLevel: _UIBuiltinTrait {
    static var objcTrait: AnyClass { return __UITraitUserInterfaceLevel.self }
    static func read(_ traits: UITraitCollection) -> Value { return traits.userInterfaceLevel }
    static func single(_ value: Any) -> UITraitCollection? {
        return (value as? UIUserInterfaceLevel).map { UITraitCollection(userInterfaceLevel: $0) }
    }
}

extension UIMutableTraits {
    public var userInterfaceLevel: UIUserInterfaceLevel {
        get { return self[UITraitUserInterfaceLevel.self] }
        set { self[UITraitUserInterfaceLevel.self] = newValue }
    }
}

public struct UITraitActiveAppearance: UITraitDefinition {
    public static let defaultValue: UIUserInterfaceActiveAppearance = .unspecified
    public static let name: String = "ActiveAppearance"
    public static let identifier: String = "UITraitActiveAppearance"
    public static let affectsColorAppearance: Bool = true
    public static let _defaultValueRepresentsUnspecified: Bool = true
    public static let _isPrivate: Bool = false
    public typealias Value = UIUserInterfaceActiveAppearance
}

extension UITraitActiveAppearance: _UIBuiltinTrait {
    static var objcTrait: AnyClass { return __UITraitActiveAppearance.self }
    static func read(_ traits: UITraitCollection) -> Value { return traits.activeAppearance }
    static func single(_ value: Any) -> UITraitCollection? {
        return (value as? UIUserInterfaceActiveAppearance).map { UITraitCollection(activeAppearance: $0) }
    }
}

extension UIMutableTraits {
    public var activeAppearance: UIUserInterfaceActiveAppearance {
        get { return self[UITraitActiveAppearance.self] }
        set { self[UITraitActiveAppearance.self] = newValue }
    }
}

public struct UITraitHorizontalSizeClass: UITraitDefinition {
    public static let defaultValue: UIUserInterfaceSizeClass = .unspecified
    public static let name: String = "HorizontalSizeClass"
    public static let identifier: String = "UITraitHorizontalSizeClass"
    public static let affectsColorAppearance: Bool = false
    public static let _defaultValueRepresentsUnspecified: Bool = true
    public static let _isPrivate: Bool = false
    public typealias Value = UIUserInterfaceSizeClass
}

extension UITraitHorizontalSizeClass: _UIBuiltinTrait {
    static var objcTrait: AnyClass { return __UITraitHorizontalSizeClass.self }
    static func read(_ traits: UITraitCollection) -> Value { return traits.horizontalSizeClass }
    static func single(_ value: Any) -> UITraitCollection? {
        return (value as? UIUserInterfaceSizeClass).map { UITraitCollection(horizontalSizeClass: $0) }
    }
}

extension UIMutableTraits {
    public var horizontalSizeClass: UIUserInterfaceSizeClass {
        get { return self[UITraitHorizontalSizeClass.self] }
        set { self[UITraitHorizontalSizeClass.self] = newValue }
    }
}

public struct UITraitVerticalSizeClass: UITraitDefinition {
    public static let defaultValue: UIUserInterfaceSizeClass = .unspecified
    public static let name: String = "VerticalSizeClass"
    public static let identifier: String = "UITraitVerticalSizeClass"
    public static let affectsColorAppearance: Bool = false
    public static let _defaultValueRepresentsUnspecified: Bool = true
    public static let _isPrivate: Bool = false
    public typealias Value = UIUserInterfaceSizeClass
}

extension UITraitVerticalSizeClass: _UIBuiltinTrait {
    static var objcTrait: AnyClass { return __UITraitVerticalSizeClass.self }
    static func read(_ traits: UITraitCollection) -> Value { return traits.verticalSizeClass }
    static func single(_ value: Any) -> UITraitCollection? {
        return (value as? UIUserInterfaceSizeClass).map { UITraitCollection(verticalSizeClass: $0) }
    }
}

extension UIMutableTraits {
    public var verticalSizeClass: UIUserInterfaceSizeClass {
        get { return self[UITraitVerticalSizeClass.self] }
        set { self[UITraitVerticalSizeClass.self] = newValue }
    }
}

public struct UITraitDisplayScale: UITraitDefinition {
    public static let defaultValue: CGFloat = 0
    public static let name: String = "DisplayScale"
    public static let identifier: String = "UITraitDisplayScale"
    public static let affectsColorAppearance: Bool = false
    public static let _defaultValueRepresentsUnspecified: Bool = true
    public static let _isPrivate: Bool = false
    public typealias Value = CGFloat
}

extension UITraitDisplayScale: _UIBuiltinTrait {
    static var objcTrait: AnyClass { return __UITraitDisplayScale.self }
    static func read(_ traits: UITraitCollection) -> Value { return traits.displayScale }
    static func single(_ value: Any) -> UITraitCollection? {
        return (value as? CGFloat).map { UITraitCollection(displayScale: $0) }
    }
}

extension UIMutableTraits {
    public var displayScale: CGFloat {
        get { return self[UITraitDisplayScale.self] }
        set { self[UITraitDisplayScale.self] = newValue }
    }
}

public struct UITraitDisplayGamut: UITraitDefinition {
    public static let defaultValue: UIDisplayGamut = .unspecified
    public static let name: String = "DisplayGamut"
    public static let identifier: String = "UITraitDisplayGamut"
    public static let affectsColorAppearance: Bool = true
    public static let _defaultValueRepresentsUnspecified: Bool = true
    public static let _isPrivate: Bool = false
    public typealias Value = UIDisplayGamut
}

extension UITraitDisplayGamut: _UIBuiltinTrait {
    static var objcTrait: AnyClass { return __UITraitDisplayGamut.self }
    static func read(_ traits: UITraitCollection) -> Value { return traits.displayGamut }
    static func single(_ value: Any) -> UITraitCollection? {
        return (value as? UIDisplayGamut).map { UITraitCollection(displayGamut: $0) }
    }
}

extension UIMutableTraits {
    public var displayGamut: UIDisplayGamut {
        get { return self[UITraitDisplayGamut.self] }
        set { self[UITraitDisplayGamut.self] = newValue }
    }
}

public struct UITraitAccessibilityContrast: UITraitDefinition {
    public static let defaultValue: UIAccessibilityContrast = .unspecified
    public static let name: String = "AccessibilityContrast"
    public static let identifier: String = "UITraitAccessibilityContrast"
    public static let affectsColorAppearance: Bool = true
    public static let _defaultValueRepresentsUnspecified: Bool = true
    public static let _isPrivate: Bool = false
    public typealias Value = UIAccessibilityContrast
}

extension UITraitAccessibilityContrast: _UIBuiltinTrait {
    static var objcTrait: AnyClass { return __UITraitAccessibilityContrast.self }
    static func read(_ traits: UITraitCollection) -> Value { return traits.accessibilityContrast }
    static func single(_ value: Any) -> UITraitCollection? {
        return (value as? UIAccessibilityContrast).map { UITraitCollection(accessibilityContrast: $0) }
    }
}

extension UIMutableTraits {
    public var accessibilityContrast: UIAccessibilityContrast {
        get { return self[UITraitAccessibilityContrast.self] }
        set { self[UITraitAccessibilityContrast.self] = newValue }
    }
}

public struct UITraitPreferredContentSizeCategory: UITraitDefinition {
    public static let defaultValue: UIContentSizeCategory = .unspecified
    public static let name: String = "PreferredContentSizeCategory"
    public static let identifier: String = "UITraitPreferredContentSizeCategory"
    public static let affectsColorAppearance: Bool = false
    public static let _defaultValueRepresentsUnspecified: Bool = true
    public static let _isPrivate: Bool = false
    public typealias Value = UIContentSizeCategory
}

extension UITraitPreferredContentSizeCategory: _UIBuiltinTrait {
    static var objcTrait: AnyClass { return __UITraitPreferredContentSizeCategory.self }
    static func read(_ traits: UITraitCollection) -> Value { return traits.preferredContentSizeCategory }
    static func single(_ value: Any) -> UITraitCollection? {
        return (value as? UIContentSizeCategory).map { UITraitCollection(preferredContentSizeCategory: $0) }
    }
}

extension UIMutableTraits {
    public var preferredContentSizeCategory: UIContentSizeCategory {
        get { return self[UITraitPreferredContentSizeCategory.self] }
        set { self[UITraitPreferredContentSizeCategory.self] = newValue }
    }
}

public struct UITraitLayoutDirection: UITraitDefinition {
    public static let defaultValue: UITraitEnvironmentLayoutDirection = .unspecified
    public static let name: String = "LayoutDirection"
    public static let identifier: String = "UITraitLayoutDirection"
    public static let affectsColorAppearance: Bool = false
    public static let _defaultValueRepresentsUnspecified: Bool = true
    public static let _isPrivate: Bool = false
    public typealias Value = UITraitEnvironmentLayoutDirection
}

extension UITraitLayoutDirection: _UIBuiltinTrait {
    static var objcTrait: AnyClass { return __UITraitLayoutDirection.self }
    static func read(_ traits: UITraitCollection) -> Value { return traits.layoutDirection }
    static func single(_ value: Any) -> UITraitCollection? {
        return (value as? UITraitEnvironmentLayoutDirection).map { UITraitCollection(layoutDirection: $0) }
    }
}

extension UIMutableTraits {
    public var layoutDirection: UITraitEnvironmentLayoutDirection {
        get { return self[UITraitLayoutDirection.self] }
        set { self[UITraitLayoutDirection.self] = newValue }
    }
}

public struct UITraitForceTouchCapability: UITraitDefinition {
    public static let defaultValue: UIForceTouchCapability = .unknown
    public static let name: String = "ForceTouchCapability"
    public static let identifier: String = "UITraitForceTouchCapability"
    public static let affectsColorAppearance: Bool = false
    public static let _defaultValueRepresentsUnspecified: Bool = true
    public static let _isPrivate: Bool = false
    public typealias Value = UIForceTouchCapability
}

extension UITraitForceTouchCapability: _UIBuiltinTrait {
    static var objcTrait: AnyClass { return __UITraitForceTouchCapability.self }
    static func read(_ traits: UITraitCollection) -> Value { return traits.forceTouchCapability }
    static func single(_ value: Any) -> UITraitCollection? {
        return (value as? UIForceTouchCapability).map { UITraitCollection(forceTouchCapability: $0) }
    }
}

extension UIMutableTraits {
    public var forceTouchCapability: UIForceTouchCapability {
        get { return self[UITraitForceTouchCapability.self] }
        set { self[UITraitForceTouchCapability.self] = newValue }
    }
}

public struct UITraitLegibilityWeight: UITraitDefinition {
    public static let defaultValue: UILegibilityWeight = .unspecified
    public static let name: String = "LegibilityWeight"
    public static let identifier: String = "UITraitLegibilityWeight"
    public static let affectsColorAppearance: Bool = false
    public static let _defaultValueRepresentsUnspecified: Bool = true
    public static let _isPrivate: Bool = false
    public typealias Value = UILegibilityWeight
}

extension UITraitLegibilityWeight: _UIBuiltinTrait {
    static var objcTrait: AnyClass { return __UITraitLegibilityWeight.self }
    static func read(_ traits: UITraitCollection) -> Value { return traits.legibilityWeight }
    static func single(_ value: Any) -> UITraitCollection? {
        return (value as? UILegibilityWeight).map { UITraitCollection(legibilityWeight: $0) }
    }
}

extension UIMutableTraits {
    public var legibilityWeight: UILegibilityWeight {
        get { return self[UITraitLegibilityWeight.self] }
        set { self[UITraitLegibilityWeight.self] = newValue }
    }
}

public struct UITraitToolbarItemPresentationSize: UITraitDefinition {
    public static let defaultValue: UINSToolbarItemPresentationSize = .unspecified
    public static let name: String = "ToolbarItemPresentationSize"
    public static let identifier: String = "UITraitToolbarItemPresentationSize"
    public static let affectsColorAppearance: Bool = false
    public static let _defaultValueRepresentsUnspecified: Bool = true
    public static let _isPrivate: Bool = false
    public typealias Value = UINSToolbarItemPresentationSize
}

extension UITraitToolbarItemPresentationSize: _UIBuiltinTrait {
    static var objcTrait: AnyClass { return __UITraitToolbarItemPresentationSize.self }
    static func read(_ traits: UITraitCollection) -> Value { return traits.toolbarItemPresentationSize }
    static func single(_ value: Any) -> UITraitCollection? {
        return (value as? UINSToolbarItemPresentationSize).map { UITraitCollection(toolbarItemPresentationSize: $0) }
    }
}

extension UIMutableTraits {
    public var toolbarItemPresentationSize: UINSToolbarItemPresentationSize {
        get { return self[UITraitToolbarItemPresentationSize.self] }
        set { self[UITraitToolbarItemPresentationSize.self] = newValue }
    }
}

// Not in the public API. An app framework sets it, and nothing in Darling reads it.
private struct PresentationSemanticContextTrait: UITraitDefinition {
    static let defaultValue = _UIUserInterfacePresentationSemanticContext.unspecified
}

extension UIMutableTraits {
    public var _presentationSemanticContext: _UIUserInterfacePresentationSemanticContext {
        get { return self[PresentationSemanticContextTrait.self] }
        set { self[PresentationSemanticContextTrait.self] = newValue }
    }
}

extension UITraitCollection {
    // Those of macOS that Darling has.
    public static var systemTraitsAffectingColorAppearance: [UITrait] {
        return builtinTraits.filter { $0.affectsColorAppearance }
    }

    public func changedTraits(from traitCollection: UITraitCollection?) -> [UITrait] {
        if self === traitCollection {
            return []
        }
        let previous = traitCollection ?? UITraitCollection()
        var traits = builtinTraits
        for (id, type) in (previous._customValues?.names ?? [:]).merging(_customValues?.names ?? [:], uniquingKeysWith: { a, _ in a }) {
            if let trait = type as? UITrait, !traits.contains(where: { ObjectIdentifier($0) == id }) {
                traits.append(trait)
            }
        }
        return traits.filter { differs($0, self, previous) }
    }
}

private let builtinTraits: [UITrait] = [
    UITraitUserInterfaceIdiom.self, UITraitUserInterfaceStyle.self, UITraitLayoutDirection.self, UITraitDisplayScale.self,
    UITraitHorizontalSizeClass.self, UITraitVerticalSizeClass.self, UITraitPreferredContentSizeCategory.self,
    UITraitDisplayGamut.self, UITraitAccessibilityContrast.self, UITraitUserInterfaceLevel.self, UITraitActiveAppearance.self,
    UITraitForceTouchCapability.self, UITraitLegibilityWeight.self, UITraitToolbarItemPresentationSize.self,
]

private func differs<T: UITraitDefinition>(_ trait: T.Type, _ a: UITraitCollection, _ b: UITraitCollection) -> Bool {
    // Not by the cast below: Swift does not record that an imported enumeration is Equatable unless its type is used so.
    if let builtin = T.self as? any _UIBuiltinTrait.Type {
        return builtin.differs(a, b)
    }
    if T.self == PresentationSemanticContextTrait.self {
        return a._value(PresentationSemanticContextTrait.self) != b._value(PresentationSemanticContextTrait.self)
    }
    let first = a._value(trait), second = b._value(trait)
    func equal<E: Equatable>(_ first: E) -> Bool { return first == second as? E }
    if let first = first as? any Equatable {
        return !equal(first)
    }
    // Objects compare by identity. Other values are boxed anew here, so they count as changed, as on macOS.
    return (first as AnyObject) !== (second as AnyObject)
}

// MARK: - Registration

private var overrideStoreKey: UInt8 = 0

private func overrideStore(_ object: AnyObject) -> _UITraitOverrideStore {
    if let store = objc_getAssociatedObject(object, &overrideStoreKey) as? _UITraitOverrideStore {
        return store
    }
    let store = _UITraitOverrideStore()
    objc_setAssociatedObject(object, &overrideStoreKey, store, .OBJC_ASSOCIATION_RETAIN_NONATOMIC)
    return store
}

// Traits without an Objective-C class are not observed: nothing below UIKit ever changes them on its own.
private func objcTraits(_ traits: [UITrait]) -> [AnyClass] {
    return traits.compactMap { ($0 as? _UIBuiltinTrait.Type)?.objcTrait }
}

public protocol UITraitChangeObservable {
    typealias TraitChangeHandler<TraitEnvironment: UITraitEnvironment> =
        (_ traitEnvironment: TraitEnvironment, _ previousTraitCollection: UITraitCollection) -> Void

    @discardableResult
    func registerForTraitChanges<TraitEnvironment: UITraitEnvironment>(
        _ traits: [UITrait], handler: @escaping TraitChangeHandler<TraitEnvironment>) -> any UITraitChangeRegistration
    @discardableResult
    func registerForTraitChanges(_ traits: [UITrait], target: Any, action: Selector) -> any UITraitChangeRegistration
    @discardableResult
    func registerForTraitChanges(_ traits: [UITrait], action: Selector) -> any UITraitChangeRegistration
    func unregisterForTraitChanges(_ registration: any UITraitChangeRegistration)
}

extension UIView: UITraitChangeObservable {
    @discardableResult
    public func registerForTraitChanges<Self: UITraitEnvironment>(
        _ traits: [UITrait], handler: @escaping TraitChangeHandler<Self>) -> any UITraitChangeRegistration {
        return __register(forTraitChanges: objcTraits(traits)) { environment, previous in
            if let environment = environment as? Self {
                handler(environment, previous)
            }
        }
    }

    @discardableResult
    public func registerForTraitChanges(_ traits: [UITrait], target: Any, action: Selector) -> any UITraitChangeRegistration {
        return __register(forTraitChanges: objcTraits(traits), withTarget: target, action: action)
    }

    @discardableResult
    public func registerForTraitChanges(_ traits: [UITrait], action: Selector) -> any UITraitChangeRegistration {
        return __register(forTraitChanges: objcTraits(traits), withAction: action)
    }

    public func unregisterForTraitChanges(_ registration: any UITraitChangeRegistration) {
        __unregister(forTraitChanges: registration)
    }

    public var traitOverrides: UITraitOverrides {
        get {
            return UITraitOverrides(store: overrideStore(self), base: { [unowned self] in self.traitCollection },
                                    changed: { [weak self] trait, value in
                if trait == ObjectIdentifier(UITraitUserInterfaceStyle.self) {
                    self?.overrideUserInterfaceStyle = value as? UIUserInterfaceStyle ?? .unspecified
                }
            })
        }
        set {
            overrideStore(self).values = newValue.store.values
            overrideUserInterfaceStyle =
                newValue.store.values[ObjectIdentifier(UITraitUserInterfaceStyle.self)] as? UIUserInterfaceStyle ?? .unspecified
        }
    }
}

extension UIViewController: UITraitChangeObservable {
    @discardableResult
    public func registerForTraitChanges<Self: UITraitEnvironment>(
        _ traits: [UITrait], handler: @escaping TraitChangeHandler<Self>) -> any UITraitChangeRegistration {
        return __register(forTraitChanges: objcTraits(traits)) { environment, previous in
            if let environment = environment as? Self {
                handler(environment, previous)
            }
        }
    }

    @discardableResult
    public func registerForTraitChanges(_ traits: [UITrait], target: Any, action: Selector) -> any UITraitChangeRegistration {
        return __register(forTraitChanges: objcTraits(traits), withTarget: target, action: action)
    }

    @discardableResult
    public func registerForTraitChanges(_ traits: [UITrait], action: Selector) -> any UITraitChangeRegistration {
        return __register(forTraitChanges: objcTraits(traits), withAction: action)
    }

    public func unregisterForTraitChanges(_ registration: any UITraitChangeRegistration) {
        __unregister(forTraitChanges: registration)
    }

    public var traitOverrides: UITraitOverrides {
        get {
            return UITraitOverrides(store: overrideStore(self), base: { [unowned self] in self.traitCollection },
                                    changed: { [weak self] trait, value in
                if trait == ObjectIdentifier(UITraitUserInterfaceStyle.self) {
                    self?.overrideUserInterfaceStyle = value as? UIUserInterfaceStyle ?? .unspecified
                }
            })
        }
        set {
            overrideStore(self).values = newValue.store.values
            overrideUserInterfaceStyle =
                newValue.store.values[ObjectIdentifier(UITraitUserInterfaceStyle.self)] as? UIUserInterfaceStyle ?? .unspecified
        }
    }
}

// MARK: - Overrides of window scenes and presentation controllers

extension UIWindowScene {
    public var traitOverrides: UITraitOverrides {
        get {
            return UITraitOverrides(store: overrideStore(self), base: { [unowned self] in self.traitCollection },
                                    changed: { [weak self] trait, value in
                if trait == ObjectIdentifier(UITraitUserInterfaceStyle.self) {
                    self?.__traitOverrides.userInterfaceStyle = value as? UIUserInterfaceStyle ?? .unspecified
                }
            })
        }
        set {
            overrideStore(self).values = newValue.store.values
            __traitOverrides.userInterfaceStyle =
                newValue.store.values[ObjectIdentifier(UITraitUserInterfaceStyle.self)] as? UIUserInterfaceStyle ?? .unspecified
        }
    }
}

extension UIPresentationController {
    public var traitOverrides: UITraitOverrides {
        get {
            return UITraitOverrides(store: overrideStore(self), base: { [unowned self] in self.traitCollection },
                                    changed: { [weak self] trait, value in
                if trait == ObjectIdentifier(UITraitUserInterfaceStyle.self) {
                    self?.__traitOverrides.userInterfaceStyle = value as? UIUserInterfaceStyle ?? .unspecified
                }
            })
        }
        set {
            overrideStore(self).values = newValue.store.values
            __traitOverrides.userInterfaceStyle =
                newValue.store.values[ObjectIdentifier(UITraitUserInterfaceStyle.self)] as? UIUserInterfaceStyle ?? .unspecified
        }
    }
}

extension UIWindowScene: UITraitChangeObservable {
    @discardableResult
    public func registerForTraitChanges<Self: UITraitEnvironment>(
        _ traits: [UITrait], handler: @escaping TraitChangeHandler<Self>) -> any UITraitChangeRegistration {
        return __register(forTraitChanges: objcTraits(traits)) { environment, previous in
            if let environment = environment as? Self {
                handler(environment, previous)
            }
        }
    }

    @discardableResult
    public func registerForTraitChanges(_ traits: [UITrait], target: Any, action: Selector) -> any UITraitChangeRegistration {
        return __register(forTraitChanges: objcTraits(traits), withTarget: target, action: action)
    }

    @discardableResult
    public func registerForTraitChanges(_ traits: [UITrait], action: Selector) -> any UITraitChangeRegistration {
        return __register(forTraitChanges: objcTraits(traits), withAction: action)
    }

    public func unregisterForTraitChanges(_ registration: any UITraitChangeRegistration) {
        __unregister(forTraitChanges: registration)
    }
}
