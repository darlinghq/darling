// Copyright (C) 2026 Darling developers
//
// What CKSyncEngine still has to send, and the form in which an application saves it.

@_exported import CloudKit // Clang module
import Foundation

extension CKSyncEngine {
    public enum PendingDatabaseChange: @unchecked Sendable, Hashable {
        case saveZone(CKRecordZone)
        case deleteZone(CKRecordZone.ID)

        var zoneID: CKRecordZone.ID {
            switch self {
            case .saveZone(let zone): return zone.zoneID
            case .deleteZone(let zoneID): return zoneID
            }
        }

        /// A zone is the same as one restored from a saved state, which is another object with the same ID.
        public static func == (left: PendingDatabaseChange, right: PendingDatabaseChange) -> Bool {
            switch (left, right) {
            case (.saveZone, .saveZone), (.deleteZone, .deleteZone): return left.zoneID == right.zoneID
            default: return false
            }
        }

        public func hash(into hasher: inout Hasher) {
            hasher.combine(zoneID)
        }
    }

    public enum PendingRecordZoneChange: @unchecked Sendable, Hashable {
        case saveRecord(CKRecord.ID)
        case deleteRecord(CKRecord.ID)

        var recordID: CKRecord.ID {
            switch self {
            case .saveRecord(let recordID), .deleteRecord(let recordID): return recordID
            }
        }
    }

    public final class State: @unchecked Sendable {
        private let lock = NSLock()
        private var contents: Contents
        /// Called after each change, outside the lock.
        var didChange: (@Sendable () -> Void)?

        init(_ serialization: Serialization?) {
            contents = serialization?.contents ?? Contents()
        }

        public var pendingDatabaseChanges: [PendingDatabaseChange] {
            read { $0.databaseChanges }
        }

        public var pendingRecordZoneChanges: [PendingRecordZoneChange] {
            read { $0.recordChanges }
        }

        /// For an application that keeps its own list of changes. It is not part of the saved state.
        public var hasPendingUntrackedChanges: Bool {
            get { read { $0.untracked } }
            set { change { $0.untracked = newValue } }
        }

        /// Always empty: without a server nothing is known to wait there.
        public var zoneIDsWithUnfetchedServerChanges: [CKRecordZone.ID] {
            []
        }

        public func add(pendingDatabaseChanges: [PendingDatabaseChange]) {
            change { $0.databaseChanges = merge($0.databaseChanges, pendingDatabaseChanges, by: \.zoneID) }
        }

        public func remove(pendingDatabaseChanges: [PendingDatabaseChange]) {
            let removed = Set(pendingDatabaseChanges)
            change { $0.databaseChanges.removeAll(where: removed.contains) }
        }

        public func add(pendingRecordZoneChanges: [PendingRecordZoneChange]) {
            change { $0.recordChanges = merge($0.recordChanges, pendingRecordZoneChanges, by: \.recordID) }
        }

        public func remove(pendingRecordZoneChanges: [PendingRecordZoneChange]) {
            let removed = Set(pendingRecordZoneChanges)
            change { $0.recordChanges.removeAll(where: removed.contains) }
        }

        var serialization: Serialization {
            Serialization(contents: read { $0 })
        }

        private func read<T>(_ body: (Contents) -> T) -> T {
            lock.lock()
            defer { lock.unlock() }
            return body(contents)
        }

        private func change(_ body: (inout Contents) -> Void) {
            lock.lock()
            let old = contents
            body(&contents)
            let changed = contents != old
            lock.unlock()
            if changed { didChange?() }
        }
    }
}

/// Appends the new changes. Of several for one record or zone only the last one stays.
private func merge<Change, ID: Hashable>(_ old: [Change], _ new: [Change], by id: (Change) -> ID) -> [Change] {
    var seen = Set<ID>()
    let latest = new.reversed().filter { seen.insert(id($0)).inserted }
    return old.filter { !seen.contains(id($0)) } + latest.reversed()
}

struct Contents: Equatable, @unchecked Sendable {
    var databaseChanges: [CKSyncEngine.PendingDatabaseChange] = []
    var recordChanges: [CKSyncEngine.PendingRecordZoneChange] = []
    var untracked = false
}

extension CKSyncEngine.State {
    /// The saved form is Darling's own; one that macOS wrote reads as an empty state.
    public struct Serialization: Codable, Sendable {
        let contents: Contents

        init(contents: Contents) {
            self.contents = contents
        }

        public init(deprecatedData: Data) {
            contents = Contents()
        }

        private enum Key: String, CodingKey { case darlingVersion, zones, records }

        private struct Zone: Codable {
            var delete: Bool, name: String, owner: String
        }

        private struct Record: Codable {
            var delete: Bool, name: String, zone: String, owner: String
        }

        public init(from decoder: Decoder) throws {
            var contents = Contents()
            let values = try decoder.container(keyedBy: Key.self)
            if try values.decodeIfPresent(Int.self, forKey: .darlingVersion) == 1 {
                contents.databaseChanges = try values.decode([Zone].self, forKey: .zones).map { zone in
                    let zoneID = CKRecordZone.ID(__zoneName: zone.name, ownerName: zone.owner)
                    return zone.delete ? .deleteZone(zoneID) : .saveZone(CKRecordZone(zoneID: zoneID))
                }
                contents.recordChanges = try values.decode([Record].self, forKey: .records).map { record in
                    let zoneID = CKRecordZone.ID(__zoneName: record.zone, ownerName: record.owner)
                    let recordID = CKRecord.ID(__recordName: record.name, zoneID: zoneID)
                    return record.delete ? .deleteRecord(recordID) : .saveRecord(recordID)
                }
            }
            self.contents = contents
        }

        public func encode(to encoder: Encoder) throws {
            var values = encoder.container(keyedBy: Key.self)
            try values.encode(1, forKey: .darlingVersion)
            try values.encode(contents.databaseChanges.map { change -> Zone in
                let zoneID = change.zoneID
                if case .deleteZone = change { return Zone(delete: true, name: zoneID.zoneName, owner: zoneID.ownerName) }
                return Zone(delete: false, name: zoneID.zoneName, owner: zoneID.ownerName)
            }, forKey: .zones)
            try values.encode(contents.recordChanges.map { change -> Record in
                let recordID = change.recordID, zoneID = recordID.zoneID
                if case .deleteRecord = change {
                    return Record(delete: true, name: recordID.recordName, zone: zoneID.zoneName, owner: zoneID.ownerName)
                }
                return Record(delete: false, name: recordID.recordName, zone: zoneID.zoneName, owner: zoneID.ownerName)
            }, forKey: .records)
        }
    }
}
