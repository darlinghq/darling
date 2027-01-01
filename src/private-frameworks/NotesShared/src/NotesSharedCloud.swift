// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CloudKit
import CoreData
import Foundation

public protocol CloudConfigurationValue {}

extension Bool: CloudConfigurationValue {}

private let sharedConfiguration = ICCloudConfiguration()

extension ICCloudConfiguration {
    @dynamicMemberLookup
    public struct Snapshot {
        public subscript<Value: CloudConfigurationValue>(dynamicMember keyPath: KeyPath<ICCloudConfiguration, Value>) -> Value? {
            unimplemented("ICCloudConfiguration.Snapshot values")
            return nil
        }
    }

    public static func loadSharedConfiguration(priority: TaskPriority?) async -> ICCloudConfiguration {
        sharedConfiguration
    }

    // No change ever arrives: unless the condition holds already, this waits until the task is cancelled.
    public func waitForConfigurationChange(where condition: @Sendable (Snapshot) -> Bool) async {
        if !condition(Snapshot()) {
            unimplemented("ICCloudConfiguration changes")
            try? await Task.sleep(nanoseconds: UInt64.max / 2)
        }
    }
}

public struct CloudRecordSnapshot<Record: CKRecord> {
    fileprivate let record: Record

    public var id: CKRecord.ID { record.recordID }
}

extension NSObjectProtocol where Self: CKRecord {
    public func makeSnapshot() -> CloudRecordSnapshot<Self>? {
        (copy() as? Self).map { CloudRecordSnapshot(record: $0) }
    }

    public static func record(from snapshot: CloudRecordSnapshot<Self>) -> Self? {
        snapshot.record.copy() as? Self
    }
}
