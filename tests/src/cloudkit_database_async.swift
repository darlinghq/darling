// The async calls of CKDatabase for several records. The test answers for the server: it replaces addOperation: and calls
// the blocks of the operation itself, so it needs no account.
// Build on macOS: swiftc -parse-as-library cloudkit_database_async.swift
// It cannot pass on macOS, where the calls do not go through addOperation:.

import CloudKit
import Foundation
import ObjectiveC

nonisolated(unsafe) var answer: (CKDatabaseOperation) -> Void = { _ in }
nonisolated(unsafe) var failures = 0

func check(_ ok: Bool, _ what: String) {
    print(ok ? "ok" : "FAILED", what)
    if !ok { failures += 1 }
}

func ids(_ names: String...) -> [CKRecord.ID] { names.map { CKRecord.ID(recordName: $0) } }
func record(_ id: CKRecord.ID) -> CKRecord { CKRecord(recordType: "T", recordID: id) }
func error(_ code: CKError.Code, _ info: [String: Any] = [:]) -> NSError {
    NSError(domain: CKErrorDomain, code: code.rawValue, userInfo: info)
}
func code<T>(_ result: Result<T, Error>?) -> Int? {
    if case .failure(let error)? = result { return (error as NSError).code }
    return nil
}
func succeeded<T>(_ result: Result<T, Error>?) -> Bool {
    if case .success? = result { return true }
    return false
}
func thrown(_ body: () async throws -> Void) async -> Int? {
    do { try await body() } catch { return (error as NSError).code }
    return nil
}

func finish(_ fetch: CKFetchRecordsOperation, _ records: [CKRecord.ID: CKRecord]?, _ error: NSError?) {
    fetch.fetchRecordsCompletionBlock?(records, error)
}

func finish(_ query: CKQueryOperation, _ records: [CKRecord], _ error: NSError?) {
    for record in records { query.recordFetchedBlock?(record) }
    query.queryCompletionBlock?(nil, error)
}

func finish(_ modify: CKModifyRecordsOperation, _ saved: [CKRecord]?, _ deleted: [CKRecord.ID]?, _ error: NSError?) {
    modify.modifyRecordsCompletionBlock?(saved, deleted, error)
}

@main struct Main {
    static func main() async throws {
        setvbuf(stdout, nil, _IOLBF, 0)
        let method = class_getInstanceMethod(CKDatabase.self, NSSelectorFromString("addOperation:"))!
        let replacement: @convention(block) (AnyObject, CKDatabaseOperation) -> Void = { _, operation in answer(operation) }
        method_setImplementation(method, imp_implementationWithBlock(replacement))
        let database = class_createInstance(CKDatabase.self, 0) as! CKDatabase
        let all = ids("a", "b", "c")
        let partial = error(.partialFailure, [CKPartialErrorsByItemIDKey: [all[1]: error(.unknownItem)]])

        answer = { operation in
            let fetch = operation as! CKFetchRecordsOperation
            check(fetch.recordIDs == all, "fetch: the IDs are passed on")
            finish(fetch, [all[0]: record(all[0])], partial)
        }
        let fetched = try await database.records(for: all)
        check(succeeded(fetched[all[0]]), "fetch: a found record")
        check(code(fetched[all[1]]) == CKError.Code.unknownItem.rawValue, "fetch: a record with its own error")
        check(code(fetched[all[2]]) == CKError.Code.internalError.rawValue, "fetch: a record without an answer fails")

        answer = { finish($0 as! CKFetchRecordsOperation, nil, error(.notAuthenticated)) }
        check(await thrown { _ = try await database.records(for: all) } == CKError.Code.notAuthenticated.rawValue,
              "fetch: an error of the whole operation is thrown")

        let query = CKQuery(recordType: "T", predicate: NSPredicate(value: true))
        let zone = CKRecordZone.ID(zoneName: "z", ownerName: CKCurrentUserDefaultName)
        answer = { operation in
            let sent = operation as! CKQueryOperation
            check(sent.query === query || sent.query?.recordType == "T", "query: the query is passed on")
            check(sent.zoneID == zone && sent.resultsLimit == 2, "query: zone and limit are passed on")
            finish(sent, [record(all[1]), record(all[0])], nil)
        }
        let found = try await database.records(matching: query, inZoneWith: zone, resultsLimit: 2)
        check(found.matchResults.map(\.0) == [all[1], all[0]], "query: records in the order they arrive")
        check(found.queryCursor == nil, "query: no cursor at the end")
        answer = { finish($0 as! CKQueryOperation, [], error(.networkFailure)) }
        check(await thrown { _ = try await database.records(matching: query) } == CKError.Code.networkFailure.rawValue,
              "query: an error is thrown")

        answer = { operation in
            let modify = operation as! CKModifyRecordsOperation
            check(modify.recordsToSave?.map(\.recordID) == [all[0], all[1]] && modify.recordIDsToDelete == [all[2]],
                  "modify: both lists are passed on")
            check(modify.savePolicy == .allKeys && !modify.isAtomic, "modify: policy and atomicity are passed on")
            finish(modify, [record(all[0])], [all[2]], partial)
        }
        let modified = try await database.modifyRecords(saving: [record(all[0]), record(all[1])], deleting: [all[2]],
                                                        savePolicy: .allKeys, atomically: false)
        check(succeeded(modified.saveResults[all[0]]), "modify: a saved record")
        check(code(modified.saveResults[all[1]]) == CKError.Code.unknownItem.rawValue, "modify: a record that failed")
        check(succeeded(modified.deleteResults[all[2]]) && modified.deleteResults.count == 1, "modify: a deleted record")
        answer = { operation in
            let modify = operation as! CKModifyRecordsOperation
            check(modify.savePolicy == .ifServerRecordUnchanged && modify.isAtomic, "modify: defaults")
            finish(modify, nil, nil, error(.notAuthenticated))
        }
        check(await thrown { _ = try await database.modifyRecords(saving: [], deleting: all) }
              == CKError.Code.notAuthenticated.rawValue, "modify: an error of the whole operation is thrown")

        let value = try await database.configuredWith { inner in inner === database ? 7 : 0 }
        check(value == 7, "configuredWith: the block gets the database and its value is returned")
        print(failures == 0 ? "PASS" : "FAIL: \(failures)")
        exit(failures == 0 ? 0 : 1)
    }
}
