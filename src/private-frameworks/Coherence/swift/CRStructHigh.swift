// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@preconcurrency import Foundation

// MARK: - CRStruct_6

public protocol CRStruct_6: CRStruct_Base_6 {}

public struct CRStructMergeableDelta_6<S: CRStruct_6>: PartialCRDT {
    internal var d1: S.Type_1.Partial?, d2: S.Type_2.Partial?, d3: S.Type_3.Partial?, d4: S.Type_4.Partial?, d5: S.Type_5.Partial?, d6: S.Type_6.Partial?
    public init(d1: S.Type_1.Partial? = nil, d2: S.Type_2.Partial? = nil, d3: S.Type_3.Partial? = nil, d4: S.Type_4.Partial? = nil, d5: S.Type_5.Partial? = nil, d6: S.Type_6.Partial? = nil) {
        self.d1 = d1; self.d2 = d2; self.d3 = d3; self.d4 = d4; self.d5 = d5; self.d6 = d6
    }
    public init(from decoder: CRDecoder) throws {
        d1 = try CRStructHelpers.decodeOptionalDelta(S.Type_1.Partial.self, from: decoder)
        d2 = try CRStructHelpers.decodeOptionalDelta(S.Type_2.Partial.self, from: decoder)
        d3 = try CRStructHelpers.decodeOptionalDelta(S.Type_3.Partial.self, from: decoder)
        d4 = try CRStructHelpers.decodeOptionalDelta(S.Type_4.Partial.self, from: decoder)
        d5 = try CRStructHelpers.decodeOptionalDelta(S.Type_5.Partial.self, from: decoder)
        d6 = try CRStructHelpers.decodeOptionalDelta(S.Type_6.Partial.self, from: decoder)
    }
    public func encode(to encoder: CREncoder) throws {
        try CRStructHelpers.encodeOptionalDelta(d1, to: encoder); try CRStructHelpers.encodeOptionalDelta(d2, to: encoder)
        try CRStructHelpers.encodeOptionalDelta(d3, to: encoder); try CRStructHelpers.encodeOptionalDelta(d4, to: encoder)
        try CRStructHelpers.encodeOptionalDelta(d5, to: encoder); try CRStructHelpers.encodeOptionalDelta(d6, to: encoder)
    }
    public func visitReferences(_ visitor: any ReferenceVisitor) {
        d1?.visitReferences(visitor); d2?.visitReferences(visitor); d3?.visitReferences(visitor)
        d4?.visitReferences(visitor); d5?.visitReferences(visitor); d6?.visitReferences(visitor)
    }
    public func canMerge(delta: Self) -> Bool { true }
    public mutating func merge(delta: Self) -> Bool {
        let c1 = CRStructHelpers.mergeOptionalDelta(&d1, with: delta.d1), c2 = CRStructHelpers.mergeOptionalDelta(&d2, with: delta.d2)
        let c3 = CRStructHelpers.mergeOptionalDelta(&d3, with: delta.d3), c4 = CRStructHelpers.mergeOptionalDelta(&d4, with: delta.d4)
        let c5 = CRStructHelpers.mergeOptionalDelta(&d5, with: delta.d5), c6 = CRStructHelpers.mergeOptionalDelta(&d6, with: delta.d6)
        return c1 || c2 || c3 || c4 || c5 || c6
    }
}

extension CRStruct_6 {
    public static var fieldKeys: [String] { [fields.0.0, fields.1.0, fields.2.0, fields.3.0, fields.4.0, fields.5.0] }
    public var minEncodingVersion: CRCodableVersion {
        [self[keyPath: Self.fields.0.1].minEncodingVersion, self[keyPath: Self.fields.1.1].minEncodingVersion, self[keyPath: Self.fields.2.1].minEncodingVersion, self[keyPath: Self.fields.3.1].minEncodingVersion, self[keyPath: Self.fields.4.1].minEncodingVersion, self[keyPath: Self.fields.5.1].minEncodingVersion].max() ?? .version2
    }
    public func visitReferences(_ visitor: any ReferenceVisitor) {
        self[keyPath: Self.fields.0.1].visitReferences(visitor); self[keyPath: Self.fields.1.1].visitReferences(visitor)
        self[keyPath: Self.fields.2.1].visitReferences(visitor); self[keyPath: Self.fields.3.1].visitReferences(visitor)
        self[keyPath: Self.fields.4.1].visitReferences(visitor); self[keyPath: Self.fields.5.1].visitReferences(visitor)
        for (_, v) in additionalFields { v.visitReferences(visitor) }
    }
    public func needToFinalizeTimestamps() -> Bool {
        self[keyPath: Self.fields.0.1].needToFinalizeTimestamps() || self[keyPath: Self.fields.1.1].needToFinalizeTimestamps() ||
        self[keyPath: Self.fields.2.1].needToFinalizeTimestamps() || self[keyPath: Self.fields.3.1].needToFinalizeTimestamps() ||
        self[keyPath: Self.fields.4.1].needToFinalizeTimestamps() || self[keyPath: Self.fields.5.1].needToFinalizeTimestamps() ||
        additionalFields.values.contains { $0.needToFinalizeTimestamps() }
    }
    public func finalizeTimestamps(_ context: CRContext) {
        self[keyPath: Self.fields.0.1].finalizeTimestamps(context); self[keyPath: Self.fields.1.1].finalizeTimestamps(context)
        self[keyPath: Self.fields.2.1].finalizeTimestamps(context); self[keyPath: Self.fields.3.1].finalizeTimestamps(context)
        self[keyPath: Self.fields.4.1].finalizeTimestamps(context); self[keyPath: Self.fields.5.1].finalizeTimestamps(context)
        for (_, v) in additionalFields { v.finalizeTimestamps(context) }
    }
    public func observableDifference(from other: Self, with differencer: (any ReferenceDifferencer)?) -> ObservableDifference? { nil }
    public func actionUndoingDifference(from other: Self) -> (Type_1.MutatingAction?, Type_2.MutatingAction?, Type_3.MutatingAction?, Type_4.MutatingAction?, Type_5.MutatingAction?, Type_6.MutatingAction?)? {
        let a1 = self[keyPath: Self.fields.0.1].actionUndoingDifference(from: other[keyPath: Self.fields.0.1])
        let a2 = self[keyPath: Self.fields.1.1].actionUndoingDifference(from: other[keyPath: Self.fields.1.1])
        let a3 = self[keyPath: Self.fields.2.1].actionUndoingDifference(from: other[keyPath: Self.fields.2.1])
        let a4 = self[keyPath: Self.fields.3.1].actionUndoingDifference(from: other[keyPath: Self.fields.3.1])
        let a5 = self[keyPath: Self.fields.4.1].actionUndoingDifference(from: other[keyPath: Self.fields.4.1])
        let a6 = self[keyPath: Self.fields.5.1].actionUndoingDifference(from: other[keyPath: Self.fields.5.1])
        return (a1 == nil && a2 == nil && a3 == nil && a4 == nil && a5 == nil && a6 == nil) ? nil : (a1, a2, a3, a4, a5, a6)
    }
    public mutating func apply(_ action: (Type_1.MutatingAction?, Type_2.MutatingAction?, Type_3.MutatingAction?, Type_4.MutatingAction?, Type_5.MutatingAction?, Type_6.MutatingAction?)?) {
        guard let a = action else { return }
        self[keyPath: Self.fields.0.1].apply(a.0); self[keyPath: Self.fields.1.1].apply(a.1); self[keyPath: Self.fields.2.1].apply(a.2)
        self[keyPath: Self.fields.3.1].apply(a.3); self[keyPath: Self.fields.4.1].apply(a.4); self[keyPath: Self.fields.5.1].apply(a.5)
    }
    public func copy(renamingReferences map: [CRKeyPath: CRKeyPath]?) -> Self { var m = map ?? [:]; return copy(renamingReferences: &m) }
    public func copy(renamingReferences map: inout [CRKeyPath: CRKeyPath]) -> Self {
        var c = self
        c[keyPath: Self.fields.0.1] = self[keyPath: Self.fields.0.1].copy(renamingReferences: &map)
        c[keyPath: Self.fields.1.1] = self[keyPath: Self.fields.1.1].copy(renamingReferences: &map)
        c[keyPath: Self.fields.2.1] = self[keyPath: Self.fields.2.1].copy(renamingReferences: &map)
        c[keyPath: Self.fields.3.1] = self[keyPath: Self.fields.3.1].copy(renamingReferences: &map)
        c[keyPath: Self.fields.4.1] = self[keyPath: Self.fields.4.1].copy(renamingReferences: &map)
        c[keyPath: Self.fields.5.1] = self[keyPath: Self.fields.5.1].copy(renamingReferences: &map)
        c.additionalFields = CRStructHelpers.copyAdditional(additionalFields, renaming: &map)
        return c
    }
    public init(from decoder: CRDecoder) throws {
        self.init()
        self[keyPath: Self.fields.0.1] = try Type_1(from: decoder); self[keyPath: Self.fields.1.1] = try Type_2(from: decoder)
        self[keyPath: Self.fields.2.1] = try Type_3(from: decoder); self[keyPath: Self.fields.3.1] = try Type_4(from: decoder)
        self[keyPath: Self.fields.4.1] = try Type_5(from: decoder); self[keyPath: Self.fields.5.1] = try Type_6(from: decoder)
        self.additionalFields = try CRStructHelpers.decodeAdditional(from: decoder)
    }
    public func encode(to encoder: CREncoder) throws {
        willEncode()
        try self[keyPath: Self.fields.0.1].encode(to: encoder); try self[keyPath: Self.fields.1.1].encode(to: encoder)
        try self[keyPath: Self.fields.2.1].encode(to: encoder); try self[keyPath: Self.fields.3.1].encode(to: encoder)
        try self[keyPath: Self.fields.4.1].encode(to: encoder); try self[keyPath: Self.fields.5.1].encode(to: encoder)
        try CRStructHelpers.encodeAdditional(additionalFields, to: encoder)
    }
    public mutating func merge(_ other: Self) { _ = merge(other) as MergeResult }
    public mutating func merge(_ other: Self) -> MergeResult {
        let r1: MergeResult = self[keyPath: Self.fields.0.1].merge(other[keyPath: Self.fields.0.1])
        let r2: MergeResult = self[keyPath: Self.fields.1.1].merge(other[keyPath: Self.fields.1.1])
        let r3: MergeResult = self[keyPath: Self.fields.2.1].merge(other[keyPath: Self.fields.2.1])
        let r4: MergeResult = self[keyPath: Self.fields.3.1].merge(other[keyPath: Self.fields.3.1])
        let r5: MergeResult = self[keyPath: Self.fields.4.1].merge(other[keyPath: Self.fields.4.1])
        let r6: MergeResult = self[keyPath: Self.fields.5.1].merge(other[keyPath: Self.fields.5.1])
        let ra = CRStructHelpers.mergeAdditional(&additionalFields, with: other.additionalFields)
        didMerge()
        return MergeResult(changed: r1.changed || r2.changed || r3.changed || r4.changed || r5.changed || r6.changed || ra)
    }
    public func hasDelta(from other: Self) -> Bool {
        self[keyPath: Self.fields.0.1].hasDelta(from: other[keyPath: Self.fields.0.1]) || self[keyPath: Self.fields.1.1].hasDelta(from: other[keyPath: Self.fields.1.1]) ||
        self[keyPath: Self.fields.2.1].hasDelta(from: other[keyPath: Self.fields.2.1]) || self[keyPath: Self.fields.3.1].hasDelta(from: other[keyPath: Self.fields.3.1]) ||
        self[keyPath: Self.fields.4.1].hasDelta(from: other[keyPath: Self.fields.4.1]) || self[keyPath: Self.fields.5.1].hasDelta(from: other[keyPath: Self.fields.5.1]) ||
        CRStructHelpers.hasAdditionalDelta(additionalFields, from: other.additionalFields)
    }
    public func delta(_ context: CRContext, from other: Self) -> CRStructMergeableDelta_6<Self>? {
        let d1 = self[keyPath: Self.fields.0.1].delta(context, from: other[keyPath: Self.fields.0.1])
        let d2 = self[keyPath: Self.fields.1.1].delta(context, from: other[keyPath: Self.fields.1.1])
        let d3 = self[keyPath: Self.fields.2.1].delta(context, from: other[keyPath: Self.fields.2.1])
        let d4 = self[keyPath: Self.fields.3.1].delta(context, from: other[keyPath: Self.fields.3.1])
        let d5 = self[keyPath: Self.fields.4.1].delta(context, from: other[keyPath: Self.fields.4.1])
        let d6 = self[keyPath: Self.fields.5.1].delta(context, from: other[keyPath: Self.fields.5.1])
        return (d1 == nil && d2 == nil && d3 == nil && d4 == nil && d5 == nil && d6 == nil) ? nil : CRStructMergeableDelta_6(d1: d1, d2: d2, d3: d3, d4: d4, d5: d5, d6: d6)
    }
    public func canMerge(delta: CRStructMergeableDelta_6<Self>) -> Bool {
        CRStructHelpers.canMergeOptionalDelta(self[keyPath: Self.fields.0.1], delta: delta.d1) &&
        CRStructHelpers.canMergeOptionalDelta(self[keyPath: Self.fields.1.1], delta: delta.d2) &&
        CRStructHelpers.canMergeOptionalDelta(self[keyPath: Self.fields.2.1], delta: delta.d3) &&
        CRStructHelpers.canMergeOptionalDelta(self[keyPath: Self.fields.3.1], delta: delta.d4) &&
        CRStructHelpers.canMergeOptionalDelta(self[keyPath: Self.fields.4.1], delta: delta.d5) &&
        CRStructHelpers.canMergeOptionalDelta(self[keyPath: Self.fields.5.1], delta: delta.d6)
    }
    public mutating func merge(delta: CRStructMergeableDelta_6<Self>) -> Bool {
        let c1 = CRStructHelpers.mergeFieldDelta(&self[keyPath: Self.fields.0.1], delta: delta.d1)
        let c2 = CRStructHelpers.mergeFieldDelta(&self[keyPath: Self.fields.1.1], delta: delta.d2)
        let c3 = CRStructHelpers.mergeFieldDelta(&self[keyPath: Self.fields.2.1], delta: delta.d3)
        let c4 = CRStructHelpers.mergeFieldDelta(&self[keyPath: Self.fields.3.1], delta: delta.d4)
        let c5 = CRStructHelpers.mergeFieldDelta(&self[keyPath: Self.fields.4.1], delta: delta.d5)
        let c6 = CRStructHelpers.mergeFieldDelta(&self[keyPath: Self.fields.5.1], delta: delta.d6)
        if c1 || c2 || c3 || c4 || c5 || c6 { didMerge() }
        return c1 || c2 || c3 || c4 || c5 || c6
    }
    public func newRefs(from other: Self) -> Set<CRKeyPath> {
        self[keyPath: Self.fields.0.1].newRefs(from: other[keyPath: Self.fields.0.1])
            .union(self[keyPath: Self.fields.1.1].newRefs(from: other[keyPath: Self.fields.1.1]))
            .union(self[keyPath: Self.fields.2.1].newRefs(from: other[keyPath: Self.fields.2.1]))
            .union(self[keyPath: Self.fields.3.1].newRefs(from: other[keyPath: Self.fields.3.1]))
            .union(self[keyPath: Self.fields.4.1].newRefs(from: other[keyPath: Self.fields.4.1]))
            .union(self[keyPath: Self.fields.5.1].newRefs(from: other[keyPath: Self.fields.5.1]))
    }
}

// MARK: - CRStruct_7

public protocol CRStruct_7: CRStruct_Base_7 {}

public struct CRStructMergeableDelta_7<S: CRStruct_7>: PartialCRDT {
    internal var d1: S.Type_1.Partial?, d2: S.Type_2.Partial?, d3: S.Type_3.Partial?, d4: S.Type_4.Partial?, d5: S.Type_5.Partial?, d6: S.Type_6.Partial?, d7: S.Type_7.Partial?
    public init(d1: S.Type_1.Partial? = nil, d2: S.Type_2.Partial? = nil, d3: S.Type_3.Partial? = nil, d4: S.Type_4.Partial? = nil, d5: S.Type_5.Partial? = nil, d6: S.Type_6.Partial? = nil, d7: S.Type_7.Partial? = nil) {
        self.d1 = d1; self.d2 = d2; self.d3 = d3; self.d4 = d4; self.d5 = d5; self.d6 = d6; self.d7 = d7
    }
    public init(from decoder: CRDecoder) throws {
        d1 = try CRStructHelpers.decodeOptionalDelta(S.Type_1.Partial.self, from: decoder)
        d2 = try CRStructHelpers.decodeOptionalDelta(S.Type_2.Partial.self, from: decoder)
        d3 = try CRStructHelpers.decodeOptionalDelta(S.Type_3.Partial.self, from: decoder)
        d4 = try CRStructHelpers.decodeOptionalDelta(S.Type_4.Partial.self, from: decoder)
        d5 = try CRStructHelpers.decodeOptionalDelta(S.Type_5.Partial.self, from: decoder)
        d6 = try CRStructHelpers.decodeOptionalDelta(S.Type_6.Partial.self, from: decoder)
        d7 = try CRStructHelpers.decodeOptionalDelta(S.Type_7.Partial.self, from: decoder)
    }
    public func encode(to encoder: CREncoder) throws {
        try CRStructHelpers.encodeOptionalDelta(d1, to: encoder); try CRStructHelpers.encodeOptionalDelta(d2, to: encoder)
        try CRStructHelpers.encodeOptionalDelta(d3, to: encoder); try CRStructHelpers.encodeOptionalDelta(d4, to: encoder)
        try CRStructHelpers.encodeOptionalDelta(d5, to: encoder); try CRStructHelpers.encodeOptionalDelta(d6, to: encoder)
        try CRStructHelpers.encodeOptionalDelta(d7, to: encoder)
    }
    public func visitReferences(_ visitor: any ReferenceVisitor) {
        d1?.visitReferences(visitor); d2?.visitReferences(visitor); d3?.visitReferences(visitor)
        d4?.visitReferences(visitor); d5?.visitReferences(visitor); d6?.visitReferences(visitor); d7?.visitReferences(visitor)
    }
    public func canMerge(delta: Self) -> Bool { true }
    public mutating func merge(delta: Self) -> Bool {
        let c1 = CRStructHelpers.mergeOptionalDelta(&d1, with: delta.d1), c2 = CRStructHelpers.mergeOptionalDelta(&d2, with: delta.d2)
        let c3 = CRStructHelpers.mergeOptionalDelta(&d3, with: delta.d3), c4 = CRStructHelpers.mergeOptionalDelta(&d4, with: delta.d4)
        let c5 = CRStructHelpers.mergeOptionalDelta(&d5, with: delta.d5), c6 = CRStructHelpers.mergeOptionalDelta(&d6, with: delta.d6)
        let c7 = CRStructHelpers.mergeOptionalDelta(&d7, with: delta.d7)
        return c1 || c2 || c3 || c4 || c5 || c6 || c7
    }
}

extension CRStruct_7 {
    public static var fieldKeys: [String] { [fields.0.0, fields.1.0, fields.2.0, fields.3.0, fields.4.0, fields.5.0, fields.6.0] }
    public var minEncodingVersion: CRCodableVersion {
        [self[keyPath: Self.fields.0.1].minEncodingVersion, self[keyPath: Self.fields.1.1].minEncodingVersion, self[keyPath: Self.fields.2.1].minEncodingVersion, self[keyPath: Self.fields.3.1].minEncodingVersion, self[keyPath: Self.fields.4.1].minEncodingVersion, self[keyPath: Self.fields.5.1].minEncodingVersion, self[keyPath: Self.fields.6.1].minEncodingVersion].max() ?? .version2
    }
    public func visitReferences(_ visitor: any ReferenceVisitor) {
        self[keyPath: Self.fields.0.1].visitReferences(visitor); self[keyPath: Self.fields.1.1].visitReferences(visitor)
        self[keyPath: Self.fields.2.1].visitReferences(visitor); self[keyPath: Self.fields.3.1].visitReferences(visitor)
        self[keyPath: Self.fields.4.1].visitReferences(visitor); self[keyPath: Self.fields.5.1].visitReferences(visitor)
        self[keyPath: Self.fields.6.1].visitReferences(visitor)
        for (_, v) in additionalFields { v.visitReferences(visitor) }
    }
    public func needToFinalizeTimestamps() -> Bool {
        self[keyPath: Self.fields.0.1].needToFinalizeTimestamps() || self[keyPath: Self.fields.1.1].needToFinalizeTimestamps() ||
        self[keyPath: Self.fields.2.1].needToFinalizeTimestamps() || self[keyPath: Self.fields.3.1].needToFinalizeTimestamps() ||
        self[keyPath: Self.fields.4.1].needToFinalizeTimestamps() || self[keyPath: Self.fields.5.1].needToFinalizeTimestamps() ||
        self[keyPath: Self.fields.6.1].needToFinalizeTimestamps() || additionalFields.values.contains { $0.needToFinalizeTimestamps() }
    }
    public func finalizeTimestamps(_ context: CRContext) {
        self[keyPath: Self.fields.0.1].finalizeTimestamps(context); self[keyPath: Self.fields.1.1].finalizeTimestamps(context)
        self[keyPath: Self.fields.2.1].finalizeTimestamps(context); self[keyPath: Self.fields.3.1].finalizeTimestamps(context)
        self[keyPath: Self.fields.4.1].finalizeTimestamps(context); self[keyPath: Self.fields.5.1].finalizeTimestamps(context)
        self[keyPath: Self.fields.6.1].finalizeTimestamps(context)
        for (_, v) in additionalFields { v.finalizeTimestamps(context) }
    }
    public func observableDifference(from other: Self, with differencer: (any ReferenceDifferencer)?) -> ObservableDifference? { nil }
    public func actionUndoingDifference(from other: Self) -> (Type_1.MutatingAction?, Type_2.MutatingAction?, Type_3.MutatingAction?, Type_4.MutatingAction?, Type_5.MutatingAction?, Type_6.MutatingAction?, Type_7.MutatingAction?)? {
        let a1 = self[keyPath: Self.fields.0.1].actionUndoingDifference(from: other[keyPath: Self.fields.0.1])
        let a2 = self[keyPath: Self.fields.1.1].actionUndoingDifference(from: other[keyPath: Self.fields.1.1])
        let a3 = self[keyPath: Self.fields.2.1].actionUndoingDifference(from: other[keyPath: Self.fields.2.1])
        let a4 = self[keyPath: Self.fields.3.1].actionUndoingDifference(from: other[keyPath: Self.fields.3.1])
        let a5 = self[keyPath: Self.fields.4.1].actionUndoingDifference(from: other[keyPath: Self.fields.4.1])
        let a6 = self[keyPath: Self.fields.5.1].actionUndoingDifference(from: other[keyPath: Self.fields.5.1])
        let a7 = self[keyPath: Self.fields.6.1].actionUndoingDifference(from: other[keyPath: Self.fields.6.1])
        return (a1 == nil && a2 == nil && a3 == nil && a4 == nil && a5 == nil && a6 == nil && a7 == nil) ? nil : (a1, a2, a3, a4, a5, a6, a7)
    }
    public mutating func apply(_ action: (Type_1.MutatingAction?, Type_2.MutatingAction?, Type_3.MutatingAction?, Type_4.MutatingAction?, Type_5.MutatingAction?, Type_6.MutatingAction?, Type_7.MutatingAction?)?) {
        guard let a = action else { return }
        self[keyPath: Self.fields.0.1].apply(a.0); self[keyPath: Self.fields.1.1].apply(a.1); self[keyPath: Self.fields.2.1].apply(a.2)
        self[keyPath: Self.fields.3.1].apply(a.3); self[keyPath: Self.fields.4.1].apply(a.4); self[keyPath: Self.fields.5.1].apply(a.5)
        self[keyPath: Self.fields.6.1].apply(a.6)
    }
    public func copy(renamingReferences map: [CRKeyPath: CRKeyPath]?) -> Self { var m = map ?? [:]; return copy(renamingReferences: &m) }
    public func copy(renamingReferences map: inout [CRKeyPath: CRKeyPath]) -> Self {
        var c = self
        c[keyPath: Self.fields.0.1] = self[keyPath: Self.fields.0.1].copy(renamingReferences: &map)
        c[keyPath: Self.fields.1.1] = self[keyPath: Self.fields.1.1].copy(renamingReferences: &map)
        c[keyPath: Self.fields.2.1] = self[keyPath: Self.fields.2.1].copy(renamingReferences: &map)
        c[keyPath: Self.fields.3.1] = self[keyPath: Self.fields.3.1].copy(renamingReferences: &map)
        c[keyPath: Self.fields.4.1] = self[keyPath: Self.fields.4.1].copy(renamingReferences: &map)
        c[keyPath: Self.fields.5.1] = self[keyPath: Self.fields.5.1].copy(renamingReferences: &map)
        c[keyPath: Self.fields.6.1] = self[keyPath: Self.fields.6.1].copy(renamingReferences: &map)
        c.additionalFields = CRStructHelpers.copyAdditional(additionalFields, renaming: &map)
        return c
    }
    public init(from decoder: CRDecoder) throws {
        self.init()
        self[keyPath: Self.fields.0.1] = try Type_1(from: decoder); self[keyPath: Self.fields.1.1] = try Type_2(from: decoder)
        self[keyPath: Self.fields.2.1] = try Type_3(from: decoder); self[keyPath: Self.fields.3.1] = try Type_4(from: decoder)
        self[keyPath: Self.fields.4.1] = try Type_5(from: decoder); self[keyPath: Self.fields.5.1] = try Type_6(from: decoder)
        self[keyPath: Self.fields.6.1] = try Type_7(from: decoder)
        self.additionalFields = try CRStructHelpers.decodeAdditional(from: decoder)
    }
    public func encode(to encoder: CREncoder) throws {
        willEncode()
        try self[keyPath: Self.fields.0.1].encode(to: encoder); try self[keyPath: Self.fields.1.1].encode(to: encoder)
        try self[keyPath: Self.fields.2.1].encode(to: encoder); try self[keyPath: Self.fields.3.1].encode(to: encoder)
        try self[keyPath: Self.fields.4.1].encode(to: encoder); try self[keyPath: Self.fields.5.1].encode(to: encoder)
        try self[keyPath: Self.fields.6.1].encode(to: encoder)
        try CRStructHelpers.encodeAdditional(additionalFields, to: encoder)
    }
    public mutating func merge(_ other: Self) { _ = merge(other) as MergeResult }
    public mutating func merge(_ other: Self) -> MergeResult {
        let r1: MergeResult = self[keyPath: Self.fields.0.1].merge(other[keyPath: Self.fields.0.1])
        let r2: MergeResult = self[keyPath: Self.fields.1.1].merge(other[keyPath: Self.fields.1.1])
        let r3: MergeResult = self[keyPath: Self.fields.2.1].merge(other[keyPath: Self.fields.2.1])
        let r4: MergeResult = self[keyPath: Self.fields.3.1].merge(other[keyPath: Self.fields.3.1])
        let r5: MergeResult = self[keyPath: Self.fields.4.1].merge(other[keyPath: Self.fields.4.1])
        let r6: MergeResult = self[keyPath: Self.fields.5.1].merge(other[keyPath: Self.fields.5.1])
        let r7: MergeResult = self[keyPath: Self.fields.6.1].merge(other[keyPath: Self.fields.6.1])
        let ra = CRStructHelpers.mergeAdditional(&additionalFields, with: other.additionalFields)
        didMerge()
        return MergeResult(changed: r1.changed || r2.changed || r3.changed || r4.changed || r5.changed || r6.changed || r7.changed || ra)
    }
    public func hasDelta(from other: Self) -> Bool {
        self[keyPath: Self.fields.0.1].hasDelta(from: other[keyPath: Self.fields.0.1]) || self[keyPath: Self.fields.1.1].hasDelta(from: other[keyPath: Self.fields.1.1]) ||
        self[keyPath: Self.fields.2.1].hasDelta(from: other[keyPath: Self.fields.2.1]) || self[keyPath: Self.fields.3.1].hasDelta(from: other[keyPath: Self.fields.3.1]) ||
        self[keyPath: Self.fields.4.1].hasDelta(from: other[keyPath: Self.fields.4.1]) || self[keyPath: Self.fields.5.1].hasDelta(from: other[keyPath: Self.fields.5.1]) ||
        self[keyPath: Self.fields.6.1].hasDelta(from: other[keyPath: Self.fields.6.1]) || CRStructHelpers.hasAdditionalDelta(additionalFields, from: other.additionalFields)
    }
    public func delta(_ context: CRContext, from other: Self) -> CRStructMergeableDelta_7<Self>? {
        let d1 = self[keyPath: Self.fields.0.1].delta(context, from: other[keyPath: Self.fields.0.1])
        let d2 = self[keyPath: Self.fields.1.1].delta(context, from: other[keyPath: Self.fields.1.1])
        let d3 = self[keyPath: Self.fields.2.1].delta(context, from: other[keyPath: Self.fields.2.1])
        let d4 = self[keyPath: Self.fields.3.1].delta(context, from: other[keyPath: Self.fields.3.1])
        let d5 = self[keyPath: Self.fields.4.1].delta(context, from: other[keyPath: Self.fields.4.1])
        let d6 = self[keyPath: Self.fields.5.1].delta(context, from: other[keyPath: Self.fields.5.1])
        let d7 = self[keyPath: Self.fields.6.1].delta(context, from: other[keyPath: Self.fields.6.1])
        return (d1 == nil && d2 == nil && d3 == nil && d4 == nil && d5 == nil && d6 == nil && d7 == nil) ? nil : CRStructMergeableDelta_7(d1: d1, d2: d2, d3: d3, d4: d4, d5: d5, d6: d6, d7: d7)
    }
    public func canMerge(delta: CRStructMergeableDelta_7<Self>) -> Bool {
        CRStructHelpers.canMergeOptionalDelta(self[keyPath: Self.fields.0.1], delta: delta.d1) &&
        CRStructHelpers.canMergeOptionalDelta(self[keyPath: Self.fields.1.1], delta: delta.d2) &&
        CRStructHelpers.canMergeOptionalDelta(self[keyPath: Self.fields.2.1], delta: delta.d3) &&
        CRStructHelpers.canMergeOptionalDelta(self[keyPath: Self.fields.3.1], delta: delta.d4) &&
        CRStructHelpers.canMergeOptionalDelta(self[keyPath: Self.fields.4.1], delta: delta.d5) &&
        CRStructHelpers.canMergeOptionalDelta(self[keyPath: Self.fields.5.1], delta: delta.d6) &&
        CRStructHelpers.canMergeOptionalDelta(self[keyPath: Self.fields.6.1], delta: delta.d7)
    }
    public mutating func merge(delta: CRStructMergeableDelta_7<Self>) -> Bool {
        let c1 = CRStructHelpers.mergeFieldDelta(&self[keyPath: Self.fields.0.1], delta: delta.d1)
        let c2 = CRStructHelpers.mergeFieldDelta(&self[keyPath: Self.fields.1.1], delta: delta.d2)
        let c3 = CRStructHelpers.mergeFieldDelta(&self[keyPath: Self.fields.2.1], delta: delta.d3)
        let c4 = CRStructHelpers.mergeFieldDelta(&self[keyPath: Self.fields.3.1], delta: delta.d4)
        let c5 = CRStructHelpers.mergeFieldDelta(&self[keyPath: Self.fields.4.1], delta: delta.d5)
        let c6 = CRStructHelpers.mergeFieldDelta(&self[keyPath: Self.fields.5.1], delta: delta.d6)
        let c7 = CRStructHelpers.mergeFieldDelta(&self[keyPath: Self.fields.6.1], delta: delta.d7)
        if c1 || c2 || c3 || c4 || c5 || c6 || c7 { didMerge() }
        return c1 || c2 || c3 || c4 || c5 || c6 || c7
    }
    public func newRefs(from other: Self) -> Set<CRKeyPath> {
        self[keyPath: Self.fields.0.1].newRefs(from: other[keyPath: Self.fields.0.1])
            .union(self[keyPath: Self.fields.1.1].newRefs(from: other[keyPath: Self.fields.1.1]))
            .union(self[keyPath: Self.fields.2.1].newRefs(from: other[keyPath: Self.fields.2.1]))
            .union(self[keyPath: Self.fields.3.1].newRefs(from: other[keyPath: Self.fields.3.1]))
            .union(self[keyPath: Self.fields.4.1].newRefs(from: other[keyPath: Self.fields.4.1]))
            .union(self[keyPath: Self.fields.5.1].newRefs(from: other[keyPath: Self.fields.5.1]))
            .union(self[keyPath: Self.fields.6.1].newRefs(from: other[keyPath: Self.fields.6.1]))
    }
}
