// Copyright (C) 2026 Darling developers
//
// What CKSyncEngine is asked to fetch or send, and the batches that a delegate returns.

@_exported import CloudKit // Clang module
import Foundation

extension CKSyncEngine {
    public enum SyncReason: CustomStringConvertible, Sendable {
        case scheduled
        case manual

        public var description: String {
            switch self {
            case .scheduled: return "scheduled"
            case .manual: return "manual"
            }
        }
    }

    public struct FetchChangesOptions: @unchecked Sendable {
        public enum Scope: @unchecked Sendable {
            case all
            case allExcluding([CKRecordZone.ID])
            case zoneIDs([CKRecordZone.ID])
        }

        /// Not in the public SDK; the names come from an application's imports and the default values are Darling's.
        public struct ZoneConfiguration: Sendable {
            public var shouldFetchAssetContents: Bool
            public var resultsLimit: Int

            public init(shouldFetchAssetContents: Bool = true, resultsLimit: Int = 0) {
                self.shouldFetchAssetContents = shouldFetchAssetContents
                self.resultsLimit = resultsLimit
            }
        }

        public var scope: Scope
        public var operationGroup: CKOperationGroup
        public var prioritizedZoneIDs: [CKRecordZone.ID] = []
        public var defaultZoneConfiguration = ZoneConfiguration()
        public var zoneConfigurations: [CKRecordZone.ID: ZoneConfiguration] = [:]

        public init(scope: Scope = .all, operationGroup: CKOperationGroup? = nil) {
            self.scope = scope
            self.operationGroup = operationGroup ?? CKOperationGroup()
        }
    }

    public struct FetchChangesContext: Sendable {
        public let reason: SyncReason
        public let options: FetchChangesOptions
    }

    public struct SendChangesOptions: @unchecked Sendable {
        public enum Scope: @unchecked Sendable {
            case all
            case allExcluding([CKRecordZone.ID])
            case zoneIDs([CKRecordZone.ID])
            case recordIDs([CKRecord.ID])

            public func contains(_ pendingRecordZoneChange: PendingRecordZoneChange) -> Bool {
                let recordID = pendingRecordZoneChange.recordID
                switch self {
                case .all: return true
                case .allExcluding(let zoneIDs): return !zoneIDs.contains(recordID.zoneID)
                case .zoneIDs(let zoneIDs): return zoneIDs.contains(recordID.zoneID)
                case .recordIDs(let recordIDs): return recordIDs.contains(recordID)
                }
            }
        }

        public var scope: Scope
        public var operationGroup: CKOperationGroup

        public init(scope: Scope = .all, operationGroup: CKOperationGroup? = nil) {
            self.scope = scope
            self.operationGroup = operationGroup ?? CKOperationGroup()
        }
    }

    public struct SendChangesContext: Sendable {
        public let reason: SyncReason
        public let options: SendChangesOptions
    }

    public struct RecordZoneChangeBatch: @unchecked Sendable {
        // Measured on macOS 26: 250 changes, or 1.5 MiB with 214 to 280 bytes counted on top of each record's data.
        private static let maximumCount = 250
        private static let maximumSize = 1_572_864
        private static let sizePerRecord = 256

        public var recordsToSave: [CKRecord]
        public var recordIDsToDelete: [CKRecord.ID]
        public var atomicByZone: Bool

        public init(recordsToSave: [CKRecord] = [], recordIDsToDelete: [CKRecord.ID] = [], atomicByZone: Bool = false) {
            self.recordsToSave = recordsToSave
            self.recordIDsToDelete = recordIDsToDelete
            self.atomicByZone = atomicByZone
        }

        /// Takes the changes in order and ends at the first record that no longer fits. A record that is too large by
        /// itself still goes, alone. Nil if there is nothing to send.
        public init?(pendingChanges: [PendingRecordZoneChange],
                     recordProvider: @Sendable (CKRecord.ID) async -> CKRecord?) async {
            self.init()
            var size = 0
            for change in pendingChanges {
                if recordsToSave.count + recordIDsToDelete.count == Self.maximumCount { break }
                switch change {
                case .deleteRecord(let recordID):
                    recordIDsToDelete.append(recordID)
                case .saveRecord(let recordID):
                    guard let record = await recordProvider(recordID) else { continue }
                    size += Self.sizePerRecord + record.approximateSize
                    if size > Self.maximumSize && !recordsToSave.isEmpty { return }
                    recordsToSave.append(record)
                }
            }
            if recordsToSave.isEmpty && recordIDsToDelete.isEmpty { return nil }
        }
    }
}

extension CKRecord {
    /// Bytes of the data and text in the fields. Assets are sent separately and do not count.
    fileprivate var approximateSize: Int {
        func size(_ value: Any?) -> Int {
            switch value {
            case let data as Data: return data.count
            case let text as String: return text.utf8.count
            case let list as [Any]: return list.reduce(0) { $0 + size($1) }
            default: return 8
            }
        }
        return allKeys().reduce(0) { $0 + $1.utf8.count + size(object(forKey: $1)) }
    }
}
