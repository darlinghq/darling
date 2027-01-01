// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@preconcurrency import Foundation

// MARK: - CRStruct Base Protocols

public protocol CRStruct_Base: CRDT {
    init()
    static var fieldKeys: [String] { get }
    var additionalFields: [String: AnyCRDT] { get set }
    func willEncode()
    mutating func didMerge()
}

extension CRStruct_Base {
    public func willEncode() {}
    public mutating func didMerge() {}
}

public protocol CRStruct_Base_1: CRStruct_Base {
    associatedtype Type_1: CRDT
    static var fields: (String, WritableKeyPath<Self, Type_1>) { get }
}

public protocol CRStruct_Base_2: CRStruct_Base {
    associatedtype Type_1: CRDT
    associatedtype Type_2: CRDT
    static var fields: (
        (String, WritableKeyPath<Self, Type_1>),
        (String, WritableKeyPath<Self, Type_2>)
    ) { get }
}

public protocol CRStruct_Base_3: CRStruct_Base {
    associatedtype Type_1: CRDT
    associatedtype Type_2: CRDT
    associatedtype Type_3: CRDT
    static var fields: (
        (String, WritableKeyPath<Self, Type_1>),
        (String, WritableKeyPath<Self, Type_2>),
        (String, WritableKeyPath<Self, Type_3>)
    ) { get }
}

public protocol CRStruct_Base_4: CRStruct_Base {
    associatedtype Type_1: CRDT
    associatedtype Type_2: CRDT
    associatedtype Type_3: CRDT
    associatedtype Type_4: CRDT
    static var fields: (
        (String, WritableKeyPath<Self, Type_1>),
        (String, WritableKeyPath<Self, Type_2>),
        (String, WritableKeyPath<Self, Type_3>),
        (String, WritableKeyPath<Self, Type_4>)
    ) { get }
}

public protocol CRStruct_Base_5: CRStruct_Base {
    associatedtype Type_1: CRDT
    associatedtype Type_2: CRDT
    associatedtype Type_3: CRDT
    associatedtype Type_4: CRDT
    associatedtype Type_5: CRDT
    static var fields: (
        (String, WritableKeyPath<Self, Type_1>),
        (String, WritableKeyPath<Self, Type_2>),
        (String, WritableKeyPath<Self, Type_3>),
        (String, WritableKeyPath<Self, Type_4>),
        (String, WritableKeyPath<Self, Type_5>)
    ) { get }
}

public protocol CRStruct_Base_6: CRStruct_Base {
    associatedtype Type_1: CRDT
    associatedtype Type_2: CRDT
    associatedtype Type_3: CRDT
    associatedtype Type_4: CRDT
    associatedtype Type_5: CRDT
    associatedtype Type_6: CRDT
    static var fields: (
        (String, WritableKeyPath<Self, Type_1>),
        (String, WritableKeyPath<Self, Type_2>),
        (String, WritableKeyPath<Self, Type_3>),
        (String, WritableKeyPath<Self, Type_4>),
        (String, WritableKeyPath<Self, Type_5>),
        (String, WritableKeyPath<Self, Type_6>)
    ) { get }
}

public protocol CRStruct_Base_7: CRStruct_Base {
    associatedtype Type_1: CRDT
    associatedtype Type_2: CRDT
    associatedtype Type_3: CRDT
    associatedtype Type_4: CRDT
    associatedtype Type_5: CRDT
    associatedtype Type_6: CRDT
    associatedtype Type_7: CRDT
    static var fields: (
        (String, WritableKeyPath<Self, Type_1>),
        (String, WritableKeyPath<Self, Type_2>),
        (String, WritableKeyPath<Self, Type_3>),
        (String, WritableKeyPath<Self, Type_4>),
        (String, WritableKeyPath<Self, Type_5>),
        (String, WritableKeyPath<Self, Type_6>),
        (String, WritableKeyPath<Self, Type_7>)
    ) { get }
}

// MARK: - CRStruct_0

public protocol CRStruct_0: CRStruct_Base, Encodable {}

public struct CRStructMergeableDelta_0<S: CRStruct_0>: PartialCRDT {
    public init() {}
    public init(from decoder: CRDecoder) throws {}
    public func encode(to encoder: CREncoder) throws {}
    public func visitReferences(_ visitor: any ReferenceVisitor) {}
    public func canMerge(delta: Self) -> Bool { true }
    public mutating func merge(delta: Self) -> Bool { false }
}

extension CRStruct_0 {
    public static var fieldKeys: [String] { [] }
    public var minEncodingVersion: CRCodableVersion { .version2 }
    public func visitReferences(_ visitor: any ReferenceVisitor) {
        for (_, v) in additionalFields { v.visitReferences(visitor) }
    }
    public func needToFinalizeTimestamps() -> Bool {
        additionalFields.values.contains { $0.needToFinalizeTimestamps() }
    }
    public func finalizeTimestamps(_ context: CRContext) {
        for (_, v) in additionalFields { v.finalizeTimestamps(context) }
    }
    public func observableDifference(
        from other: Self,
        with differencer: (any ReferenceDifferencer)?
    ) -> ObservableDifference? { nil }
    public func actionUndoingDifference(from other: Self) -> Void? { nil }
    public mutating func apply(_ action: MutatingAction?) {}
    public func copy(renamingReferences map: [CRKeyPath: CRKeyPath]?) -> Self {
        var mutable = map ?? [:]
        return copy(renamingReferences: &mutable)
    }
    public func copy(renamingReferences map: inout [CRKeyPath: CRKeyPath]) -> Self {
        var copy = self
        copy.additionalFields = CRStructHelpers.copyAdditional(additionalFields, renaming: &map)
        return copy
    }
    public init(from decoder: CRDecoder) throws {
        self.init()
        self.additionalFields = try CRStructHelpers.decodeAdditional(from: decoder)
    }
    public func encode(to encoder: CREncoder) throws {
        willEncode()
        try CRStructHelpers.encodeAdditional(additionalFields, to: encoder)
    }
    public func encode(to encoder: any Encoder) throws {
        willEncode()
        var container = encoder.singleValueContainer()
        try container.encode(additionalFields.mapValues(\.payload))
    }
    public mutating func merge(_ other: Self) { _ = merge(other) as MergeResult }
    public mutating func merge(_ other: Self) -> MergeResult {
        let changed = CRStructHelpers.mergeAdditional(&additionalFields, with: other.additionalFields)
        didMerge()
        return MergeResult(changed: changed)
    }
    public func hasDelta(from other: Self) -> Bool {
        CRStructHelpers.hasAdditionalDelta(additionalFields, from: other.additionalFields)
    }
    public func newRefs(from other: Self) -> Set<CRKeyPath> { [] }
    public func delta(_ context: CRContext, from other: Self) -> CRStructMergeableDelta_0<Self>? { nil }
    public func canMerge(delta: CRStructMergeableDelta_0<Self>) -> Bool { true }
    public mutating func merge(delta: CRStructMergeableDelta_0<Self>) -> Bool { false }
}

// MARK: - Shared Internal Helpers for CRStruct_1..7

internal enum CRStructHelpers {
    static func encodeAdditional(_ fields: [String: AnyCRDT], to encoder: CREncoder) throws {
        let sortedKeys = fields.keys.sorted()
        try encoder.valueContainer().encode(Int64(sortedKeys.count))
        for k in sortedKeys {
            try encoder.valueContainer().encode(k)
            try fields[k]!.encode(to: encoder)
        }
    }

    static func decodeAdditional(from decoder: CRDecoder) throws -> [String: AnyCRDT] {
        let count = try decoder.valueContainer().readCount()
        var out: [String: AnyCRDT] = [:]
        for _ in 0..<count {
            let k = try decoder.valueContainer().decode(String.self)
            out[k] = try AnyCRDT(from: decoder)
        }
        return out
    }

    static func copyAdditional(
        _ fields: [String: AnyCRDT],
        renaming map: inout [CRKeyPath: CRKeyPath]
    ) -> [String: AnyCRDT] {
        var out: [String: AnyCRDT] = [:]
        for (k, v) in fields { out[k] = v.copy(renamingReferences: &map) }
        return out
    }

    static func mergeAdditional(_ lhs: inout [String: AnyCRDT], with rhs: [String: AnyCRDT]) -> Bool {
        var changed = false
        for (k, v) in rhs {
            if var cur = lhs[k] {
                let r: MergeResult = cur.merge(v)
                lhs[k] = cur
                if r.changed { changed = true }
            } else {
                lhs[k] = v
                changed = true
            }
        }
        return changed
    }

    static func hasAdditionalDelta(_ lhs: [String: AnyCRDT], from rhs: [String: AnyCRDT]) -> Bool {
        if lhs.count != rhs.count { return true }
        for (k, v) in lhs {
            guard let rv = rhs[k], !v.hasDelta(from: rv) else { return true }
        }
        return false
    }

    static func encodeOptionalDelta<P: PartialCRDT>(_ value: P?, to encoder: CREncoder) throws {
        if let v = value {
            try encoder.valueContainer().encodeBool(true)
            try v.encode(to: encoder)
        } else {
            try encoder.valueContainer().encodeBool(false)
        }
    }

    static func decodeOptionalDelta<P: PartialCRDT>(_ type: P.Type, from decoder: CRDecoder) throws -> P? {
        try decoder.valueContainer().decodeBool() ? try P(from: decoder) : nil
    }

    static func mergeOptionalDelta<P: PartialCRDT>(_ lhs: inout P?, with rhs: P?) -> Bool {
        guard let r = rhs else { return false }
        if var l = lhs {
            let changed = l.merge(delta: r)
            lhs = l
            return changed
        }
        lhs = r
        return true
    }

    static func canMergeOptionalDelta<T: CRDT>(_ field: T, delta: T.Partial?) -> Bool {
        guard let d = delta else { return true }
        return field.canMerge(delta: d)
    }

    static func mergeFieldDelta<T: CRDT>(_ field: inout T, delta: T.Partial?) -> Bool {
        guard let d = delta else { return false }
        return field.merge(delta: d)
    }
}
