// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@preconcurrency import Foundation

// MARK: - CRDictionary

public struct CRDictionary<Key: CRValue & Hashable, Value: CRDT>: CRDT, Sequence, Collection {
    public typealias Partial = Delta

    public struct Index: Comparable {
        internal let position: Int
        public static func < (lhs: Index, rhs: Index) -> Bool { lhs.position < rhs.position }
    }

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
        internal var snapshot: [(Key, Value)]
    }

    public struct ObservableDifference {
        public let addedKeys: Set<Key>
        public let removedKeys: Set<Key>
        public let contents: [Key: Value.ObservableDifference]

        // ABI compatibility entry point for the protocol-qualified getter symbol.
        @_silgen_name("$s9Coherence12CRDictionaryV20ObservableDifferenceV8contentsSDyxAdA6CRTypePQy_Gvg")
        public func _coherence_abi_contents() -> [Key: Value.ObservableDifference] {
            contents
        }

        public init(
            addedKeys: Set<Key> = [],
            removedKeys: Set<Key> = [],
            contents: [Key: Value.ObservableDifference] = [:]
        ) {
            self.addedKeys = addedKeys
            self.removedKeys = removedKeys
            self.contents = contents
        }
    }

    public struct Delta: PartialCRDT {
        internal var entries: [(Key, Value)]
        public init(entries: [(Key, Value)] = []) { self.entries = entries }
        public init(from decoder: CRDecoder) throws {
            let count = try decoder.valueContainer().readCount()
            var out: [(Key, Value)] = []
            for _ in 0..<count {
                let k = try Key(from: decoder)
                let v = try Value(from: decoder)
                out.append((k, v))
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
                if let idx = entries.firstIndex(where: { $0.0 == k }) {
                    let res: MergeResult = entries[idx].1.merge(v)
                    if res.changed { changed = true }
                } else {
                    entries.append((k, v))
                    changed = true
                }
            }
            return changed
        }
    }

    private var entries: [(key: Key, value: Value)] = []

    public init() {}

    public var count: Int { entries.count }
    public var startIndex: Index { Index(position: 0) }
    public var endIndex: Index { Index(position: entries.count) }
    public func index(after i: Index) -> Index { Index(position: i.position + 1) }
    public subscript(position: Index) -> (key: Key, value: Value) { entries[position.position] }
    public func makeIterator() -> Iterator { Iterator(entries) }

    public subscript(key: Key) -> Value? {
        get { entries.first(where: { $0.key == key })?.value }
        set {
            if let value = newValue {
                if let idx = entries.firstIndex(where: { $0.key == key }) {
                    entries[idx].value = value
                } else {
                    entries.append((key: key, value: value))
                }
            } else {
                entries.removeAll { $0.key == key }
            }
        }
    }

    @discardableResult
    public mutating func removeValue(forKey key: Key) -> Value? {
        guard let idx = entries.firstIndex(where: { $0.key == key }) else { return nil }
        return entries.remove(at: idx).value
    }

    public static func == (lhs: CRDictionary<Key, Value>, rhs: CRDictionary<Key, Value>) -> Bool {
        guard lhs.entries.count == rhs.entries.count else { return false }
        for (k, v) in lhs.entries {
            guard let rv = rhs[k], rv == v else { return false }
        }
        return true
    }

    public init(from decoder: CRDecoder) throws {
        let count = try decoder.valueContainer().readCount()
        for _ in 0..<count {
            let k = try Key(from: decoder)
            let v = try Value(from: decoder)
            self[k] = v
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
        from other: CRDictionary<Key, Value>,
        with differencer: (any ReferenceDifferencer)?
    ) -> ObservableDifference? {
        let myKeys = Set(entries.map(\.key))
        let otherKeys = Set(other.entries.map(\.key))
        let added = myKeys.subtracting(otherKeys)
        let removed = otherKeys.subtracting(myKeys)
        var changedContents: [Key: Value.ObservableDifference] = [:]
        for (k, v) in entries {
            if let ov = other[k], let diff = v.observableDifference(from: ov, with: differencer) {
                changedContents[k] = diff
            }
        }
        if added.isEmpty && removed.isEmpty && changedContents.isEmpty { return nil }
        return ObservableDifference(addedKeys: added, removedKeys: removed, contents: changedContents)
    }

    public func copy(renamingReferences map: inout [CRKeyPath: CRKeyPath]) -> CRDictionary<Key, Value> {
        var copy = CRDictionary<Key, Value>()
        for (k, v) in entries {
            copy[k.copy(renamingReferences: &map)] = v.copy(renamingReferences: &map)
        }
        return copy
    }

    public mutating func merge(_ other: CRDictionary<Key, Value>) { _ = merge(other) as MergeResult }
    public mutating func merge(_ other: CRDictionary<Key, Value>) -> MergeResult {
        var changed = false
        for (k, v) in other.entries {
            if let idx = entries.firstIndex(where: { $0.key == k }) {
                let res: MergeResult = entries[idx].value.merge(v)
                if res.changed { changed = true }
            } else {
                entries.append((key: k, value: v))
                changed = true
            }
        }
        return MergeResult(changed: changed)
    }

    public func actionUndoingDifference(from other: CRDictionary<Key, Value>) -> MutatingAction? {
        self == other ? nil : MutatingAction(snapshot: other.entries.map { ($0.key, $0.value) })
    }

    public mutating func apply(_ action: MutatingAction?) {
        if let action { entries = action.snapshot.map { (key: $0.0, value: $0.1) } }
    }

    public func hasDelta(from other: CRDictionary<Key, Value>) -> Bool { self != other }

    public func delta(_ context: CRContext, from other: CRDictionary<Key, Value>) -> Delta? {
        var diff: [(Key, Value)] = []
        for (k, v) in entries {
            if let ov = other[k] {
                if v.hasDelta(from: ov) { diff.append((k, v)) }
            } else {
                diff.append((k, v))
            }
        }
        return diff.isEmpty ? nil : Delta(entries: diff)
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

    public func newRefs(from other: CRDictionary<Key, Value>) -> Set<CRKeyPath> { [] }
}
