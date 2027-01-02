// Copyright (C) 2026 Darling developers
//
// The changes that a fetch reports, as Apple documents them for CKDatabase and CKSyncEngine.

@_exported import CloudKit // Clang module

extension CKDatabase {
    public enum DatabaseChange: Sendable {
        case modification(Modification)
        case deletion(Deletion)

        public struct Modification: @unchecked Sendable {
            public var zoneID: CKRecordZone.ID
        }

        public struct Deletion: @unchecked Sendable {
            public enum Reason: Sendable {
                case deleted
                case purged
                case encryptedDataReset
            }

            public var zoneID: CKRecordZone.ID
            public var reason: Reason
        }
    }

    public enum RecordZoneChange: Sendable {
        case modification(Modification)
        case deletion(Deletion)

        public struct Modification: @unchecked Sendable {
            public var record: CKRecord
        }

        public struct Deletion: @unchecked Sendable {
            public var recordID: CKRecord.ID
            public var recordType: String
        }

        public struct ZoneAttributesModification: @unchecked Sendable {
            public var zone: CKRecordZone
        }
    }
}
