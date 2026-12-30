// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@preconcurrency import Foundation

// MARK: - CRSet

public struct CRSet<Element: CRValue & Hashable>: CRDT, Collection {
    public typealias ObservableDifference = CRValueObservableDifference
    public typealias MutatingAction = Set<Element>
    public typealias Partial = Delta

    public struct Index: Comparable {
        internal let position: Int
        public static func < (lhs: Index, rhs: Index) -> Bool { lhs.position < rhs.position }
    }

    public struct Delta: PartialCRDT {
        internal var elements: [Element]
        public init(elements: [Element] = []) { self.elements = elements }
        public init(from decoder: CRDecoder) throws { self.elements = try [Element](from: decoder) }
        public func encode(to encoder: CREncoder) throws { try elements.encode(to: encoder) }
        public func visitReferences(_ visitor: any ReferenceVisitor) {
            for e in elements { e.visitReferences(visitor) }
        }
        public func canMerge(delta: Delta) -> Bool { true }
        public mutating func merge(delta: Delta) -> Bool {
            var changed = false
            for e in delta.elements where !elements.contains(e) {
                elements.append(e)
                changed = true
            }
            return changed
        }
    }

    private var storage: [Element] = []

    public init() {}

    public var isEmpty: Bool { storage.isEmpty }
    public var startIndex: Index { Index(position: 0) }
    public var endIndex: Index { Index(position: storage.count) }

    public func index(after i: Index) -> Index { Index(position: i.position + 1) }
    public subscript(position: Index) -> Element { storage[position.position] }

    public mutating func insert(_ element: Element) {
        if !storage.contains(element) { storage.append(element) }
    }

    public mutating func remove(_ element: Element) -> Element? {
        guard let idx = storage.firstIndex(of: element) else { return nil }
        return storage.remove(at: idx)
    }

    public init(from decoder: CRDecoder) throws {
        let decoded = try [Element](from: decoder)
        self.storage = []
        for e in decoded { insert(e) }
    }
    public func encode(to encoder: CREncoder) throws { try storage.encode(to: encoder) }
    public init(defaultState: ()) throws { self.storage = [] }
    public var isDefaultState: Bool { storage.isEmpty }

    public func visitReferences(_ visitor: any ReferenceVisitor) {
        for e in storage { e.visitReferences(visitor) }
    }

    public func observableDifference(
        from other: CRSet<Element>,
        with differencer: (any ReferenceDifferencer)?
    ) -> CRValueObservableDifference? {
        Set(storage) == Set(other.storage) ? nil : .changed
    }

    public func copy(renamingReferences map: inout [CRKeyPath: CRKeyPath]) -> CRSet<Element> {
        var copy = CRSet<Element>()
        for e in storage { copy.insert(e.copy(renamingReferences: &map)) }
        return copy
    }

    public static func == (lhs: CRSet<Element>, rhs: CRSet<Element>) -> Bool {
        Set(lhs.storage) == Set(rhs.storage)
    }

    public mutating func merge(_ other: CRSet<Element>) { _ = merge(other) as MergeResult }
    public mutating func merge(_ other: CRSet<Element>) -> MergeResult {
        var changed = false
        for e in other.storage where !storage.contains(e) {
            storage.append(e)
            changed = true
        }
        return MergeResult(changed: changed)
    }

    public func actionUndoingDifference(from other: CRSet<Element>) -> Set<Element>? {
        self == other ? nil : Set(other.storage)
    }

    public mutating func apply(_ action: Set<Element>?) {
        if let action { storage = Array(action) }
    }

    public func hasDelta(from other: CRSet<Element>) -> Bool { self != other }

    public func delta(_ context: CRContext, from other: CRSet<Element>) -> Delta? {
        let diff = storage.filter { !other.storage.contains($0) }
        return diff.isEmpty ? nil : Delta(elements: diff)
    }

    public func canMerge(delta: Delta) -> Bool { true }
    public mutating func merge(delta: Delta) -> Bool {
        var changed = false
        for e in delta.elements where !storage.contains(e) {
            storage.append(e)
            changed = true
        }
        return changed
    }

    public func newRefs(from other: CRSet<Element>) -> Set<CRKeyPath> { [] }
}

// MARK: - CROrderedSet

public struct CROrderedSet<Element: CRValue & Hashable>:
    CRDT, Sequence, Collection, BidirectionalCollection, RandomAccessCollection, RangeReplaceableCollection
{
    public typealias Partial = Delta

    public struct MutatingAction {
        internal var snapshot: [Element]
    }

    public struct ObservableDifference: Equatable {
        public var moved: [Move]
        public var inserted: [Element]
        public var removed: [Element]

        public init(moved: [Move] = [], inserted: [Element] = [], removed: [Element] = []) {
            self.moved = moved
            self.inserted = inserted
            self.removed = removed
        }
    }

    public struct Delta: PartialCRDT {
        internal var elements: [Element]
        public init(elements: [Element] = []) { self.elements = elements }
        public init(from decoder: CRDecoder) throws { self.elements = try [Element](from: decoder) }
        public func encode(to encoder: CREncoder) throws { try elements.encode(to: encoder) }
        public func visitReferences(_ visitor: any ReferenceVisitor) {
            for e in elements { e.visitReferences(visitor) }
        }
        public func canMerge(delta: Delta) -> Bool { true }
        public mutating func merge(delta: Delta) -> Bool {
            guard delta.elements != elements else { return false }
            elements = delta.elements
            return true
        }
    }

    public struct Iterator: IteratorProtocol {
        private let items: [Element]
        private var idx: Int = 0
        internal init(_ items: [Element]) { self.items = items }
        public mutating func next() -> Element? {
            guard idx < items.count else { return nil }
            defer { idx += 1 }
            return items[idx]
        }
    }

    private var storage: [Element] = []

    public init() {}

    public init<S: Sequence>(_ sequence: S) where S.Element == Element {
        append(contentsOf: sequence)
    }

    public var startIndex: Int { 0 }
    public var endIndex: Int { storage.count }
    public var count: Int { storage.count }
    public subscript(position: Int) -> Element { storage[position] }
    public func makeIterator() -> Iterator { Iterator(storage) }

    public static func == (lhs: CROrderedSet<Element>, rhs: CROrderedSet<Element>) -> Bool {
        lhs.storage == rhs.storage
    }

    public func contains(_ element: Element) -> Bool { storage.contains(element) }

    public func index(where predicate: (Element) throws -> Bool) rethrows -> Int? {
        try storage.firstIndex(where: predicate)
    }

    public func map<T>(_ transform: (Element) throws -> T) rethrows -> [T] {
        try storage.map(transform)
    }

    public mutating func append(_ newElement: Element) {
        if !storage.contains(newElement) {
            storage.append(newElement)
        }
    }

    public mutating func append<S: Sequence>(contentsOf newElements: S) where S.Element == Element {
        for e in newElements { append(e) }
    }

    public mutating func insert(_ newElement: Element, at index: Int) {
        var target = Swift.max(0, Swift.min(index, storage.count))
        if let existing = storage.firstIndex(of: newElement) {
            storage.remove(at: existing)
            if existing < target { target -= 1 }
        }
        storage.insert(newElement, at: Swift.max(0, Swift.min(target, storage.count)))
    }

    public mutating func insert<S: Sequence>(contentsOf newElements: S, at index: Int) where S.Element == Element {
        var unique: [Element] = []
        var seen: Set<Element> = []
        for e in newElements where seen.insert(e).inserted {
            unique.append(e)
        }
        var target = Swift.max(0, Swift.min(index, storage.count))
        for e in unique {
            if let existing = storage.firstIndex(of: e) {
                storage.remove(at: existing)
                if existing < target { target -= 1 }
            }
        }
        let clamped = Swift.max(0, Swift.min(target, storage.count))
        storage.insert(contentsOf: unique, at: clamped)
    }

    public mutating func move(from source: Int, to destination: Int) {
        guard storage.indices.contains(source) else { return }
        let item = storage.remove(at: source)
        let clamped = Swift.max(0, Swift.min(destination, storage.count))
        storage.insert(item, at: clamped)
    }

    public mutating func remove(at index: Int) {
        guard storage.indices.contains(index) else { return }
        storage.remove(at: index)
    }

    public mutating func remove(_ element: Element) -> Element? {
        guard let idx = storage.firstIndex(of: element) else { return nil }
        return storage.remove(at: idx)
    }

    public mutating func removeAll() { storage.removeAll() }

    public mutating func removeAll(where shouldBeRemoved: (Element) throws -> Bool) rethrows {
        try storage.removeAll(where: shouldBeRemoved)
    }

    public mutating func replaceSubrange<C: Collection>(
        _ subrange: Range<Int>,
        with newElements: C
    ) where C.Element == Element {
        storage.replaceSubrange(subrange, with: newElements)
        var seen: Set<Element> = []
        storage = storage.filter { seen.insert($0).inserted }
    }

    public init(from decoder: CRDecoder) throws {
        self.init(try [Element](from: decoder))
    }

    public func encode(to encoder: CREncoder) throws { try storage.encode(to: encoder) }
    public init(defaultState: ()) throws { self.storage = [] }
    public var isDefaultState: Bool { storage.isEmpty }

    public func visitReferences(_ visitor: any ReferenceVisitor) {
        for e in storage { e.visitReferences(visitor) }
    }

    public func observableDifference(
        from other: CROrderedSet<Element>,
        with differencer: (any ReferenceDifferencer)?
    ) -> ObservableDifference? {
        guard storage != other.storage else { return nil }
        let oldSet = Set(other.storage)
        let newSet = Set(storage)
        let inserted = storage.filter { !oldSet.contains($0) }
        let removed = other.storage.filter { !newSet.contains($0) }
        var moves: [Move] = []
        for (newIdx, elem) in storage.enumerated() {
            if let oldIdx = other.storage.firstIndex(of: elem), oldIdx != newIdx {
                moves.append(Move(from: oldIdx, to: newIdx))
            }
        }
        return ObservableDifference(moved: moves, inserted: inserted, removed: removed)
    }

    public func copy(renamingReferences map: inout [CRKeyPath: CRKeyPath]) -> CROrderedSet<Element> {
        CROrderedSet(storage.map { $0.copy(renamingReferences: &map) })
    }

    public mutating func merge(_ other: CROrderedSet<Element>) { _ = merge(other) as MergeResult }
    public mutating func merge(_ other: CROrderedSet<Element>) -> MergeResult {
        var changed = false
        for e in other.storage where !storage.contains(e) {
            storage.append(e)
            changed = true
        }
        return MergeResult(changed: changed)
    }

    public func actionUndoingDifference(from other: CROrderedSet<Element>) -> MutatingAction? {
        storage == other.storage ? nil : MutatingAction(snapshot: other.storage)
    }

    public mutating func apply(_ action: MutatingAction?) {
        if let action { storage = action.snapshot }
    }

    public func hasDelta(from other: CROrderedSet<Element>) -> Bool { storage != other.storage }

    public func delta(_ context: CRContext, from other: CROrderedSet<Element>) -> Delta? {
        storage == other.storage ? nil : Delta(elements: storage)
    }

    public func canMerge(delta: Delta) -> Bool { true }
    public mutating func merge(delta: Delta) -> Bool {
        var changed = false
        for e in delta.elements where !storage.contains(e) {
            storage.append(e)
            changed = true
        }
        return changed
    }

    public func newRefs(from other: CROrderedSet<Element>) -> Set<CRKeyPath> { [] }
}
