// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@preconcurrency import Foundation

public protocol CRCodable {
    init(from decoder: CRDecoder) throws
    func encode(to encoder: CREncoder) throws
    init(defaultState: ()) throws
    var isDefaultState: Bool { get }
    var hasEncodedData: Bool { get }
    var minEncodingVersion: CRCodableVersion { get }
    var minAppFormatVersion: Int16 { get }
}

extension CRCodable {
    public init(defaultState: ()) throws {
        throw CRCodingError.invalidData
    }

    public var isDefaultState: Bool { false }
    public var hasEncodedData: Bool { true }
    public var minEncodingVersion: CRCodableVersion { .version2 }
    public var minAppFormatVersion: Int16 { 0 }
}

public protocol CRDefaultStateRepresentable {
    init(defaultState: ())
    var isDefaultState: Bool { get }
}

public protocol CRType: CRCodable {
    associatedtype ObservableDifference
    static var canContainAssets: Bool { get }
    static var canContainReferences: Bool { get }
    func visitReferences(_ visitor: any ReferenceVisitor)
    func needToFinalizeTimestamps() -> Bool
    func finalizeTimestamps(_ context: CRContext)
    func observableDifference(from other: Self, with differencer: (any ReferenceDifferencer)?) -> ObservableDifference?
    func copy(renamingReferences map: [CRKeyPath: CRKeyPath]?) -> Self
    func copy(renamingReferences map: inout [CRKeyPath: CRKeyPath]) -> Self
}

extension CRType {
    public static var canContainAssets: Bool { false }
    public static var canContainReferences: Bool { false }

    public func visitReferences(_ visitor: any ReferenceVisitor) {}
    public func needToFinalizeTimestamps() -> Bool { false }
    public func finalizeTimestamps(_ context: CRContext) {}

    public func observableDifference(from other: Self) -> ObservableDifference? {
        observableDifference(from: other, with: nil)
    }

    public func copy(renamingReferences map: [CRKeyPath: CRKeyPath]?) -> Self {
        var mutable = map ?? [:]
        return copy(renamingReferences: &mutable)
    }

    public func copy(renamingReferences map: inout [CRKeyPath: CRKeyPath]) -> Self {
        self
    }

    public func copy() -> Self {
        copy(renamingReferences: nil)
    }

    public var context: CRContext {
        CRContext.newTransientContext()
    }
}

public protocol CRMergeable {
    mutating func merge(_ other: Self)
    mutating func merge(_ other: Self) -> MergeResult
    init(serializedData: Data) throws
    func serializedData(_ context: CRContext, version: CRCodableVersion) throws -> Data
}

public protocol PartialCRDT: CRCodable {
    func visitReferences(_ visitor: any ReferenceVisitor)
    func canMerge(delta: Self) -> Bool
    mutating func merge(delta: Self) -> Bool
}

extension PartialCRDT {
    public init(serializedData: Data) throws {
        let decoder = CRDecoder(data: serializedData)
        try self.init(from: decoder)
    }

    public func deltaSerializedData(_ context: CRContext, version: CRCodableVersion) throws -> Data {
        let encoder = CREncoder(context: context, version: version)
        try encode(to: encoder)
        return encoder.encodedData()
    }
}

public protocol CRDT: CRType, CRMergeable, Equatable {
    associatedtype MutatingAction
    associatedtype Partial: PartialCRDT
    var context: CRContext { get }
    func actionUndoingDifference(from other: Self) -> MutatingAction?
    mutating func apply(_ action: MutatingAction?)
    func hasDelta(from other: Self) -> Bool
    func delta(_ context: CRContext, from other: Self) -> Partial?
    func canMerge(delta: Partial) -> Bool
    mutating func merge(delta: Partial) -> Bool
    func newRefs(from other: Self) -> Set<CRKeyPath>
}

extension CRDT {
    public func serializedData(_ context: CRContext, version: CRCodableVersion) throws -> Data {
        let encoder = CREncoder(context: context, version: version)
        try encode(to: encoder)
        return encoder.encodedData()
    }

    public init(serializedData: Data) throws {
        let decoder = CRDecoder(data: serializedData)
        try self.init(from: decoder)
    }

    public static func == (lhs: Self, rhs: Self) -> Bool {
        !lhs.hasDelta(from: rhs) && !rhs.hasDelta(from: lhs)
    }

    public func merging(_ other: Self) -> Self {
        var copy = self
        let _: MergeResult = copy.merge(other)
        return copy
    }
}

public enum CRValueObservableDifference: Equatable, Hashable, Sendable {
    case changed
}

public protocol CRValue: CRType {
    mutating func __merge(_ other: Self)
    func __hasDelta(from other: Self) -> Bool
}

extension CRValue {
    public mutating func __merge(_ other: Self) {
        self = other
    }

    public func __hasDelta(from other: Self) -> Bool {
        true
    }

    public func serializedData(_ context: CRContext, version: CRCodableVersion) throws -> Data {
        let encoder = CREncoder(context: context, version: version)
        try encode(to: encoder)
        return encoder.encodedData()
    }

    public init(serializedData: Data) throws {
        let decoder = CRDecoder(data: serializedData)
        try self.init(from: decoder)
    }
}

extension CRValue where Self: Equatable {
    public func __hasDelta(from other: Self) -> Bool {
        self != other
    }

    public func observableDifference(
        from other: Self,
        with differencer: (any ReferenceDifferencer)?
    ) -> CRValueObservableDifference? {
        self == other ? nil : .changed
    }
}

extension CRValue where Self: RawRepresentable, RawValue: CRCodable {
    public var minEncodingVersion: CRCodableVersion {
        rawValue.minEncodingVersion
    }

    public init(from decoder: CRDecoder) throws {
        let raw = try RawValue(from: decoder)
        guard let value = Self(rawValue: raw) else {
            throw CRCodingError.invalidData
        }
        self = value
    }

    public func encode(to encoder: CREncoder) throws {
        try rawValue.encode(to: encoder)
    }
}

public protocol CRBuiltInComparable {
    func crIsGreater(than other: Self) -> Bool
}
