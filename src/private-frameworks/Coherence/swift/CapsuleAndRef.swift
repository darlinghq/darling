// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@preconcurrency import Foundation

public struct CapsuleUndoAction {
    internal let applyClosure: (Any) -> Any

    internal init(applyClosure: @escaping (Any) -> Any) {
        self.applyClosure = applyClosure
    }
}

public struct CapsuleMergeableDelta {
    internal var payload: Data
    internal var finalized: Bool

    public init(payload: Data = Data(), finalized: Bool = true) {
        self.payload = payload
        self.finalized = finalized
    }

    public init<Root: CRDT>(serializedData: Data, in capsule: Capsule<Root>) throws {
        guard !serializedData.isEmpty else { throw CRCodingError.invalidData }
        self.payload = serializedData
        self.finalized = true
    }

    public func needsToFinalizeTimestamps() -> Bool {
        !finalized
    }

    public func finalizeTimestamps(_ context: CRContext) {
        _ = context.nextTimestamp()
    }

    public func deltaSerializedData(_ context: CRContext, version: CRCodableVersion) throws -> Data {
        _ = (context, version)
        return payload
    }
}

// A value of a Ref as it was read from serialized data. Its type is only known to the Ref that asks for it.
internal struct EncodedRefValue {
    let data: Data
}

private func refValue<T: CRDT>(_ stored: Any?) -> T? {
    if let encoded = stored as? EncodedRefValue {
        return try? T(from: CRDecoder(data: encoded.data))
    }
    return stored as? T
}

@dynamicMemberLookup
public struct Capsule<Root: CRDT>: CRMergeable {
    @dynamicMemberLookup
    public final class Ref {
        public var root: Root
        internal var store: [CRKeyPath: Any]

        internal init(root: Root, store: [CRKeyPath: Any]) {
            self.root = root
            self.store = store
        }

        public subscript<T>(dynamicMember keyPath: WritableKeyPath<Root, T>) -> T {
            get { root[keyPath: keyPath] }
            set { root[keyPath: keyPath] = newValue }
            _modify { yield &root[keyPath: keyPath] }
        }
    }

    @dynamicMemberLookup
    public struct ObservableDifference {
        public let root: Root.ObservableDifference
        internal let refDiffs: [CRKeyPath: Any]

        internal init(root: Root.ObservableDifference, refDiffs: [CRKeyPath: Any] = [:]) {
            self.root = root
            self.refDiffs = refDiffs
        }

        public subscript<T>(dynamicMember keyPath: WritableKeyPath<Root.ObservableDifference, T>) -> T {
            root[keyPath: keyPath]
        }
    }

    public var root: Root
    public let rootID: CRKeyPath
    internal var store: [CRKeyPath: Any]

    public init(_ root: Root, id: CRKeyPath) {
        self.root = root
        self.rootID = id
        self.store = [:]
    }

    public init(_ root: Root, id: String) {
        self.init(root, id: CRKeyPath(string: id))
    }

    public init(serializedData: Data) throws {
        try self.init(serializedData: serializedData, allowedAppFormats: nil, fileSignature: nil)
    }

    public init(
        serializedData: Data,
        allowedAppFormats: [Int16]?,
        fileSignature: Data?
    ) throws {
        let decoder = CRDecoder(data: serializedData)
        let c = try decoder.valueContainer()
        let sig = try c.decode(Data.self)
        if let expectedSig = fileSignature, expectedSig != sig {
            throw CRCodingError.invalidData
        }
        guard let appFormat = Int16(exactly: try c.decode(Int64.self)) else {
            throw CRCodingError.invalidData
        }
        if let allowed = allowedAppFormats, !allowed.isEmpty, !allowed.contains(appFormat) {
            throw CRCodingError.unsupportedAppFormat(appFormat)
        }
        let id = try CRKeyPath(from: decoder)
        let decodedRoot = try Root(from: decoder)
        var decodedStore: [CRKeyPath: Any] = [:]
        for _ in 0..<(try c.readCount()) {
            let key = try CRKeyPath(from: decoder)
            decodedStore[key] = EncodedRefValue(data: try c.decode(Data.self))
        }
        self.root = decodedRoot
        self.rootID = id
        self.store = decodedStore
    }

    public func serializedData(_ context: CRContext, version: CRCodableVersion) throws -> Data {
        try serializedData(context, version: version, allowedAppFormats: nil, fileSignature: nil)
    }

    public func serializedData(
        _ context: CRContext,
        version: CRCodableVersion,
        allowedAppFormats: [Int16]?,
        fileSignature: Data?
    ) throws -> Data {
        let encoder = CREncoder(context: context, version: version)
        let c = try encoder.valueContainer()
        try c.encode(fileSignature ?? Data())
        let format = allowedAppFormats?.first ?? root.minAppFormatVersion
        try c.encode(Int64(format))
        try rootID.encode(to: encoder)
        try root.encode(to: encoder)
        try c.encode(Int64(store.count))
        for (key, value) in store.sorted(by: { $0.key.rawValue.lexicographicallyPrecedes($1.key.rawValue) }) {
            try key.encode(to: encoder)
            if let encoded = value as? EncodedRefValue {
                try c.encode(encoded.data)
            } else if let codable = value as? any CRCodable {
                let valueEncoder = CREncoder(context: context, version: version)
                try codable.encode(to: valueEncoder)
                try c.encode(valueEncoder.encodedData())
            } else {
                throw CRCodingError.invalidData
            }
        }
        return encoder.encodedData()
    }

    public func finalizeTimestamps(_ context: CRContext) {
        root.finalizeTimestamps(context)
    }

    public func copy() -> Capsule<Root> {
        var copied = Capsule(root.copy(), id: rootID)
        copied.store = store
        return copied
    }

    public mutating func mutate<T>(_ body: (Ref) throws -> T) rethrows -> T {
        let ref = Ref(root: root, store: store)
        defer {
            root = ref.root
            store = ref.store
        }
        return try body(ref)
    }

    public subscript<T>(dynamicMember keyPath: WritableKeyPath<Root, T>) -> T {
        root[keyPath: keyPath]
    }

    public subscript<T: CRDT>(ref: Coherence.Ref<T>) -> T {
        if let existing: T = refValue(store[ref.id]) {
            return existing
        }
        return ref.fallbackValue
    }

    public func observableDifference(from other: Capsule<Root>) -> ObservableDifference? {
        guard let rootDiff = root.observableDifference(from: other.root, with: nil) else {
            return nil
        }
        return ObservableDifference(root: rootDiff)
    }

    public func actionUndoingDifference(from other: Capsule<Root>) -> CapsuleUndoAction? {
        guard let undo = root.actionUndoingDifference(from: other.root) else { return nil }
        return CapsuleUndoAction { anyRoot in
            guard var typed = anyRoot as? Root else { return anyRoot }
            typed.apply(undo)
            return typed
        }
    }

    public mutating func apply(_ action: CapsuleUndoAction?) {
        guard let action else { return }
        if let updated = action.applyClosure(root) as? Root {
            root = updated
        }
    }

    public func hasDelta(from other: Capsule<Root>) -> Bool {
        root.hasDelta(from: other.root)
    }

    public func delta(_ context: CRContext, from other: Capsule<Root>) -> CapsuleMergeableDelta? {
        guard root.hasDelta(from: other.root) else { return nil }
        guard let data = try? root.serializedData(context, version: .version4) else { return nil }
        return CapsuleMergeableDelta(payload: data, finalized: !root.needToFinalizeTimestamps())
    }

    public mutating func merge(delta: CapsuleMergeableDelta) -> Bool {
        guard let decoded = try? Root(serializedData: delta.payload) else { return false }
        let res: MergeResult = root.merge(decoded)
        return res.changed
    }

    public mutating func merge(_ other: Capsule<Root>) {
        _ = merge(other) as MergeResult
    }

    public mutating func merge(_ other: Capsule<Root>) -> MergeResult {
        for (k, v) in other.store where store[k] == nil {
            store[k] = v
        }
        return root.merge(other.root)
    }

    public mutating func merge<Other: CRDT>(_ other: Capsule<Other>) -> Bool {
        guard let typed = other as? Capsule<Root> else { return false }
        let res: MergeResult = merge(typed)
        return res.changed
    }
}

public struct Ref<Target: CRDT>: CRValue, Equatable {
    public enum ObservableDifference {
        case changed(Target.ObservableDifference)

        public subscript<R: CRDT>(
            _ diff: Capsule<R>.ObservableDifference?
        ) -> Target.ObservableDifference? {
            if case .changed(let inner) = self { return inner }
            return nil
        }
    }

    public let id: CRKeyPath
    internal var fallbackValue: Target

    public init<R: CRDT>(_ capsuleRef: Capsule<R>.Ref, _ value: Target, id: CRKeyPath?) {
        let resolvedID = id ?? CRKeyPath(UUID())
        self.id = resolvedID
        self.fallbackValue = value
        capsuleRef.store[resolvedID] = value
    }

    public init<R: CRDT>(_ capsuleRef: Capsule<R>.Ref, _ value: Target, identity: CRKeyPath?) {
        self.init(capsuleRef, value, id: identity)
    }

    public static var canContainReferences: Bool { true }

    public subscript<R: CRDT>(_ capsuleRef: Capsule<R>.Ref) -> Target {
        get {
            refValue(capsuleRef.store[id]) ?? fallbackValue
        }
        nonmutating _modify {
            var current: Target = refValue(capsuleRef.store[id]) ?? fallbackValue
            defer { capsuleRef.store[id] = current }
            yield &current
        }
    }

    public subscript<R: CRDT>(_ capsule: Capsule<R>) -> Target {
        refValue(capsule.store[id]) ?? fallbackValue
    }

    public static func == (lhs: Ref<Target>, rhs: Ref<Target>) -> Bool {
        lhs.id == rhs.id
    }

    public init(from decoder: CRDecoder) throws {
        self.id = try CRKeyPath(from: decoder)
        self.fallbackValue = try Target(from: decoder)
    }

    public func encode(to encoder: CREncoder) throws {
        try id.encode(to: encoder)
        try fallbackValue.encode(to: encoder)
    }

    public func visitReferences(_ visitor: any ReferenceVisitor) {
        visitor.visit(id)
    }

    public func copy(renamingReferences map: inout [CRKeyPath: CRKeyPath]) -> Ref<Target> {
        let renamed = map[id] ?? id
        var copy = self
        copy.fallbackValue = fallbackValue.copy(renamingReferences: &map)
        return Ref(id: renamed, fallbackValue: copy.fallbackValue)
    }

    private init(id: CRKeyPath, fallbackValue: Target) {
        self.id = id
        self.fallbackValue = fallbackValue
    }

    public func observableDifference(
        from other: Ref<Target>,
        with differencer: (any ReferenceDifferencer)?
    ) -> ObservableDifference? {
        if let inner = fallbackValue.observableDifference(from: other.fallbackValue, with: differencer) {
            return .changed(inner)
        }
        return nil
    }
}
