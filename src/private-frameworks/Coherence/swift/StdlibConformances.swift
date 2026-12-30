// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@preconcurrency import Foundation

// MARK: - Standard Library & Foundation Conformances

extension RawRepresentable where Self: CRCodable, RawValue: CRCodable {
    public init(defaultState: ()) throws {
        let raw = try RawValue(defaultState: ())
        guard let value = Self(rawValue: raw) else {
            throw CRCodingError.invalidData
        }
        self = value
    }

    public var isDefaultState: Bool {
        rawValue.isDefaultState
    }
}

extension CRKeyPath: CRCodable, CRValue {
    public typealias ObservableDifference = CRValueObservableDifference

    public init(from decoder: CRDecoder) throws {
        let data = try decoder.valueContainer().decode(Data.self)
        self.init(rawValue: data)
    }

    public func encode(to encoder: CREncoder) throws {
        try encoder.valueContainer().encode(rawValue)
    }

    public init(defaultState: ()) throws {
        self.init(rawValue: Data())
    }

    public var isDefaultState: Bool { rawValue.isEmpty }
}

extension Data: CRCodable, CRValue {
    public typealias ObservableDifference = CRValueObservableDifference

    public init(from decoder: CRDecoder) throws {
        self = try decoder.valueContainer().decode(Data.self)
    }

    public func encode(to encoder: CREncoder) throws {
        try encoder.valueContainer().encode(self)
    }

    public init(defaultState: ()) throws { self = Data() }
    public var isDefaultState: Bool { isEmpty }
}

extension UUID: CRCodable, CRValue {
    public typealias ObservableDifference = CRValueObservableDifference

    public init(from decoder: CRDecoder) throws {
        let raw = try decoder.valueContainer().decode(String.self)
        guard let parsed = UUID(uuidString: raw) else { throw CRCodingError.invalidData }
        self = parsed
    }

    public func encode(to encoder: CREncoder) throws {
        try encoder.valueContainer().encode(uuidString)
    }
}

extension String: CRCodable, CRValue {
    public typealias ObservableDifference = CRValueObservableDifference

    public init(from decoder: CRDecoder) throws {
        self = try decoder.valueContainer().decode(String.self)
    }

    public func encode(to encoder: CREncoder) throws {
        try encoder.valueContainer().encode(self)
    }

    public init(defaultState: ()) throws { self = "" }
    public var isDefaultState: Bool { isEmpty }
}

extension Int: CRCodable, CRValue, CRBuiltInComparable {
    public typealias ObservableDifference = CRValueObservableDifference

    public init(from decoder: CRDecoder) throws {
        self = Int(try decoder.valueContainer().decode(Int64.self))
    }

    public func encode(to encoder: CREncoder) throws {
        try encoder.valueContainer().encode(Int64(self))
    }

    public init(defaultState: ()) throws { self = 0 }
    public var isDefaultState: Bool { self == 0 }
    public func crIsGreater(than other: Int) -> Bool { self > other }
}

extension Int64: CRCodable, CRValue, CRBuiltInComparable {
    public typealias ObservableDifference = CRValueObservableDifference

    public init(from decoder: CRDecoder) throws {
        self = try decoder.valueContainer().decode(Int64.self)
    }

    public func encode(to encoder: CREncoder) throws {
        try encoder.valueContainer().encode(self)
    }

    public init(defaultState: ()) throws { self = 0 }
    public var isDefaultState: Bool { self == 0 }
    public func crIsGreater(than other: Int64) -> Bool { self > other }
}

extension Double: CRCodable, CRValue, CRBuiltInComparable {
    public typealias ObservableDifference = CRValueObservableDifference

    public init(from decoder: CRDecoder) throws {
        self = try decoder.valueContainer().decodeDouble()
    }

    public func encode(to encoder: CREncoder) throws {
        try encoder.valueContainer().encodeDouble(self)
    }

    public init(defaultState: ()) throws { self = 0 }
    public var isDefaultState: Bool { self == 0 }
    public func crIsGreater(than other: Double) -> Bool { self > other }
}

extension Float: CRCodable, CRValue, CRBuiltInComparable {
    public typealias ObservableDifference = CRValueObservableDifference

    public init(from decoder: CRDecoder) throws {
        self = Float(try decoder.valueContainer().decodeDouble())
    }

    public func encode(to encoder: CREncoder) throws {
        try encoder.valueContainer().encodeDouble(Double(self))
    }

    public init(defaultState: ()) throws { self = 0 }
    public var isDefaultState: Bool { self == 0 }
    public func crIsGreater(than other: Float) -> Bool { self > other }
}

extension Bool: CRCodable, CRValue, CRBuiltInComparable {
    public typealias ObservableDifference = CRValueObservableDifference

    public init(from decoder: CRDecoder) throws {
        self = try decoder.valueContainer().decodeBool()
    }

    public func encode(to encoder: CREncoder) throws {
        try encoder.valueContainer().encodeBool(self)
    }

    public init(defaultState: ()) throws { self = false }
    public var isDefaultState: Bool { !self }
    public func crIsGreater(than other: Bool) -> Bool { self && !other }
}

extension Array: CRCodable where Element: CRValue {
    public init(from decoder: CRDecoder) throws {
        let count = try decoder.valueContainer().readCount()
        var result: [Element] = []
        result.reserveCapacity(count)
        for _ in 0..<count {
            result.append(try Element(from: decoder))
        }
        self = result
    }

    public func encode(to encoder: CREncoder) throws {
        try encoder.valueContainer().encode(Int64(count))
        for element in self {
            try element.encode(to: encoder)
        }
    }

    public init(defaultState: ()) throws { self = [] }
    public var isDefaultState: Bool { isEmpty }
}

extension Array: CRType where Element: CRValue {
    public typealias ObservableDifference = CRValueObservableDifference

    public func visitReferences(_ visitor: any ReferenceVisitor) {
        for element in self {
            element.visitReferences(visitor)
        }
    }

    public func observableDifference(
        from other: [Element],
        with differencer: (any ReferenceDifferencer)?
    ) -> CRValueObservableDifference? {
        guard count == other.count else { return .changed }
        for (a, b) in zip(self, other) {
            if a.observableDifference(from: b, with: differencer) != nil {
                return .changed
            }
        }
        return nil
    }

    public func copy(renamingReferences map: inout [CRKeyPath: CRKeyPath]) -> [Element] {
        self.map { $0.copy(renamingReferences: &map) }
    }
}

extension Optional: CRCodable where Wrapped: CRValue {
    public init(from decoder: CRDecoder) throws {
        let present = try decoder.valueContainer().decodeBool()
        self = present ? try Wrapped(from: decoder) : nil
    }

    public func encode(to encoder: CREncoder) throws {
        if let value = self {
            try encoder.valueContainer().encodeBool(true)
            try value.encode(to: encoder)
        } else {
            try encoder.valueContainer().encodeBool(false)
        }
    }

    public init(defaultState: ()) throws { self = nil }
    public var isDefaultState: Bool { self == nil }
}

extension Optional: CRType where Wrapped: CRValue {
    public typealias ObservableDifference = CRValueObservableDifference

    public func visitReferences(_ visitor: any ReferenceVisitor) {
        if let value = self {
            value.visitReferences(visitor)
        }
    }

    public func observableDifference(
        from other: Wrapped?,
        with differencer: (any ReferenceDifferencer)?
    ) -> CRValueObservableDifference? {
        switch (self, other) {
        case (.none, .none): return nil
        case (.some(let a), .some(let b)):
            return a.observableDifference(from: b, with: differencer) != nil ? .changed : nil
        default: return .changed
        }
    }

    public func copy(renamingReferences map: inout [CRKeyPath: CRKeyPath]) -> Wrapped? {
        self.map { $0.copy(renamingReferences: &map) }
    }
}

extension Optional: CRValue where Wrapped: CRValue {
    public mutating func __merge(_ other: Wrapped?) {
        if let rhs = other {
            if var lhs = self {
                lhs.__merge(rhs)
                self = lhs
            } else {
                self = rhs
            }
        }
    }

    public func __hasDelta(from other: Wrapped?) -> Bool {
        switch (self, other) {
        case (.none, .none): return false
        case (.some(let a), .some(let b)): return a.__hasDelta(from: b)
        default: return true
        }
    }
}
