// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@preconcurrency import Foundation

public struct CursorRange<Bound: Equatable>: Equatable {
    public var lowerBound: Bound
    public var upperBound: Bound

    public init(lowerBound: Bound, upperBound: Bound) {
        self.lowerBound = lowerBound
        self.upperBound = upperBound
    }
}

public protocol CRAttributeStringDecodingKey {
    static func loadAttribute(from decoder: CRDecoder) throws -> AnyCRValue
}

public protocol CRAttributeStringKey: CRAttributeStringDecodingKey {
    associatedtype Value: CRValue & Hashable
    static var name: String { get }
}

extension CRAttributeStringKey {
    public static func loadAttribute(from decoder: CRDecoder) throws -> AnyCRValue {
        let decoded = try Value(from: decoder)
        return AnyCRValue(erasing: decoded)
    }
}

public protocol CRAttributeStringAttributeScope {
    static var attributeTypes: [String: any CRAttributeStringDecodingKey.Type] { get }
}

public struct CRAttributedString<Scope: CRAttributeStringAttributeScope>: CRDT, CRType, Equatable {
    public typealias Partial = Delta

    @dynamicMemberLookup
    public struct Attributes: Equatable {
        internal var storage: [String: AnyCRValue] = [:]

        public init() {}
        internal init(storage: [String: AnyCRValue]) {
            self.storage = storage
        }

        public subscript<K: CRAttributeStringKey>(
            dynamicMember keyPath: WritableKeyPath<Scope, K>
        ) -> K.Value? {
            get { storage[K.name]?.unwrap(as: K.Value.self) }
            set {
                if let val = newValue {
                    storage[K.name] = AnyCRValue(erasing: val)
                } else {
                    storage.removeValue(forKey: K.name)
                }
            }
        }

        public static func == (lhs: Attributes, rhs: Attributes) -> Bool {
            lhs.storage == rhs.storage
        }
    }

    public struct Runs: Sequence, IteratorProtocol {
        @dynamicMemberLookup
        public struct Run {
            public let range: Range<Int>
            public let attributes: Attributes

            internal init(range: Range<Int>, attributes: Attributes) {
                self.range = range
                self.attributes = attributes
            }

            public subscript<K: CRAttributeStringKey>(
                dynamicMember keyPath: WritableKeyPath<Scope, K>
            ) -> K.Value? {
                attributes[dynamicMember: keyPath]
            }
        }

        private let items: [Run]
        private var index: Int = 0

        internal init(items: [Run]) {
            self.items = items
        }
        public mutating func next() -> Run? {
            guard index < items.count else { return nil }
            defer { index += 1 }
            return items[index]
        }
    }

    @dynamicMemberLookup
    public struct Substring {
        internal let text: String
        internal let perCharAttributes: [Attributes]

        internal init(text: String, perCharAttributes: [Attributes]) {
            self.text = text
            self.perCharAttributes = perCharAttributes
        }
        public var attributedString: NSAttributedString {
            NSAttributedString(string: text)
        }
        public var runs: Runs {
            Runs(items: CRAttributedString.buildRuns(from: perCharAttributes))
        }

        public subscript<K: CRAttributeStringKey>(
            dynamicMember keyPath: WritableKeyPath<Scope, K>
        ) -> K.Value? {
            guard let first = perCharAttributes.first else { return nil }
            return first[dynamicMember: keyPath]
        }
    }

    public struct Cursor: CRValue, Equatable {
        public typealias ObservableDifference = CRValueObservableDifference

        internal var index: Int
        internal var affinity: CRAffinity

        internal init(index: Int, affinity: CRAffinity) {
            self.index = index
            self.affinity = affinity
        }

        public static func == (lhs: Cursor, rhs: Cursor) -> Bool {
            lhs.index == rhs.index && lhs.affinity == rhs.affinity
        }
        public init(from decoder: CRDecoder) throws {
            self.index = Int(try decoder.valueContainer().decode(Int64.self))
            let rawAff = Int(try decoder.valueContainer().decode(Int64.self))
            self.affinity = CRAffinity(rawValue: rawAff) ?? .after
        }
        public func encode(to encoder: CREncoder) throws {
            try encoder.valueContainer().encode(Int64(index))
            try encoder.valueContainer().encode(Int64(affinity.rawValue))
        }
    }

    public struct MutatingAction {
        internal var text: String
        internal var perCharAttributes: [Attributes]
    }

    public struct ObservableDifference {
        public enum Edit: Equatable {
            case inserted(Range<Int>)
            case removed(Range<Int>)
            case attributesChanged(Range<Int>)
        }

        public let edits: [Edit]

        public init(edits: [Edit]) {
            self.edits = edits
        }
    }

    public struct Delta: PartialCRDT {
        internal var text: String
        internal var perCharAttributes: [Attributes]

        public init(text: String = "", perCharAttributes: [Attributes] = []) {
            self.text = text
            self.perCharAttributes = CRAttributedString.normalizedAttributes(perCharAttributes, count: text.utf16.count)
        }
        public init(from decoder: CRDecoder) throws {
            (self.text, self.perCharAttributes) = try CRAttributedString.decodeContent(from: decoder)
        }
        public func encode(to encoder: CREncoder) throws {
            try CRAttributedString.encodeContent(text, perCharAttributes, to: encoder)
        }
        public func visitReferences(_ visitor: any ReferenceVisitor) {}
        public func canMerge(delta: Delta) -> Bool { true }
        public mutating func merge(delta: Delta) -> Bool {
            guard delta.text != text || delta.perCharAttributes != perCharAttributes else { return false }
            text = delta.text
            perCharAttributes = delta.perCharAttributes
            return true
        }
    }

    private var text: String
    private var perCharAttributes: [Attributes]

    public init() {
        self.text = ""
        self.perCharAttributes = []
    }
    public init(_ string: String) {
        self.text = string
        self.perCharAttributes = Array(repeating: Attributes(), count: string.utf16.count)
    }
    public init(_ attributedString: NSAttributedString) {
        self.init(attributedString.string)
    }
    public init(_ substring: Substring) {
        self.text = substring.text
        self.perCharAttributes = substring.perCharAttributes
    }
    public var count: Int {
        text.utf16.count
    }
    public var attributedString: NSAttributedString {
        NSAttributedString(string: text)
    }
    public var runs: Runs {
        Runs(items: Self.buildRuns(from: perCharAttributes))
    }

    public subscript(range: Range<Int>) -> Substring {
        let len = count
        let lo = Swift.max(0, Swift.min(range.lowerBound, len))
        let hi = Swift.max(lo, Swift.min(range.upperBound, len))
        let startIdx = text.utf16.index(text.utf16.startIndex, offsetBy: lo)
        let endIdx = text.utf16.index(text.utf16.startIndex, offsetBy: hi)
        let subText = String(decoding: text.utf16[startIdx..<endIdx], as: UTF16.self)
        let subAttrs = Array(perCharAttributes[lo..<hi])
        return Substring(text: subText, perCharAttributes: subAttrs)
    }
    public func attributes(at location: Int, effectiveRange: UnsafeMutablePointer<NSRange>?) -> Attributes {
        let len = count
        guard location >= 0 && location < len else {
            effectiveRange?.pointee = NSRange(location: 0, length: 0)
            return Attributes()
        }
        let target = perCharAttributes[location]
        var start = location
        while start > 0 && perCharAttributes[start - 1] == target { start -= 1 }
        var end = location + 1
        while end < len && perCharAttributes[end] == target { end += 1 }
        effectiveRange?.pointee = NSRange(location: start, length: end - start)
        return target
    }
    public mutating func addAttributes(_ attributes: Attributes, range: NSRange) {
        let len = count
        guard range.location >= 0, range.length > 0, range.location < len else { return }
        let lo = range.location, hi = lo + Swift.min(len - lo, range.length)
        for i in lo..<hi {
            for (k, v) in attributes.storage { perCharAttributes[i].storage[k] = v }
        }
    }
    public mutating func setAttributes(_ attributes: Attributes?, range: NSRange) {
        let len = count
        guard range.location >= 0, range.length > 0, range.location < len else { return }
        let lo = range.location, hi = lo + Swift.min(len - lo, range.length)
        let replacement = attributes ?? Attributes()
        for i in lo..<hi { perCharAttributes[i] = replacement }
    }
    public mutating func replaceSubrange(_ subrange: Range<Int>, with replacement: String) {
        let len = count
        let lo = Swift.max(0, Swift.min(subrange.lowerBound, len))
        let hi = Swift.max(lo, Swift.min(subrange.upperBound, len))
        let inherited = lo < perCharAttributes.count ? perCharAttributes[lo] : (perCharAttributes.last ?? Attributes())
        var units = Array(text.utf16)
        let repUnits = Array(replacement.utf16)
        units.replaceSubrange(lo..<hi, with: repUnits)
        text = String(decoding: units, as: UTF16.self)
        perCharAttributes.replaceSubrange(lo..<hi, with: repeatElement(inherited, count: repUnits.count))
    }
    public func cursor(at index: Int, affinity: CRAffinity) -> Cursor {
        Cursor(index: Swift.max(0, Swift.min(index, count)), affinity: affinity)
    }
    public func cursor(range: Range<Int>) -> CursorRange<Cursor> {
        CursorRange(
            lowerBound: cursor(at: range.lowerBound, affinity: .after),
            upperBound: cursor(at: range.upperBound, affinity: .before)
        )
    }
    public func index(of cursor: Cursor) -> Int? {
        guard cursor.index >= 0 && cursor.index <= count else { return nil }
        return cursor.index
    }
    public func range(of cursorRange: CursorRange<Cursor>) -> Range<Int>? {
        guard let lo = index(of: cursorRange.lowerBound),
              let hi = index(of: cursorRange.upperBound),
              lo <= hi else { return nil }
        return lo..<hi
    }

    public static func == (lhs: CRAttributedString<Scope>, rhs: CRAttributedString<Scope>) -> Bool {
        lhs.text == rhs.text && lhs.perCharAttributes == rhs.perCharAttributes
    }
    public init(from decoder: CRDecoder) throws {
        (self.text, self.perCharAttributes) = try Self.decodeContent(from: decoder)
    }
    public func encode(to encoder: CREncoder) throws {
        try Self.encodeContent(text, perCharAttributes, to: encoder)
    }
    public init(defaultState: ()) throws { self.init() }
    public var isDefaultState: Bool { text.isEmpty }
    public func observableDifference(
        from other: CRAttributedString<Scope>,
        with differencer: (any ReferenceDifferencer)?
    ) -> ObservableDifference? {
        guard self != other else { return nil }
        var edits: [ObservableDifference.Edit] = []
        if text != other.text {
            if !other.text.isEmpty { edits.append(.removed(0..<other.count)) }
            if !text.isEmpty { edits.append(.inserted(0..<count)) }
        } else {
            edits.append(.attributesChanged(0..<count))
        }
        return ObservableDifference(edits: edits)
    }
    public mutating func merge(_ other: CRAttributedString<Scope>) {
        _ = merge(other) as MergeResult
    }
    public mutating func merge(_ other: CRAttributedString<Scope>) -> MergeResult {
        guard self != other else { return .unchanged }
        if text.isEmpty {
            self = other
            return .merged
        }
        return .unchanged
    }
    public func actionUndoingDifference(from other: CRAttributedString<Scope>) -> MutatingAction? {
        self == other ? nil : MutatingAction(text: other.text, perCharAttributes: other.perCharAttributes)
    }
    public mutating func apply(_ action: MutatingAction?) {
        if let action {
            text = action.text
            perCharAttributes = action.perCharAttributes
        }
    }
    public func hasDelta(from other: CRAttributedString<Scope>) -> Bool { self != other }
    public func delta(_ context: CRContext, from other: CRAttributedString<Scope>) -> Delta? {
        self == other ? nil : Delta(text: text, perCharAttributes: perCharAttributes)
    }
    public func canMerge(delta: Delta) -> Bool { true }
    public mutating func merge(delta: Delta) -> Bool {
        let normalized = Self.normalizedAttributes(delta.perCharAttributes, count: delta.text.utf16.count)
        guard text != delta.text || perCharAttributes != normalized else { return false }
        text = delta.text
        perCharAttributes = normalized
        return true
    }
    internal static func normalizedAttributes(_ attrs: [Attributes], count target: Int) -> [Attributes] {
        if attrs.count == target { return attrs }
        if attrs.count > target { return Array(attrs.prefix(target)) }
        return attrs + Array(repeating: Attributes(), count: target - attrs.count)
    }
    public func newRefs(from other: CRAttributedString<Scope>) -> Set<CRKeyPath> { [] }

    // The text, then its runs: the length of each, and the names and values of its attributes.
    internal static func encodeContent(_ text: String, _ perChar: [Attributes], to encoder: CREncoder) throws {
        let container = try encoder.valueContainer()
        try container.encode(text)
        let runs = buildRuns(from: perChar)
        try container.encode(Int64(runs.count))
        for run in runs {
            try container.encode(Int64(run.range.count))
            try container.encode(Int64(run.attributes.storage.count))
            for (name, value) in run.attributes.storage.sorted(by: { $0.key < $1.key }) {
                try container.encode(name)
                try value.encode(to: encoder)
            }
        }
    }

    internal static func decodeContent(from decoder: CRDecoder) throws -> (String, [Attributes]) {
        let container = try decoder.valueContainer()
        let text = try container.decode(String.self)
        let length = text.utf16.count
        var perChar: [Attributes] = []
        for _ in 0..<(try container.readCount()) {
            let runLength = try container.decode(Int64.self)
            guard runLength > 0, runLength <= Int64(length - perChar.count) else { throw CRCodingError.invalidData }
            var storage: [String: AnyCRValue] = [:]
            for _ in 0..<(try container.readCount()) {
                let name = try container.decode(String.self)
                storage[name] = try AnyCRValue(from: decoder)
            }
            perChar.append(contentsOf: repeatElement(Attributes(storage: storage), count: Int(runLength)))
        }
        guard perChar.count == length else { throw CRCodingError.invalidData }
        return (text, perChar)
    }

    internal static func buildRuns(from perChar: [Attributes]) -> [Runs.Run] {
        guard !perChar.isEmpty else { return [] }
        var result: [Runs.Run] = []
        var runStart = 0
        var current = perChar[0]
        for i in 1..<perChar.count {
            if perChar[i] != current {
                result.append(Runs.Run(range: runStart..<i, attributes: current))
                runStart = i
                current = perChar[i]
            }
        }
        result.append(Runs.Run(range: runStart..<perChar.count, attributes: current))
        return result
    }
}
