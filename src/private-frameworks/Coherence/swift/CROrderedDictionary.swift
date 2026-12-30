// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@preconcurrency import Foundation

// MARK: - CROrderedDictionary

public struct CROrderedDictionary<Key: CRValue & Hashable, Value: CRDT>: CRDT, Sequence {
    public typealias Partial = Delta

    public struct Iterator: IteratorProtocol {
        private let entries: [(key: Key, value: Value)]
        private var idx: Int = 0
        internal init(_ entries: [(key: Key, value: Value)]) { self.entries = entries }
        public mutating func next() -> (key: Key, value: Value)? {
            guard idx < entries.count else { return nil }
            defer { idx += 1 }
            return entries[idx]
        }
    }

    public struct MutatingAction {
        internal var snapshot: [(key: Key, value: Value)]
    }

    public struct ObservableDifference {
        public let addedKeys: Set<Key>
        public let removedKeys: Set<Key>
        public let moved: [Move]
        public let contents: [Key: Value.ObservableDifference]
    }

    public struct Delta: PartialCRDT {
        internal var entries: [(key: Key, value: Value)]
        public init(entries: [(key: Key, value: Value)] = []) { self.entries = entries }
        public init(from decoder: CRDecoder) throws {
            let count = try decoder.valueContainer().readCount()
            var out: [(key: Key, value: Value)] = []
            for _ in 0..<count {
                let k = try Key(from: decoder)
                let v = try Value(from: decoder)
                out.append((key: k, value: v))
            }
            self.entries = out
        }
        public func encode(to encoder: CREncoder) throws {
            try encoder.valueContainer().encode(Int64(entries.count))
            for (k, v) in entries {
                try k.encode(to: encoder)
                try v.encode(to: encoder)
            }
        }
        public func visitReferences(_ visitor: any ReferenceVisitor) {
            for (k, v) in entries {
                k.visitReferences(visitor)
                v.visitReferences(visitor)
            }
        }
        public func canMerge(delta: Delta) -> Bool { true }
        public mutating func merge(delta: Delta) -> Bool {
            var changed = false
            for (k, v) in delta.entries {
                if let idx = entries.firstIndex(where: { $0.key == k }) {
                    let res: MergeResult = entries[idx].value.merge(v)
                    if res.changed { changed = true }
                } else {
                    entries.append((key: k, value: v))
                    changed = true
                }
            }
            return changed
        }
    }

    private var entries: [(key: Key, value: Value)] = []
    private var totalInsertions: Int = 0

    public init() {}

    public var count: Int { entries.count }
    public var insertionCount: Int { totalInsertions }
    public func makeIterator() -> Iterator { Iterator(entries) }
    public func contains(_ key: Key) -> Bool { entries.contains(where: { $0.key == key }) }

    public subscript(key: Key) -> Value? {
        entries.first(where: { $0.key == key })?.value
    }

    public subscript(index: Int) -> Value {
        entries[index].value
    }

    public mutating func append(value: Value, forKey key: Key) {
        if let idx = entries.firstIndex(where: { $0.key == key }) {
            entries[idx].value = value
        } else {
            entries.append((key: key, value: value))
            totalInsertions += 1
        }
    }

    public mutating func insert(value: Value, forKey key: Key, at index: Int) {
        var target = Swift.max(0, Swift.min(index, entries.count))
        if let existing = entries.firstIndex(where: { $0.key == key }) {
            entries.remove(at: existing)
            if existing < target { target -= 1 }
        } else {
            totalInsertions += 1
        }
        entries.insert((key: key, value: value), at: Swift.max(0, Swift.min(target, entries.count)))
    }

    public mutating func removeValue(forKey key: Key) {
        entries.removeAll { $0.key == key }
    }

    public mutating func move(from source: Int, to destination: Int) {
        guard entries.indices.contains(source) else { return }
        let entry = entries.remove(at: source)
        let clamped = Swift.max(0, Swift.min(destination, entries.count))
        entries.insert(entry, at: clamped)
    }

    public func index(where predicate: ((key: Key, value: Value)) throws -> Bool) rethrows -> Int? {
        try entries.firstIndex(where: predicate)
    }

    public func _map<T>(_ transform: ((key: Key, value: Value)) throws -> T) rethrows -> [T] {
        try entries.map(transform)
    }

    public static func == (lhs: CROrderedDictionary<Key, Value>, rhs: CROrderedDictionary<Key, Value>) -> Bool {
        guard lhs.entries.count == rhs.entries.count else { return false }
        for (a, b) in zip(lhs.entries, rhs.entries) {
            if a.key != b.key || a.value != b.value { return false }
        }
        return true
    }

    public init(from decoder: CRDecoder) throws {
        let count = try decoder.valueContainer().readCount()
        for _ in 0..<count {
            let k = try Key(from: decoder)
            let v = try Value(from: decoder)
            append(value: v, forKey: k)
        }
    }

    public func encode(to encoder: CREncoder) throws {
        try encoder.valueContainer().encode(Int64(entries.count))
        for (k, v) in entries {
            try k.encode(to: encoder)
            try v.encode(to: encoder)
        }
    }

    public init(defaultState: ()) throws { self.entries = [] }
    public var isDefaultState: Bool { entries.isEmpty }

    public func visitReferences(_ visitor: any ReferenceVisitor) {
        for (k, v) in entries {
            k.visitReferences(visitor)
            v.visitReferences(visitor)
        }
    }

    public func observableDifference(
        from other: CROrderedDictionary<Key, Value>,
        with differencer: (any ReferenceDifferencer)?
    ) -> ObservableDifference? {
        guard self != other else { return nil }
        let myKeys = Set(entries.map(\.key))
        let otherKeys = Set(other.entries.map(\.key))
        let added = myKeys.subtracting(otherKeys)
        let removed = otherKeys.subtracting(myKeys)
        var moves: [Move] = []
        var contents: [Key: Value.ObservableDifference] = [:]
        for (newIdx, entry) in entries.enumerated() {
            if let oldIdx = other.entries.firstIndex(where: { $0.key == entry.key }) {
                if oldIdx != newIdx { moves.append(Move(from: oldIdx, to: newIdx)) }
                if let diff = entry.value.observableDifference(from: other.entries[oldIdx].value, with: differencer) {
                    contents[entry.key] = diff
                }
            }
        }
        return ObservableDifference(addedKeys: added, removedKeys: removed, moved: moves, contents: contents)
    }

    public func copy(renamingReferences map: inout [CRKeyPath: CRKeyPath]) -> CROrderedDictionary<Key, Value> {
        var copy = CROrderedDictionary<Key, Value>()
        for (k, v) in entries {
            copy.append(value: v.copy(renamingReferences: &map), forKey: k.copy(renamingReferences: &map))
        }
        return copy
    }

    public mutating func merge(_ other: CROrderedDictionary<Key, Value>) { _ = merge(other) as MergeResult }
    public mutating func merge(_ other: CROrderedDictionary<Key, Value>) -> MergeResult {
        var changed = false
        for (k, v) in other.entries {
            if let idx = entries.firstIndex(where: { $0.key == k }) {
                let res: MergeResult = entries[idx].value.merge(v)
                if res.changed { changed = true }
            } else {
                append(value: v, forKey: k)
                changed = true
            }
        }
        return MergeResult(changed: changed)
    }

    public func actionUndoingDifference(from other: CROrderedDictionary<Key, Value>) -> MutatingAction? {
        self == other ? nil : MutatingAction(snapshot: other.entries)
    }

    public mutating func apply(_ action: MutatingAction?) {
        if let action { entries = action.snapshot }
    }

    public func hasDelta(from other: CROrderedDictionary<Key, Value>) -> Bool { self != other }

    public func delta(_ context: CRContext, from other: CROrderedDictionary<Key, Value>) -> Delta? {
        self == other ? nil : Delta(entries: entries)
    }

    public func canMerge(delta: Delta) -> Bool { true }
    public mutating func merge(delta: Delta) -> Bool {
        var changed = false
        for (k, v) in delta.entries {
            if let idx = entries.firstIndex(where: { $0.key == k }) {
                let res: MergeResult = entries[idx].value.merge(v)
                if res.changed { changed = true }
            } else {
                append(value: v, forKey: k)
                changed = true
            }
        }
        return changed
    }

    public func newRefs(from other: CROrderedDictionary<Key, Value>) -> Set<CRKeyPath> { [] }
}
