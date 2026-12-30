// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@preconcurrency import Foundation

public enum CRCodableVersion: Int, Equatable, Hashable, Comparable, Codable, Sendable {
    case version1 = 1
    case version2 = 2
    case version3 = 3
    case version4 = 4

    public static func < (lhs: CRCodableVersion, rhs: CRCodableVersion) -> Bool {
        lhs.rawValue < rhs.rawValue
    }
}

public struct MergeResult: Equatable, Hashable, Sendable {
    public var changed: Bool

    public init(changed: Bool = false) {
        self.changed = changed
    }

    public static let unchanged = MergeResult(changed: false)
    public static let merged = MergeResult(changed: true)
}

public enum CRAffinity: Int, Equatable, Hashable, Codable, Sendable {
    case before = 0
    case after = 1
}

public struct Move: Equatable, Hashable, Codable, Sendable {
    public var from: Int
    public var to: Int

    public init(from: Int, to: Int) {
        self.from = from
        self.to = to
    }
}

public protocol EncryptionDelegate: AnyObject {}

public protocol ReferenceVisitor: AnyObject {
    func visit(_ ref: CRKeyPath)
}

public protocol ReferenceDifferencer: AnyObject {
    func hasDifference(for ref: CRKeyPath) -> Bool
}

public enum CRCodingError: Error, Equatable {
    case invalidData
    case typeMismatch
    case endOfStream
    case invalidKey
    case unsupportedAppFormat(Int16)
}

public struct CRKeyPath: Equatable, Hashable, CustomStringConvertible, Codable, Sendable {
    public let rawValue: Data
    private let storedUUID: UUID?
    private let storedComponents: [CRKeyPath]?

    public init(_ uuid: UUID) {
        self.storedUUID = uuid
        self.storedComponents = nil
        var bytes = uuid.uuid
        self.rawValue = withUnsafeBytes(of: &bytes) { Data($0) }
    }

    public init<S: Sequence>(_ components: S) where S.Element == CRKeyPath {
        let list = Array(components)
        self.storedUUID = list.count == 1 ? list[0].uuid : nil
        self.storedComponents = list
        var combined = Data()
        for item in list {
            var count = UInt32(item.rawValue.count).bigEndian
            withUnsafeBytes(of: &count) { combined.append(contentsOf: $0) }
            combined.append(item.rawValue)
        }
        self.rawValue = combined
    }

    public init(rawValue: Data) {
        self.rawValue = rawValue
        if rawValue.count == 16 {
            let b = Array(rawValue)
            self.storedUUID = UUID(uuid: (
                b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7],
                b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15]
            ))
        } else {
            self.storedUUID = nil
        }
        self.storedComponents = nil
    }

    public init(string: String) {
        if let parsed = UUID(uuidString: string) {
            self.init(parsed)
        } else {
            self.init(rawValue: Data(string.utf8))
        }
    }

    public var uuid: UUID? {
        storedUUID
    }

    public var components: [CRKeyPath]? {
        storedComponents
    }

    public var description: String {
        if let u = storedUUID {
            return u.uuidString
        }
        if let comps = storedComponents {
            return comps.map(\.description).joined(separator: "/")
        }
        return rawValue.map { String(format: "%02x", $0) }.joined()
    }

    public static func == (lhs: CRKeyPath, rhs: CRKeyPath) -> Bool {
        lhs.rawValue == rhs.rawValue
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(rawValue)
    }
}

open class CRContext: @unchecked Sendable {
    public let replicaID: UUID
    public let uniqueAssetManager: Bool
    private let lock = NSLock()
    private weak var _encryptionDelegate: (any EncryptionDelegate)?
    private var logicalClock: Int64 = 0

    public var encryptionDelegate: (any EncryptionDelegate)? {
        get {
            lock.lock()
            defer { lock.unlock() }
            return _encryptionDelegate
        }
        set {
            lock.lock()
            defer { lock.unlock() }
            _encryptionDelegate = newValue
        }
    }

    public init(
        replicaID: UUID = UUID(),
        uniqueAssetManager: Bool = false,
        encryptionDelegate: (any EncryptionDelegate)? = nil
    ) {
        self.replicaID = replicaID
        self.uniqueAssetManager = uniqueAssetManager
        self._encryptionDelegate = encryptionDelegate
    }

    public static func newTransientContext(
        uniqueAssetManager: Bool = false,
        encryptionDelegate: (any EncryptionDelegate)? = nil
    ) -> CRContext {
        CRContext(uniqueAssetManager: uniqueAssetManager, encryptionDelegate: encryptionDelegate)
    }

    internal func nextTimestamp() -> Int64 {
        lock.lock()
        defer { lock.unlock() }
        logicalClock += 1
        return logicalClock
    }
}

open class CREncoder {
    open class CRValueContainer {
        internal var buffer: Data

        public init() {
            self.buffer = Data()
        }

        internal func writeTag(_ tag: UInt8) {
            buffer.append(tag)
        }

        internal func writeUInt32(_ value: UInt32) {
            var be = value.bigEndian
            withUnsafeBytes(of: &be) { buffer.append(contentsOf: $0) }
        }

        open func encode(_ value: Data) throws {
            guard let count = UInt32(exactly: value.count) else { throw CRCodingError.invalidData }
            writeTag(1)
            writeUInt32(count)
            buffer.append(value)
        }

        open func encode(_ value: String) throws {
            let utf8 = Data(value.utf8)
            guard let count = UInt32(exactly: utf8.count) else { throw CRCodingError.invalidData }
            writeTag(2)
            writeUInt32(count)
            buffer.append(utf8)
        }

        open func encode(_ value: Int64) throws {
            writeTag(3)
            var be = value.bigEndian
            withUnsafeBytes(of: &be) { buffer.append(contentsOf: $0) }
        }

        internal func encodeDouble(_ value: Double) throws {
            try encode(Int64(bitPattern: value.bitPattern))
        }

        internal func encodeBool(_ value: Bool) throws {
            try encode(Int64(value ? 1 : 0))
        }
    }

    public let context: CRContext
    public let version: CRCodableVersion
    internal let container = CRValueContainer()

    public init(context: CRContext = CRContext(), version: CRCodableVersion = .version4) {
        self.context = context
        self.version = version
    }

    open func valueContainer() throws -> CRValueContainer {
        container
    }

    public func encodedData() -> Data {
        container.buffer
    }
}

open class CRDecoder {
    open class CRValueContainer {
        internal let data: Data
        internal var offset: Int = 0

        public init(data: Data) {
            self.data = data
        }

        internal func readByte() throws -> UInt8 {
            guard offset < data.count else { throw CRCodingError.endOfStream }
            let b = data[data.startIndex + offset]
            offset += 1
            return b
        }

        internal func readUInt32() throws -> UInt32 {
            guard 4 <= data.count - offset else { throw CRCodingError.endOfStream }
            var raw: UInt32 = 0
            let start = data.startIndex + offset
            _ = withUnsafeMutableBytes(of: &raw) { dst in
                data.copyBytes(to: dst, from: start..<(start + 4))
            }
            offset += 4
            return UInt32(bigEndian: raw)
        }

        internal func readCount() throws -> Int {
            let raw = try decode(Int64.self)
            let remaining = data.count - offset
            guard raw >= 0, raw <= Int64(remaining) else { throw CRCodingError.invalidData }
            return Int(raw)
        }

        open func decode(_ type: Data.Type) throws -> Data {
            let tag = try readByte()
            guard tag == 1 else { throw CRCodingError.typeMismatch }
            let count = Int(try readUInt32())
            guard count >= 0, count <= data.count - offset else { throw CRCodingError.endOfStream }
            let start = data.startIndex + offset
            let result = Data(data[start..<(start + count)])
            offset += count
            return result
        }

        open func decode(_ type: String.Type) throws -> String {
            let tag = try readByte()
            guard tag == 2 else { throw CRCodingError.typeMismatch }
            let count = Int(try readUInt32())
            guard count >= 0, count <= data.count - offset else { throw CRCodingError.endOfStream }
            let start = data.startIndex + offset
            let slice = data[start..<(start + count)]
            offset += count
            guard let s = String(data: slice, encoding: .utf8) else {
                throw CRCodingError.invalidData
            }
            return s
        }

        open func decode(_ type: Int64.Type) throws -> Int64 {
            let tag = try readByte()
            guard tag == 3 else { throw CRCodingError.typeMismatch }
            guard 8 <= data.count - offset else { throw CRCodingError.endOfStream }
            var raw: Int64 = 0
            let start = data.startIndex + offset
            _ = withUnsafeMutableBytes(of: &raw) { dst in
                data.copyBytes(to: dst, from: start..<(start + 8))
            }
            offset += 8
            return Int64(bigEndian: raw)
        }

        internal func decodeDouble() throws -> Double {
            let bits = try decode(Int64.self)
            return Double(bitPattern: UInt64(bitPattern: bits))
        }

        internal func decodeBool() throws -> Bool {
            try decode(Int64.self) != 0
        }
    }

    internal let container: CRValueContainer

    public init(data: Data) {
        self.container = CRValueContainer(data: data)
    }

    open func valueContainer() throws -> CRValueContainer {
        container
    }
}
