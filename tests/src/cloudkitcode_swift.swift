// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The Swift API that CloudKitCode adds to the record modification operations of CloudKit.
// Prints PASS when everything holds; the exit code is the number of failed checks.

import CloudKit
import CloudKitCode
import Foundation

@main
struct CloudKitCodeTest {
    static func main() {
        var failures: Int32 = 0
        func check(_ condition: Bool, _ line: Int = #line) {
            if !condition {
                print("FAIL line \(line)")
                failures += 1
            }
        }

        let record = CKRecord(recordType: "Note", recordID: CKRecord.ID(recordName: "saved"))
        let gone = CKRecord.ID(recordName: "deleted")

        let serialize = CKSerializeRecordModificationsOperation(recordsToSave: [record], recordIDsToDelete: [gone])
        check(serialize.recordsToSave?.count == 1 && serialize.recordIDsToDelete?.first == gone)
        serialize.serializeResultBlock = { _ in }
        check(serialize.serializeCompletionBlock != nil)
        serialize.serializeResultBlock = nil
        check(serialize.serializeCompletionBlock == nil)
        var data: Data?
        serialize.serializeResultBlock = { result in
            if case .success(let value) = result { data = value }
        }
        serialize.start()
        serialize.waitUntilFinished()
        check(data != nil)

        let deserialize = CKDeserializeRecordModificationsOperation(serializedModifications: data)
        deserialize.deserializeResultBlock = { _ in }
        check(deserialize.deserializeCompletionBlock != nil)
        deserialize.deserializeResultBlock = nil
        check(deserialize.deserializeCompletionBlock == nil)
        var succeeded = false
        deserialize.deserializeResultBlock = { result in
            if case .success(let value) = result {
                succeeded = value.recordsToSave.first?.recordID == record.recordID && value.recordIDsToDelete.first == gone
            }
        }
        deserialize.start()
        deserialize.waitUntilFinished()
        check(succeeded)

        let damaged = CKDeserializeRecordModificationsOperation(serializedModifications: Data([1, 2, 3]))
        var code: Int?
        damaged.deserializeResultBlock = { result in
            if case .failure(let error) = result { code = (error as NSError).code }
        }
        damaged.start()
        damaged.waitUntilFinished()
        check(code == CKError.Code.invalidArguments.rawValue)

        if failures == 0 {
            print("PASS")
        }
        exit(failures)
    }
}
