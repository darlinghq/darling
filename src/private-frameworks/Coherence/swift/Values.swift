// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@preconcurrency import Foundation

public protocol IntCaseIterable {
    static var intCases: Set<Int> { get }
}

extension CodingKey where Self: IntCaseIterable, Self: CaseIterable {
    public static var intCases: Set<Int> {
        Set(allCases.compactMap(\.intValue))
    }
}

public protocol CRCodingKey: CodingKey, CaseIterable, IntCaseIterable {}

public struct UnknownProperties: Equatable, Hashable, Codable, Sendable {
    public init() {}
}

public struct UnknownValueProperties: Equatable, Hashable, Codable, Sendable {
    public init() {}
}

public struct AnyCRValue: Equatable, Hashable, Codable, CRValue {
    public typealias ObservableDifference = CRValueObservableDifference

    private enum Storage: Equatable, Hashable, Codable {
        case none
        case bool(Bool)
        case int64(Int64)
        case double(Double)
        case string(String)
        case data(Data)
    }

    private var storage: Storage

    public init() {
        self.storage = .none
    }

    public init(_ value: Bool) { self.storage = .bool(value) }
    public init(_ value: Int) { self.storage = .int64(Int64(value)) }
    public init(_ value: Int64) { self.storage = .int64(value) }
    public init(_ value: Double) { self.storage = .double(value) }
    public init(_ value: Float) { self.storage = .double(Double(value)) }
    public init(_ value: String) { self.storage = .string(value) }
    public init(_ value: Data) { self.storage = .data(value) }

    public init<T: CRValue>(erasing value: T) {
        if let v = value as? AnyCRValue {
            self = v
        } else if let b = value as? Bool {
            self.storage = .bool(b)
        } else if let i = value as? Int {
            self.storage = .int64(Int64(i))
        } else if let i64 = value as? Int64 {
            self.storage = .int64(i64)
        } else if let d = value as? Double {
            self.storage = .double(d)
        } else if let f = value as? Float {
            self.storage = .double(Double(f))
        } else if let s = value as? String {
            self.storage = .string(s)
        } else if let data = value as? Data {
            self.storage = .data(data)
        } else if let encoded = try? value.serializedData(CRContext(), version: .version4) {
            self.storage = .data(encoded)
        } else {
            self.storage = .none
        }
    }

    public init(from decoder: CRDecoder) throws {
        let c = try decoder.valueContainer()
        let kind = try c.decode(Int64.self)
        switch kind {
        case 0: self.storage = .none
        case 1: self.storage = .bool(try c.decodeBool())
        case 2: self.storage = .int64(try c.decode(Int64.self))
        case 3: self.storage = .double(try c.decodeDouble())
        case 4: self.storage = .string(try c.decode(String.self))
        case 5: self.storage = .data(try c.decode(Data.self))
        default: throw CRCodingError.invalidData
        }
    }

    public func encode(to encoder: CREncoder) throws {
        let c = try encoder.valueContainer()
        switch storage {
        case .none:
            try c.encode(Int64(0))
        case .bool(let v):
            try c.encode(Int64(1))
            try c.encodeBool(v)
        case .int64(let v):
            try c.encode(Int64(2))
            try c.encode(v)
        case .double(let v):
            try c.encode(Int64(3))
            try c.encodeDouble(v)
        case .string(let v):
            try c.encode(Int64(4))
            try c.encode(v)
        case .data(let v):
            try c.encode(Int64(5))
            try c.encode(v)
        }
    }

    public init(defaultState: ()) throws {
        self.storage = .none
    }

    public var isDefaultState: Bool {
        storage == .none
    }

    internal func unwrap<T: CRValue>(as type: T.Type) -> T? {
        switch storage {
        case .bool(let v): return v as? T
        case .int64(let v): return (Int(v) as? T) ?? (v as? T)
        case .double(let v): return (v as? T) ?? (Float(v) as? T)
        case .string(let v): return v as? T
        case .data(let v): return (v as? T) ?? (try? T(serializedData: v))
        case .none: return nil
        }
    }
}

public struct AnyCRDT: Equatable, CRDT {
    public typealias ObservableDifference = CRValueObservableDifference
    public typealias MutatingAction = Data
    public typealias Partial = AnyCRDTDelta

    public struct AnyCRDTDelta: PartialCRDT, Equatable {
        public var payload: Data
        public init(payload: Data = Data()) { self.payload = payload }
        public init(from decoder: CRDecoder) throws {
            self.payload = try decoder.valueContainer().decode(Data.self)
        }
        public func encode(to encoder: CREncoder) throws {
            try encoder.valueContainer().encode(payload)
        }
        public func visitReferences(_ visitor: any ReferenceVisitor) {}
        public func canMerge(delta: AnyCRDTDelta) -> Bool { true }
        public mutating func merge(delta: AnyCRDTDelta) -> Bool {
            guard delta.payload != payload else { return false }
            payload = delta.payload
            return true
        }
    }

    public var payload: Data

    public init(payload: Data = Data()) {
        self.payload = payload
    }

    public init(from decoder: CRDecoder) throws {
        self.payload = try decoder.valueContainer().decode(Data.self)
    }

    public func encode(to encoder: CREncoder) throws {
        try encoder.valueContainer().encode(payload)
    }

    public init(defaultState: ()) throws {
        self.payload = Data()
    }

    public var isDefaultState: Bool { payload.isEmpty }

    public func observableDifference(
        from other: AnyCRDT,
        with differencer: (any ReferenceDifferencer)?
    ) -> CRValueObservableDifference? {
        self == other ? nil : .changed
    }

    public mutating func merge(_ other: AnyCRDT) {
        if !other.payload.isEmpty {
            payload = other.payload
        }
    }

    public mutating func merge(_ other: AnyCRDT) -> MergeResult {
        guard payload != other.payload, !other.payload.isEmpty else { return .unchanged }
        payload = other.payload
        return .merged
    }

    public func actionUndoingDifference(from other: AnyCRDT) -> Data? {
        self == other ? nil : other.payload
    }

    public mutating func apply(_ action: Data?) {
        if let action { payload = action }
    }

    public func hasDelta(from other: AnyCRDT) -> Bool {
        payload != other.payload
    }

    public func delta(_ context: CRContext, from other: AnyCRDT) -> AnyCRDTDelta? {
        payload == other.payload ? nil : AnyCRDTDelta(payload: payload)
    }

    public func canMerge(delta: AnyCRDTDelta) -> Bool { true }

    public mutating func merge(delta: AnyCRDTDelta) -> Bool {
        guard payload != delta.payload else { return false }
        payload = delta.payload
        return true
    }

    public func newRefs(from other: AnyCRDT) -> Set<CRKeyPath> { [] }
}

public enum CRExtensible<T: RawRepresentable>: Equatable, Hashable, CRValue where T.RawValue: CRValue & Hashable {
    public typealias ObservableDifference = CRValueObservableDifference

    case known(T)
    case unknown(T.RawValue)

    public init(_ value: T) {
        self = .known(value)
    }

    public init(rawValue: T.RawValue) {
        if let v = T(rawValue: rawValue) {
            self = .known(v)
        } else {
            self = .unknown(rawValue)
        }
    }

    public var rawValue: T.RawValue {
        switch self {
        case .known(let v): return v.rawValue
        case .unknown(let r): return r
        }
    }

    public static func == (lhs: CRExtensible<T>, rhs: CRExtensible<T>) -> Bool {
        lhs.rawValue == rhs.rawValue
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(rawValue)
    }

    public init(from decoder: CRDecoder) throws {
        let raw = try T.RawValue(from: decoder)
        self.init(rawValue: raw)
    }

    public func encode(to encoder: CREncoder) throws {
        try rawValue.encode(to: encoder)
    }
}

extension CRExtensible: Encodable where T.RawValue: Codable {
    public func encode(to encoder: any Encoder) throws {
        var container = encoder.singleValueContainer()
        try container.encode(rawValue)
    }
}

extension CRExtensible: Decodable where T.RawValue: Codable {
    public init(from decoder: any Decoder) throws {
        let container = try decoder.singleValueContainer()
        let raw = try container.decode(T.RawValue.self)
        self.init(rawValue: raw)
    }
}

public protocol CRValueStruct: CRValue, Codable {
    associatedtype CodingKeys: CRCodingKey
}

extension CRValueStruct {
    public var minEncodingVersion: CRCodableVersion { .version2 }

    public init(from decoder: CRDecoder) throws {
        let data = try decoder.valueContainer().decode(Data.self)
        self = try JSONDecoder().decode(Self.self, from: data)
    }

    public func encode(to encoder: CREncoder) throws {
        let data = try JSONEncoder().encode(self)
        try encoder.valueContainer().encode(data)
    }
}

public protocol CRExtendableValueStruct: CRValueStruct {
    var additionalFields: [Int: AnyCRValue] { get set }
}

extension CRExtendableValueStruct {
    public func visitReferences(_ visitor: any ReferenceVisitor) {
        for (_, value) in additionalFields {
            value.visitReferences(visitor)
        }
    }

    public func copy(renamingReferences map: [CRKeyPath: CRKeyPath]?) -> Self {
        var mutable = map ?? [:]
        return copy(renamingReferences: &mutable)
    }

    public func copy(renamingReferences map: inout [CRKeyPath: CRKeyPath]) -> Self {
        var copied = self
        var updated: [Int: AnyCRValue] = [:]
        for (k, v) in additionalFields {
            updated[k] = v.copy(renamingReferences: &map)
        }
        copied.additionalFields = updated
        return copied
    }
}
