// Copyright (C) 2026 Lubos Dolezel
//
// The functions behind the async save and delete of CKDatabase in the Swift interface of CloudKit, and its async calls
// for several records. They fail the way the completion handler forms do, with CKError.notAuthenticated when there is no
// iCloud account.

@_exported import CloudKit // Clang module
import Foundation
import ObjectiveC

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

// The forms of the query calls that answer through a completion handler, with one result per matching record.
@available(macOS 12.0, *)
extension CKDatabase {
    public func fetch(withQuery query: CKQuery, inZoneWith zoneID: CKRecordZone.ID? = nil,
                      desiredKeys: [String]? = nil, resultsLimit: Int = CKQueryOperation.maximumResults,
                      completionHandler: @escaping (Result<(matchResults: [(CKRecord.ID, Result<CKRecord, Error>)],
                                                            queryCursor: CKQueryOperation.Cursor?), Error>) -> Void) {
        let operation = CKQueryOperation(query: query)
        operation.zoneID = zoneID
        answer(operation, desiredKeys, resultsLimit, completionHandler)
    }

    public func fetch(withCursor queryCursor: CKQueryOperation.Cursor, desiredKeys: [String]? = nil,
                      resultsLimit: Int = CKQueryOperation.maximumResults,
                      completionHandler: @escaping (Result<(matchResults: [(CKRecord.ID, Result<CKRecord, Error>)],
                                                            queryCursor: CKQueryOperation.Cursor?), Error>) -> Void) {
        answer(CKQueryOperation(cursor: queryCursor), desiredKeys, resultsLimit, completionHandler)
    }

    private func answer(_ operation: CKQueryOperation, _ desiredKeys: [String]?, _ resultsLimit: Int,
                        _ completionHandler: @escaping (Result<(matchResults: [(CKRecord.ID, Result<CKRecord, Error>)],
                                                                queryCursor: CKQueryOperation.Cursor?), Error>) -> Void) {
        operation.__desiredKeys = desiredKeys
        operation.resultsLimit = resultsLimit
        // The operation calls its blocks one after the other.
        var matches: [(CKRecord.ID, Result<CKRecord, Error>)] = []
        operation.recordFetchedBlock = { matches.append(($0.recordID, .success($0))) }
        operation.queryCompletionBlock = { cursor, error in
            if let error {
                completionHandler(.failure(error))
            } else {
                completionHandler(.success((matchResults: matches, queryCursor: cursor)))
            }
        }
        add(operation)
    }
}

@available(macOS 12.0, *)
extension CKDatabase {
    public func records(for ids: [CKRecord.ID], desiredKeys: [String]? = nil) async throws
        -> [CKRecord.ID: Result<CKRecord, Error>] {
        try await withCheckedThrowingContinuation { continuation in
            let operation = CKFetchRecordsOperation(recordIDs: ids)
            operation.__desiredKeys = desiredKeys
            operation.fetchRecordsCompletionBlock = { records, error in
                continuation.resume(with: itemResults(ids, error) { records?[$0] })
            }
            add(operation)
        }
    }

    public func records(continuingMatchFrom queryCursor: CKQueryOperation.Cursor, desiredKeys: [String]? = nil,
                        resultsLimit: Int = CKQueryOperation.maximumResults) async throws
        -> (matchResults: [(CKRecord.ID, Result<CKRecord, Error>)], queryCursor: CKQueryOperation.Cursor?) {
        try await withCheckedThrowingContinuation { continuation in
            fetch(withCursor: queryCursor, desiredKeys: desiredKeys, resultsLimit: resultsLimit) {
                continuation.resume(with: $0)
            }
        }
    }

    public func records(matching query: CKQuery, inZoneWith zoneID: CKRecordZone.ID? = nil,
                        desiredKeys: [String]? = nil,
                        resultsLimit: Int = CKQueryOperation.maximumResults) async throws
        -> (matchResults: [(CKRecord.ID, Result<CKRecord, Error>)], queryCursor: CKQueryOperation.Cursor?) {
        try await withCheckedThrowingContinuation { continuation in
            fetch(withQuery: query, inZoneWith: zoneID, desiredKeys: desiredKeys, resultsLimit: resultsLimit) {
                continuation.resume(with: $0)
            }
        }
    }

    public func modifyRecords(saving recordsToSave: [CKRecord], deleting recordIDsToDelete: [CKRecord.ID],
                              savePolicy: CKModifyRecordsOperation.RecordSavePolicy = .ifServerRecordUnchanged,
                              atomically: Bool = true) async throws
        -> (saveResults: [CKRecord.ID: Result<CKRecord, Error>], deleteResults: [CKRecord.ID: Result<Void, Error>]) {
        try await withCheckedThrowingContinuation { continuation in
            let operation = CKModifyRecordsOperation()
            operation.recordsToSave = recordsToSave
            operation.recordIDsToDelete = recordIDsToDelete
            operation.savePolicy = savePolicy
            operation.isAtomic = atomically
            operation.modifyRecordsCompletionBlock = { saved, deleted, error in
                continuation.resume(with: Result {
                    let savedByID = Dictionary((saved ?? []).map { ($0.recordID, $0) }, uniquingKeysWith: { $1 })
                    let saves = try itemResults(recordsToSave.map(\.recordID), error) { savedByID[$0] }.get()
                    let deletedIDs = Set(deleted ?? [])
                    let deletes = try itemResults(recordIDsToDelete, error) { deletedIDs.contains($0) ? () : nil }.get()
                    return (saveResults: saves, deleteResults: deletes)
                })
            }
            add(operation)
        }
    }

    // As in the container's form, the configuration and group are not passed on to the block's own calls.
    public func configuredWith<R>(configuration: CKOperation.Configuration? = nil, group: CKOperationGroup? = nil,
                                  body: (CKDatabase) async throws -> R) async rethrows -> R {
        try await body(self)
    }
}

// The record zones asked for by ID, with one result per zone.
@available(macOS 12.0, *)
extension CKDatabase {
    public func fetch(withRecordZoneIDs zoneIDs: [CKRecordZone.ID],
                      completionHandler: @escaping (Result<[CKRecordZone.ID: Result<CKRecordZone, Error>], Error>) -> Void) {
        let operation = CKFetchRecordZonesOperation(recordZoneIDs: zoneIDs)
        operation.fetchRecordZonesCompletionBlock = { zones, error in
            var partial: [AnyHashable: Error] = [:]
            if let error {
                let details = error as NSError
                guard details.domain == CKErrorDomain, details.code == CKError.Code.partialFailure.rawValue else {
                    completionHandler(.failure(error))
                    return
                }
                partial = details.userInfo[CKPartialErrorsByItemIDKey] as? [AnyHashable: Error] ?? [:]
            }
            var results: [CKRecordZone.ID: Result<CKRecordZone, Error>] = [:]
            for id in zoneIDs {
                if let zone = zones?[id] {
                    results[id] = .success(zone)
                } else {
                    results[id] = .failure(partial[id] ?? CKError(.internalError))
                }
            }
            completionHandler(.success(results))
        }
        add(operation)
    }

    public func recordZones(for ids: [CKRecordZone.ID]) async throws
        -> [CKRecordZone.ID: Result<CKRecordZone, Error>] {
        try await withCheckedThrowingContinuation { continuation in
            fetch(withRecordZoneIDs: ids) { continuation.resume(with: $0) }
        }
    }
}

private var queryResultKey: UInt8 = 0
private var recordMatchedKey: UInt8 = 0

// The Result-typed blocks of the query operation, each a view of one of its Objective-C blocks.
extension CKQueryOperation {
    public var queryResultBlock: ((Result<CKQueryOperation.Cursor?, Error>) -> Void)? {
        get { objc_getAssociatedObject(self, &queryResultKey) as? (Result<CKQueryOperation.Cursor?, Error>) -> Void }
        set {
            objc_setAssociatedObject(self, &queryResultKey, newValue, .OBJC_ASSOCIATION_RETAIN)
            queryCompletionBlock = newValue.map { block in
                { cursor, error in block(error.map { .failure($0) } ?? .success(cursor)) }
            }
        }
    }

    public var recordMatchedBlock: ((CKRecord.ID, Result<CKRecord, Error>) -> Void)? {
        get { objc_getAssociatedObject(self, &recordMatchedKey) as? (CKRecord.ID, Result<CKRecord, Error>) -> Void }
        set {
            objc_setAssociatedObject(self, &recordMatchedKey, newValue, .OBJC_ASSOCIATION_RETAIN)
            recordFetchedBlock = newValue.map { block in
                { record in block(record.recordID, .success(record)) }
            }
        }
    }
}

// One result per item. An error of the whole operation is a failure of the call; a partial one is divided over its items.
private func itemResults<Value>(_ ids: [CKRecord.ID], _ error: Error?, _ value: (CKRecord.ID) -> Value?)
    -> Result<[CKRecord.ID: Result<Value, Error>], Error> {
    var partial: [AnyHashable: Error] = [:]
    if let error {
        let details = error as NSError
        guard details.domain == CKErrorDomain, details.code == CKError.Code.partialFailure.rawValue else {
            return .failure(error)
        }
        partial = details.userInfo[CKPartialErrorsByItemIDKey] as? [AnyHashable: Error] ?? [:]
    }
    var results: [CKRecord.ID: Result<Value, Error>] = [:]
    for id in ids {
        if let value = value(id) {
            results[id] = .success(value)
        } else {
            results[id] = .failure(partial[id] ?? CKError(.internalError))
        }
    }
    return .success(results)
}

private func result<Value>(_ value: Value?, _ error: Error?) -> Result<Value, Error> {
    if let value, error == nil {
        return .success(value)
    }
    return .failure(error ?? CocoaError(.featureUnsupported))
}
