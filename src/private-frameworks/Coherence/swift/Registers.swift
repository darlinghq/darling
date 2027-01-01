// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@preconcurrency import Foundation

// MARK: - CRRegister

@propertyWrapper
public struct CRRegister<Value: CRValue>: CRDT {
    public typealias ObservableDifference = Value.ObservableDifference
    public typealias Partial = Delta

    public struct MutatingAction {
        internal var value: Value
        public init(_ value: Value) { self.value = value }
    }

    public struct Delta: PartialCRDT {
        internal var value: Value
        internal var timestamp: Int64

        public init(value: Value, timestamp: Int64) {
            self.value = value
            self.timestamp = timestamp
        }

        public init(from decoder: CRDecoder) throws {
            self.timestamp = try decoder.valueContainer().decode(Int64.self)
            self.value = try Value(from: decoder)
        }

        public func encode(to encoder: CREncoder) throws {
            try encoder.valueContainer().encode(timestamp)
            try value.encode(to: encoder)
        }

        public func visitReferences(_ visitor: any ReferenceVisitor) {
            value.visitReferences(visitor)
        }

        public func canMerge(delta: Delta) -> Bool { true }

        public mutating func merge(delta: Delta) -> Bool {
            if delta.timestamp > timestamp {
                timestamp = delta.timestamp
                value = delta.value
                return true
            }
            if delta.timestamp == timestamp && value.__hasDelta(from: delta.value) {
                value.__merge(delta.value)
                return true
            }
            return false
        }
    }

    private var _value: Value
    internal var timestamp: Int64 = 0

    public var wrappedValue: Value {
        get { _value }
        set {
            _value = newValue
            timestamp += 1
        }
    }

    public init(wrappedValue: Value) {
        self._value = wrappedValue
    }

    public init(_ value: Value) {
        self._value = value
    }

    public init(from decoder: CRDecoder) throws {
        self.timestamp = try decoder.valueContainer().decode(Int64.self)
        self._value = try Value(from: decoder)
    }

    public func encode(to encoder: CREncoder) throws {
        try encoder.valueContainer().encode(timestamp)
        try _value.encode(to: encoder)
    }

    public init(defaultState: ()) throws {
        self._value = try Value(defaultState: ())
        self.timestamp = 0
    }

    public var isDefaultState: Bool { _value.isDefaultState && timestamp == 0 }

    public func visitReferences(_ visitor: any ReferenceVisitor) {
        _value.visitReferences(visitor)
    }

    public func observableDifference(
        from other: CRRegister<Value>,
        with differencer: (any ReferenceDifferencer)?
    ) -> Value.ObservableDifference? {
        _value.observableDifference(from: other._value, with: differencer)
    }

    public func copy(renamingReferences map: inout [CRKeyPath: CRKeyPath]) -> CRRegister<Value> {
        var copy = self
        copy._value = _value.copy(renamingReferences: &map)
        return copy
    }

    public mutating func merge(_ other: CRRegister<Value>) {
        _ = merge(other) as MergeResult
    }

    public mutating func merge(_ other: CRRegister<Value>) -> MergeResult {
        if other.timestamp > timestamp {
            _value = other._value
            timestamp = other.timestamp
            return .merged
        }
        if other.timestamp == timestamp && _value.__hasDelta(from: other._value) {
            _value.__merge(other._value)
            return .merged
        }
        return .unchanged
    }

    public func actionUndoingDifference(from other: CRRegister<Value>) -> MutatingAction? {
        hasDelta(from: other) ? MutatingAction(other._value) : nil
    }

    public mutating func apply(_ action: MutatingAction?) {
        if let action { wrappedValue = action.value }
    }

    public func hasDelta(from other: CRRegister<Value>) -> Bool {
        timestamp != other.timestamp || _value.__hasDelta(from: other._value)
    }

    public func delta(_ context: CRContext, from other: CRRegister<Value>) -> Delta? {
        hasDelta(from: other) ? Delta(value: _value, timestamp: timestamp) : nil
    }

    public func canMerge(delta: Delta) -> Bool { true }

    public mutating func merge(delta: Delta) -> Bool {
        if delta.timestamp > timestamp {
            _value = delta.value
            timestamp = delta.timestamp
            return true
        }
        if delta.timestamp == timestamp && _value.__hasDelta(from: delta.value) {
            _value.__merge(delta.value)
            return true
        }
        return false
    }

    public func newRefs(from other: CRRegister<Value>) -> Set<CRKeyPath> { [] }
}

// MARK: - CRMaxRegister

@propertyWrapper
public struct CRMaxRegister<Value: CRValue & CRBuiltInComparable>: CRDT {
    public typealias ObservableDifference = Value.ObservableDifference
    public typealias MutatingAction = Value
    public typealias Partial = Delta

    public struct Delta: PartialCRDT {
        internal var value: Value
        public init(value: Value) { self.value = value }
        public init(from decoder: CRDecoder) throws { self.value = try Value(from: decoder) }
        public func encode(to encoder: CREncoder) throws { try value.encode(to: encoder) }
        public func visitReferences(_ visitor: any ReferenceVisitor) { value.visitReferences(visitor) }
        public func canMerge(delta: Delta) -> Bool { true }
        public mutating func merge(delta: Delta) -> Bool {
            guard delta.value.crIsGreater(than: value) else { return false }
            value = delta.value
            return true
        }
    }

    private var _value: Value

    public var wrappedValue: Value {
        get { _value }
        set {
            if newValue.crIsGreater(than: _value) {
                _value = newValue
            }
        }
    }

    public var projectedValue: CRMaxRegister<Value> {
        get { self }
        set { self = newValue }
    }

    public init(wrappedValue: Value) { self._value = wrappedValue }
    public init(_ value: Value) { self._value = value }

    public init(from decoder: CRDecoder) throws {
        self._value = try Value(from: decoder)
    }

    public func encode(to encoder: CREncoder) throws {
        try _value.encode(to: encoder)
    }

    public init(defaultState: ()) throws {
        self._value = try Value(defaultState: ())
    }

    public var isDefaultState: Bool { _value.isDefaultState }

    public func visitReferences(_ visitor: any ReferenceVisitor) {
        _value.visitReferences(visitor)
    }

    public func copy(renamingReferences map: inout [CRKeyPath: CRKeyPath]) -> CRMaxRegister<Value> {
        CRMaxRegister(_value.copy(renamingReferences: &map))
    }

    public func observableDifference(
        from other: CRMaxRegister<Value>,
        with differencer: (any ReferenceDifferencer)?
    ) -> Value.ObservableDifference? {
        _value.observableDifference(from: other._value, with: differencer)
    }

    public mutating func merge(_ other: CRMaxRegister<Value>) {
        _ = merge(other) as MergeResult
    }

    public mutating func merge(_ other: CRMaxRegister<Value>) -> MergeResult {
        if other._value.crIsGreater(than: _value) {
            _value = other._value
            return .merged
        }
        return .unchanged
    }

    public func actionUndoingDifference(from other: CRMaxRegister<Value>) -> Value? {
        hasDelta(from: other) ? other._value : nil
    }

    public mutating func apply(_ action: Value?) {
        if let action { _value = action }
    }

    public func hasDelta(from other: CRMaxRegister<Value>) -> Bool {
        _value.crIsGreater(than: other._value) || other._value.crIsGreater(than: _value)
    }

    public func delta(_ context: CRContext, from other: CRMaxRegister<Value>) -> Delta? {
        _value.crIsGreater(than: other._value) ? Delta(value: _value) : nil
    }

    public func canMerge(delta: Delta) -> Bool { true }

    public mutating func merge(delta: Delta) -> Bool {
        guard delta.value.crIsGreater(than: _value) else { return false }
        _value = delta.value
        return true
    }

    public func newRefs(from other: CRMaxRegister<Value>) -> Set<CRKeyPath> { [] }
}
