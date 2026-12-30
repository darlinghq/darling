// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@preconcurrency import Foundation

// MARK: - CRStruct_1

public protocol CRStruct_1: CRStruct_Base_1 {}

public struct CRStructMergeableDelta_1<S: CRStruct_1>: PartialCRDT {
    internal var d1: S.Type_1.Partial?
    public init(d1: S.Type_1.Partial? = nil) { self.d1 = d1 }
    public init(from decoder: CRDecoder) throws {
        self.d1 = try CRStructHelpers.decodeOptionalDelta(S.Type_1.Partial.self, from: decoder)
    }
    public func encode(to encoder: CREncoder) throws {
        try CRStructHelpers.encodeOptionalDelta(d1, to: encoder)
    }
    public func visitReferences(_ visitor: any ReferenceVisitor) { d1?.visitReferences(visitor) }
    public func canMerge(delta: Self) -> Bool { true }
    public mutating func merge(delta: Self) -> Bool { CRStructHelpers.mergeOptionalDelta(&d1, with: delta.d1) }
}

extension CRStruct_1 {
    public static var fieldKeys: [String] { [fields.0] }
    public var minEncodingVersion: CRCodableVersion { self[keyPath: Self.fields.1].minEncodingVersion }
    public func visitReferences(_ visitor: any ReferenceVisitor) {
        self[keyPath: Self.fields.1].visitReferences(visitor)
        for (_, v) in additionalFields { v.visitReferences(visitor) }
    }
    public func needToFinalizeTimestamps() -> Bool {
        self[keyPath: Self.fields.1].needToFinalizeTimestamps() || additionalFields.values.contains { $0.needToFinalizeTimestamps() }
    }
    public func finalizeTimestamps(_ context: CRContext) {
        self[keyPath: Self.fields.1].finalizeTimestamps(context)
        for (_, v) in additionalFields { v.finalizeTimestamps(context) }
    }
    public func observableDifference(from other: Self, with differencer: (any ReferenceDifferencer)?) -> ObservableDifference? { nil }
    public func actionUndoingDifference(from other: Self) -> Type_1.MutatingAction? {
        self[keyPath: Self.fields.1].actionUndoingDifference(from: other[keyPath: Self.fields.1])
    }
    public mutating func apply(_ action: Type_1.MutatingAction?) {
        self[keyPath: Self.fields.1].apply(action)
    }
    public func copy(renamingReferences map: [CRKeyPath: CRKeyPath]?) -> Self {
        var mutable = map ?? [:]; return copy(renamingReferences: &mutable)
    }
    public func copy(renamingReferences map: inout [CRKeyPath: CRKeyPath]) -> Self {
        var c = self
        c[keyPath: Self.fields.1] = self[keyPath: Self.fields.1].copy(renamingReferences: &map)
        c.additionalFields = CRStructHelpers.copyAdditional(additionalFields, renaming: &map)
        return c
    }
    public init(from decoder: CRDecoder) throws {
        self.init()
        self[keyPath: Self.fields.1] = try Type_1(from: decoder)
        self.additionalFields = try CRStructHelpers.decodeAdditional(from: decoder)
    }
    public func encode(to encoder: CREncoder) throws {
        willEncode()
        try self[keyPath: Self.fields.1].encode(to: encoder)
        try CRStructHelpers.encodeAdditional(additionalFields, to: encoder)
    }
    public mutating func merge(_ other: Self) { _ = merge(other) as MergeResult }
    public mutating func merge(_ other: Self) -> MergeResult {
        let r1: MergeResult = self[keyPath: Self.fields.1].merge(other[keyPath: Self.fields.1])
        let ra = CRStructHelpers.mergeAdditional(&additionalFields, with: other.additionalFields)
        didMerge()
        return MergeResult(changed: r1.changed || ra)
    }
    public func hasDelta(from other: Self) -> Bool {
        self[keyPath: Self.fields.1].hasDelta(from: other[keyPath: Self.fields.1]) ||
            CRStructHelpers.hasAdditionalDelta(additionalFields, from: other.additionalFields)
    }
    public func delta(_ context: CRContext, from other: Self) -> CRStructMergeableDelta_1<Self>? {
        let d1 = self[keyPath: Self.fields.1].delta(context, from: other[keyPath: Self.fields.1])
        return d1 == nil ? nil : CRStructMergeableDelta_1(d1: d1)
    }
    public func canMerge(delta: CRStructMergeableDelta_1<Self>) -> Bool {
        CRStructHelpers.canMergeOptionalDelta(self[keyPath: Self.fields.1], delta: delta.d1)
    }
    public mutating func merge(delta: CRStructMergeableDelta_1<Self>) -> Bool {
        let c = CRStructHelpers.mergeFieldDelta(&self[keyPath: Self.fields.1], delta: delta.d1)
        if c { didMerge() }
        return c
    }
    public func newRefs(from other: Self) -> Set<CRKeyPath> {
        self[keyPath: Self.fields.1].newRefs(from: other[keyPath: Self.fields.1])
    }
}

// MARK: - CRStruct_2

public protocol CRStruct_2: CRStruct_Base_2 {}

public struct CRStructMergeableDelta_2<S: CRStruct_2>: PartialCRDT {
    internal var d1: S.Type_1.Partial?
    internal var d2: S.Type_2.Partial?
    public init(d1: S.Type_1.Partial? = nil, d2: S.Type_2.Partial? = nil) { self.d1 = d1; self.d2 = d2 }
    public init(from decoder: CRDecoder) throws {
        self.d1 = try CRStructHelpers.decodeOptionalDelta(S.Type_1.Partial.self, from: decoder)
        self.d2 = try CRStructHelpers.decodeOptionalDelta(S.Type_2.Partial.self, from: decoder)
    }
    public func encode(to encoder: CREncoder) throws {
        try CRStructHelpers.encodeOptionalDelta(d1, to: encoder)
        try CRStructHelpers.encodeOptionalDelta(d2, to: encoder)
    }
    public func visitReferences(_ visitor: any ReferenceVisitor) { d1?.visitReferences(visitor); d2?.visitReferences(visitor) }
    public func canMerge(delta: Self) -> Bool { true }
    public mutating func merge(delta: Self) -> Bool {
        let c1 = CRStructHelpers.mergeOptionalDelta(&d1, with: delta.d1)
        let c2 = CRStructHelpers.mergeOptionalDelta(&d2, with: delta.d2)
        return c1 || c2
    }
}

extension CRStruct_2 {
    public static var fieldKeys: [String] { [fields.0.0, fields.1.0] }
    public var minEncodingVersion: CRCodableVersion {
        Swift.max(self[keyPath: Self.fields.0.1].minEncodingVersion, self[keyPath: Self.fields.1.1].minEncodingVersion)
    }
    public func visitReferences(_ visitor: any ReferenceVisitor) {
        self[keyPath: Self.fields.0.1].visitReferences(visitor)
        self[keyPath: Self.fields.1.1].visitReferences(visitor)
        for (_, v) in additionalFields { v.visitReferences(visitor) }
    }
    public func needToFinalizeTimestamps() -> Bool {
        self[keyPath: Self.fields.0.1].needToFinalizeTimestamps() || self[keyPath: Self.fields.1.1].needToFinalizeTimestamps() || additionalFields.values.contains { $0.needToFinalizeTimestamps() }
    }
    public func finalizeTimestamps(_ context: CRContext) {
        self[keyPath: Self.fields.0.1].finalizeTimestamps(context)
        self[keyPath: Self.fields.1.1].finalizeTimestamps(context)
        for (_, v) in additionalFields { v.finalizeTimestamps(context) }
    }
    public func observableDifference(from other: Self, with differencer: (any ReferenceDifferencer)?) -> ObservableDifference? { nil }
    public func actionUndoingDifference(from other: Self) -> (Type_1.MutatingAction?, Type_2.MutatingAction?)? {
        let a1 = self[keyPath: Self.fields.0.1].actionUndoingDifference(from: other[keyPath: Self.fields.0.1])
        let a2 = self[keyPath: Self.fields.1.1].actionUndoingDifference(from: other[keyPath: Self.fields.1.1])
        return (a1 == nil && a2 == nil) ? nil : (a1, a2)
    }
    public mutating func apply(_ action: (Type_1.MutatingAction?, Type_2.MutatingAction?)?) {
        guard let a = action else { return }
        self[keyPath: Self.fields.0.1].apply(a.0)
        self[keyPath: Self.fields.1.1].apply(a.1)
    }
    public func copy(renamingReferences map: [CRKeyPath: CRKeyPath]?) -> Self {
        var mutable = map ?? [:]; return copy(renamingReferences: &mutable)
    }
    public func copy(renamingReferences map: inout [CRKeyPath: CRKeyPath]) -> Self {
        var c = self
        c[keyPath: Self.fields.0.1] = self[keyPath: Self.fields.0.1].copy(renamingReferences: &map)
        c[keyPath: Self.fields.1.1] = self[keyPath: Self.fields.1.1].copy(renamingReferences: &map)
        c.additionalFields = CRStructHelpers.copyAdditional(additionalFields, renaming: &map)
        return c
    }
    public init(from decoder: CRDecoder) throws {
        self.init()
        self[keyPath: Self.fields.0.1] = try Type_1(from: decoder)
        self[keyPath: Self.fields.1.1] = try Type_2(from: decoder)
        self.additionalFields = try CRStructHelpers.decodeAdditional(from: decoder)
    }
    public func encode(to encoder: CREncoder) throws {
        willEncode()
        try self[keyPath: Self.fields.0.1].encode(to: encoder)
        try self[keyPath: Self.fields.1.1].encode(to: encoder)
        try CRStructHelpers.encodeAdditional(additionalFields, to: encoder)
    }
    public mutating func merge(_ other: Self) { _ = merge(other) as MergeResult }
    public mutating func merge(_ other: Self) -> MergeResult {
        let r1: MergeResult = self[keyPath: Self.fields.0.1].merge(other[keyPath: Self.fields.0.1])
        let r2: MergeResult = self[keyPath: Self.fields.1.1].merge(other[keyPath: Self.fields.1.1])
        let ra = CRStructHelpers.mergeAdditional(&additionalFields, with: other.additionalFields)
        didMerge()
        return MergeResult(changed: r1.changed || r2.changed || ra)
    }
    public func hasDelta(from other: Self) -> Bool {
        self[keyPath: Self.fields.0.1].hasDelta(from: other[keyPath: Self.fields.0.1]) ||
        self[keyPath: Self.fields.1.1].hasDelta(from: other[keyPath: Self.fields.1.1]) ||
        CRStructHelpers.hasAdditionalDelta(additionalFields, from: other.additionalFields)
    }
    public func delta(_ context: CRContext, from other: Self) -> CRStructMergeableDelta_2<Self>? {
        let d1 = self[keyPath: Self.fields.0.1].delta(context, from: other[keyPath: Self.fields.0.1])
        let d2 = self[keyPath: Self.fields.1.1].delta(context, from: other[keyPath: Self.fields.1.1])
        return (d1 == nil && d2 == nil) ? nil : CRStructMergeableDelta_2(d1: d1, d2: d2)
    }
    public func canMerge(delta: CRStructMergeableDelta_2<Self>) -> Bool {
        CRStructHelpers.canMergeOptionalDelta(self[keyPath: Self.fields.0.1], delta: delta.d1) &&
        CRStructHelpers.canMergeOptionalDelta(self[keyPath: Self.fields.1.1], delta: delta.d2)
    }
    public mutating func merge(delta: CRStructMergeableDelta_2<Self>) -> Bool {
        let c1 = CRStructHelpers.mergeFieldDelta(&self[keyPath: Self.fields.0.1], delta: delta.d1)
        let c2 = CRStructHelpers.mergeFieldDelta(&self[keyPath: Self.fields.1.1], delta: delta.d2)
        if c1 || c2 { didMerge() }
        return c1 || c2
    }
    public func newRefs(from other: Self) -> Set<CRKeyPath> {
        self[keyPath: Self.fields.0.1].newRefs(from: other[keyPath: Self.fields.0.1])
            .union(self[keyPath: Self.fields.1.1].newRefs(from: other[keyPath: Self.fields.1.1]))
    }
}

// MARK: - CRStruct_3

public protocol CRStruct_3: CRStruct_Base_3 {}

public struct CRStructMergeableDelta_3<S: CRStruct_3>: PartialCRDT {
    internal var d1: S.Type_1.Partial?
    internal var d2: S.Type_2.Partial?
    internal var d3: S.Type_3.Partial?
    public init(d1: S.Type_1.Partial? = nil, d2: S.Type_2.Partial? = nil, d3: S.Type_3.Partial? = nil) { self.d1 = d1; self.d2 = d2; self.d3 = d3 }
    public init(from decoder: CRDecoder) throws {
        self.d1 = try CRStructHelpers.decodeOptionalDelta(S.Type_1.Partial.self, from: decoder)
        self.d2 = try CRStructHelpers.decodeOptionalDelta(S.Type_2.Partial.self, from: decoder)
        self.d3 = try CRStructHelpers.decodeOptionalDelta(S.Type_3.Partial.self, from: decoder)
    }
    public func encode(to encoder: CREncoder) throws {
        try CRStructHelpers.encodeOptionalDelta(d1, to: encoder)
        try CRStructHelpers.encodeOptionalDelta(d2, to: encoder)
        try CRStructHelpers.encodeOptionalDelta(d3, to: encoder)
    }
    public func visitReferences(_ visitor: any ReferenceVisitor) { d1?.visitReferences(visitor); d2?.visitReferences(visitor); d3?.visitReferences(visitor) }
    public func canMerge(delta: Self) -> Bool { true }
    public mutating func merge(delta: Self) -> Bool {
        let c1 = CRStructHelpers.mergeOptionalDelta(&d1, with: delta.d1)
        let c2 = CRStructHelpers.mergeOptionalDelta(&d2, with: delta.d2)
        let c3 = CRStructHelpers.mergeOptionalDelta(&d3, with: delta.d3)
        return c1 || c2 || c3
    }
}

extension CRStruct_3 {
    public static var fieldKeys: [String] { [fields.0.0, fields.1.0, fields.2.0] }
    public var minEncodingVersion: CRCodableVersion {
        [self[keyPath: Self.fields.0.1].minEncodingVersion, self[keyPath: Self.fields.1.1].minEncodingVersion, self[keyPath: Self.fields.2.1].minEncodingVersion].max() ?? .version2
    }
    public func visitReferences(_ visitor: any ReferenceVisitor) {
        self[keyPath: Self.fields.0.1].visitReferences(visitor)
        self[keyPath: Self.fields.1.1].visitReferences(visitor)
        self[keyPath: Self.fields.2.1].visitReferences(visitor)
        for (_, v) in additionalFields { v.visitReferences(visitor) }
    }
    public func needToFinalizeTimestamps() -> Bool {
        self[keyPath: Self.fields.0.1].needToFinalizeTimestamps() || self[keyPath: Self.fields.1.1].needToFinalizeTimestamps() || self[keyPath: Self.fields.2.1].needToFinalizeTimestamps() || additionalFields.values.contains { $0.needToFinalizeTimestamps() }
    }
    public func finalizeTimestamps(_ context: CRContext) {
        self[keyPath: Self.fields.0.1].finalizeTimestamps(context)
        self[keyPath: Self.fields.1.1].finalizeTimestamps(context)
        self[keyPath: Self.fields.2.1].finalizeTimestamps(context)
        for (_, v) in additionalFields { v.finalizeTimestamps(context) }
    }
    public func observableDifference(from other: Self, with differencer: (any ReferenceDifferencer)?) -> ObservableDifference? { nil }
    public func actionUndoingDifference(from other: Self) -> (Type_1.MutatingAction?, Type_2.MutatingAction?, Type_3.MutatingAction?)? {
        let a1 = self[keyPath: Self.fields.0.1].actionUndoingDifference(from: other[keyPath: Self.fields.0.1])
        let a2 = self[keyPath: Self.fields.1.1].actionUndoingDifference(from: other[keyPath: Self.fields.1.1])
        let a3 = self[keyPath: Self.fields.2.1].actionUndoingDifference(from: other[keyPath: Self.fields.2.1])
        return (a1 == nil && a2 == nil && a3 == nil) ? nil : (a1, a2, a3)
    }
    public mutating func apply(_ action: (Type_1.MutatingAction?, Type_2.MutatingAction?, Type_3.MutatingAction?)?) {
        guard let a = action else { return }
        self[keyPath: Self.fields.0.1].apply(a.0)
        self[keyPath: Self.fields.1.1].apply(a.1)
        self[keyPath: Self.fields.2.1].apply(a.2)
    }
    public func copy(renamingReferences map: [CRKeyPath: CRKeyPath]?) -> Self {
        var mutable = map ?? [:]; return copy(renamingReferences: &mutable)
    }
    public func copy(renamingReferences map: inout [CRKeyPath: CRKeyPath]) -> Self {
        var c = self
        c[keyPath: Self.fields.0.1] = self[keyPath: Self.fields.0.1].copy(renamingReferences: &map)
        c[keyPath: Self.fields.1.1] = self[keyPath: Self.fields.1.1].copy(renamingReferences: &map)
        c[keyPath: Self.fields.2.1] = self[keyPath: Self.fields.2.1].copy(renamingReferences: &map)
        c.additionalFields = CRStructHelpers.copyAdditional(additionalFields, renaming: &map)
        return c
    }
    public init(from decoder: CRDecoder) throws {
        self.init()
        self[keyPath: Self.fields.0.1] = try Type_1(from: decoder)
        self[keyPath: Self.fields.1.1] = try Type_2(from: decoder)
        self[keyPath: Self.fields.2.1] = try Type_3(from: decoder)
        self.additionalFields = try CRStructHelpers.decodeAdditional(from: decoder)
    }
    public func encode(to encoder: CREncoder) throws {
        willEncode()
        try self[keyPath: Self.fields.0.1].encode(to: encoder)
        try self[keyPath: Self.fields.1.1].encode(to: encoder)
        try self[keyPath: Self.fields.2.1].encode(to: encoder)
        try CRStructHelpers.encodeAdditional(additionalFields, to: encoder)
    }
    public mutating func merge(_ other: Self) { _ = merge(other) as MergeResult }
    public mutating func merge(_ other: Self) -> MergeResult {
        let r1: MergeResult = self[keyPath: Self.fields.0.1].merge(other[keyPath: Self.fields.0.1])
        let r2: MergeResult = self[keyPath: Self.fields.1.1].merge(other[keyPath: Self.fields.1.1])
        let r3: MergeResult = self[keyPath: Self.fields.2.1].merge(other[keyPath: Self.fields.2.1])
        let ra = CRStructHelpers.mergeAdditional(&additionalFields, with: other.additionalFields)
        didMerge()
        return MergeResult(changed: r1.changed || r2.changed || r3.changed || ra)
    }
    public func hasDelta(from other: Self) -> Bool {
        self[keyPath: Self.fields.0.1].hasDelta(from: other[keyPath: Self.fields.0.1]) ||
        self[keyPath: Self.fields.1.1].hasDelta(from: other[keyPath: Self.fields.1.1]) ||
        self[keyPath: Self.fields.2.1].hasDelta(from: other[keyPath: Self.fields.2.1]) ||
        CRStructHelpers.hasAdditionalDelta(additionalFields, from: other.additionalFields)
    }
    public func delta(_ context: CRContext, from other: Self) -> CRStructMergeableDelta_3<Self>? {
        let d1 = self[keyPath: Self.fields.0.1].delta(context, from: other[keyPath: Self.fields.0.1])
        let d2 = self[keyPath: Self.fields.1.1].delta(context, from: other[keyPath: Self.fields.1.1])
        let d3 = self[keyPath: Self.fields.2.1].delta(context, from: other[keyPath: Self.fields.2.1])
        return (d1 == nil && d2 == nil && d3 == nil) ? nil : CRStructMergeableDelta_3(d1: d1, d2: d2, d3: d3)
    }
    public func canMerge(delta: CRStructMergeableDelta_3<Self>) -> Bool {
        CRStructHelpers.canMergeOptionalDelta(self[keyPath: Self.fields.0.1], delta: delta.d1) &&
        CRStructHelpers.canMergeOptionalDelta(self[keyPath: Self.fields.1.1], delta: delta.d2) &&
        CRStructHelpers.canMergeOptionalDelta(self[keyPath: Self.fields.2.1], delta: delta.d3)
    }
    public mutating func merge(delta: CRStructMergeableDelta_3<Self>) -> Bool {
        let c1 = CRStructHelpers.mergeFieldDelta(&self[keyPath: Self.fields.0.1], delta: delta.d1)
        let c2 = CRStructHelpers.mergeFieldDelta(&self[keyPath: Self.fields.1.1], delta: delta.d2)
        let c3 = CRStructHelpers.mergeFieldDelta(&self[keyPath: Self.fields.2.1], delta: delta.d3)
        if c1 || c2 || c3 { didMerge() }
        return c1 || c2 || c3
    }
    public func newRefs(from other: Self) -> Set<CRKeyPath> {
        self[keyPath: Self.fields.0.1].newRefs(from: other[keyPath: Self.fields.0.1])
            .union(self[keyPath: Self.fields.1.1].newRefs(from: other[keyPath: Self.fields.1.1]))
            .union(self[keyPath: Self.fields.2.1].newRefs(from: other[keyPath: Self.fields.2.1]))
    }
}
