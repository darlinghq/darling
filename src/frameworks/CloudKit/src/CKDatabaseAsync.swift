// Copyright (C) 2026 Lubos Dolezel
//
// The functions behind the async save and delete of CKDatabase in the Swift interface of CloudKit. They fail the way
// the completion handler forms do, with CKError.notAuthenticated when there is no iCloud account.

@_exported import CloudKit // Clang module
import Foundation

@available(macOS 12.0, *)
extension CKDatabase {
    public func _save(_ record: CKRecord) async throws -> CKRecord {
        try await withCheckedThrowingContinuation { continuation in
            save(record) { (saved: CKRecord?, error: Error?) in continuation.resume(with: result(saved, error)) }
        }
    }

    public func _save(_ subscription: CKSubscription) async throws -> CKSubscription {
        try await withCheckedThrowingContinuation { continuation in
            save(subscription) { (saved: CKSubscription?, error: Error?) in
                continuation.resume(with: result(saved, error))
            }
        }
    }

    public func _deleteRecord(withID recordID: CKRecord.ID) async throws -> CKRecord.ID {
        try await withCheckedThrowingContinuation { continuation in
            delete(withRecordID: recordID) { (deleted: CKRecord.ID?, error: Error?) in
                continuation.resume(with: result(deleted, error))
            }
        }
    }
}

private func result<Value>(_ value: Value?, _ error: Error?) -> Result<Value, Error> {
    if let value, error == nil {
        return .success(value)
    }
    return .failure(error ?? CocoaError(.featureUnsupported))
}
