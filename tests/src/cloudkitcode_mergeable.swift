// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Regression test for CloudKit CKMergeableDelta / CKMergeableRecordValue and
// CloudKitCode CKMergeable / CKMergeableRecordValue.addDeltasToSave(from:).
// Prints PASS when everything holds; the exit code is the number of failed checks.

import CloudKit
import CloudKitCode
import Darwin
import Foundation

private enum MergeTestError: Error, Equatable {
    case produceFailed
    case mergeFailed
}

private final class RecordingMergeable: CKMergeable {
    var pending: [CKMergeableDelta]
    var merged: [CKMergeableDelta] = []
    var shouldThrowOnProduce = false
    var shouldThrowOnMerge = false
    var onMergeHook: (() -> Void)?

    init(pending: [CKMergeableDelta] = []) {
        self.pending = pending
    }

    func mergeableDeltas() throws -> [CKMergeableDelta] {
        if shouldThrowOnProduce {
            throw MergeTestError.produceFailed
        }
        return pending
    }

    func merge(deltas: [CKMergeableDelta]) throws {
        onMergeHook?()
        if shouldThrowOnMerge {
            throw MergeTestError.mergeFailed
        }
        merged.append(contentsOf: deltas)
    }
}

/// Helper archive that encodes arbitrary wrong-typed values under keyed archive keys
/// to exercise `CKMergeableDelta` and `CKMergeableRecordValue` secure-coding validation.
@objc(CKMergeableTestCorruptPayloadBox)
private final class CorruptPayloadBox: NSObject, NSSecureCoding {
    static var supportsSecureCoding: Bool { true }
    let key: String
    let value: Any

    init(key: String, value: Any) {
        self.key = key
        self.value = value
    }

    required init?(coder: NSCoder) { nil }

    func encode(with coder: NSCoder) {
        coder.encode(value, forKey: key)
    }
}

private func archiveCorrupt(as className: String, key: String, value: Any) throws -> Data {
    let archiver = NSKeyedArchiver(requiringSecureCoding: false)
    archiver.setClassName(className, for: CorruptPayloadBox.self)
    archiver.encode(CorruptPayloadBox(key: key, value: value), forKey: NSKeyedArchiveRootObjectKey)
    archiver.finishEncoding()
    return archiver.encodedData
}

@main
struct CloudKitCodeMergeableTest {
    static func main() {
        var failures: Int32 = 0
        var passed: Int32 = 0
        func check(_ condition: Bool, _ label: String, _ line: Int = #line) {
            if !condition {
                print("FAIL line \(line): \(label)")
                failures += 1
            } else {
                passed += 1
            }
        }

        // 1. CKMergeableDelta equality, copy, and NSSecureCoding round-trip
        let d1 = CKMergeableDelta(data: Data([0x01, 0x02, 0x03]))
        let d1Copy = d1.copy() as? CKMergeableDelta
        check(d1Copy != nil && d1Copy == d1 && d1Copy?.hash == d1.hash, "delta copy equality")
        let fileURL = URL(fileURLWithPath: "/tmp/delta.bin")
        let d2 = CKMergeableDelta(fileURL: fileURL)
        check(d2.fileURL == fileURL && d2 != d1, "delta fileURL init")

        do {
            let archived = try NSKeyedArchiver.archivedData(withRootObject: d1, requiringSecureCoding: true)
            let decoded = try NSKeyedUnarchiver.unarchivedObject(ofClass: CKMergeableDelta.self, from: archived)
            check(decoded == d1, "delta secure coding round-trip")
        } catch {
            check(false, "delta secure coding threw: \(error)")
        }

        // 2. CKMergeableRecordValue getter deep-copy isolation
        let recordValue = CKMergeableRecordValue()
        recordValue.addDelta(toSave: d1)
        recordValue.addUnmergedDelta(d2)
        check(recordValue.deltasToSave == [d1], "deltasToSave stores copy")
        check(recordValue.unmergedDeltas == [d2], "unmergedDeltas stores copy")
        recordValue.deltasToSave.first?.data = Data([0xFF])
        check(recordValue.deltasToSave.first?.data == Data([0x01, 0x02, 0x03]), "deltasToSave returns deep copies")

        // 3. CKRecord storage, Swift CKRecordValueProtocol typed subscript, sequence iteration, arrays, and copy isolation
        let record = CKRecord(recordType: "Canvas", recordID: CKRecord.ID(recordName: "board-1"))
        record["crdt"] = recordValue
        let typedStored: CKMergeableRecordValue? = record["crdt"]
        check(typedStored == recordValue && typedStored !== recordValue, "CKRecord typed subscript returns copied CKMergeableRecordValue")

        let arrItem = CKMergeableRecordValue()
        arrItem.addDelta(toSave: d1)
        record["crdts"] = [arrItem]
        arrItem.addDelta(toSave: d2)
        let storedArr: [CKMergeableRecordValue]? = record["crdts"]
        check(storedArr?.count == 1 && storedArr?.first?.deltasToSave == [d1], "CKRecord array deep-copies CKMergeableRecordValue elements")

        var iteratedKeys: [String] = []
        var sawSingle = false
        for (key, value) in record {
            iteratedKeys.append(key)
            if key == "crdt", let mv = value as? CKMergeableRecordValue {
                sawSingle = (mv == recordValue)
            }
        }
        check(sawSingle && iteratedKeys.contains("crdt") && iteratedKeys.contains("crdts"), "CKRecord Sequence iteration bridges CKMergeableRecordValue")

        if let recordCopy = record.copy() as? CKRecord {
            let copiedVal: CKMergeableRecordValue? = recordCopy["crdt"]
            copiedVal?.addDelta(toSave: d2)
            let origVal: CKMergeableRecordValue? = record["crdt"]
            check(origVal?.deltasToSave == [d1], "CKRecord.copy isolates single CKMergeableRecordValue")

            let copiedArr: [CKMergeableRecordValue]? = recordCopy["crdts"]
            copiedArr?.first?.addDelta(toSave: d2)
            let origArr: [CKMergeableRecordValue]? = record["crdts"]
            check(origArr?.first?.deltasToSave == [d1], "CKRecord.copy isolates array CKMergeableRecordValue elements")
        } else {
            check(false, "CKRecord.copy returned nil")
        }

        do {
            let archivedRecord = try NSKeyedArchiver.archivedData(withRootObject: record, requiringSecureCoding: true)
            let decodedRecord = try NSKeyedUnarchiver.unarchivedObject(ofClass: CKRecord.self, from: archivedRecord)
            let decodedVal: CKMergeableRecordValue? = decodedRecord?["crdt"]
            let decodedArr: [CKMergeableRecordValue]? = decodedRecord?["crdts"]
            check(decodedVal == recordValue && decodedArr?.count == 1, "CKRecord with CKMergeableRecordValue secure coding round-trip")
        } catch {
            check(false, "CKRecord secure coding threw: \(error)")
        }

        // 4. Corrupt secure-coding rejection
        do {
            let badData = try archiveCorrupt(as: "CKMergeableDelta", key: "data", value: "not-data" as NSString)
            let decoded = try? NSKeyedUnarchiver.unarchivedObject(ofClass: CKMergeableDelta.self, from: badData)
            check(decoded == nil, "CKMergeableDelta rejects non-NSData payload")

            let badURL = try archiveCorrupt(as: "CKMergeableDelta", key: "fileURL", value: NSNumber(value: 42))
            let decodedURL = try? NSKeyedUnarchiver.unarchivedObject(ofClass: CKMergeableDelta.self, from: badURL)
            check(decodedURL == nil, "CKMergeableDelta rejects non-NSURL payload")

            let badArray = try archiveCorrupt(as: "CKMergeableRecordValue", key: "deltasToSave", value: "not-array" as NSString)
            let decodedBadArray = try? NSKeyedUnarchiver.unarchivedObject(ofClass: CKMergeableRecordValue.self, from: badArray)
            check(decodedBadArray == nil, "CKMergeableRecordValue rejects non-NSArray deltasToSave")

            let badElem = try archiveCorrupt(as: "CKMergeableRecordValue", key: "unmergedDeltas", value: ["not-a-delta" as NSString] as NSArray)
            let decodedBadElem = try? NSKeyedUnarchiver.unarchivedObject(ofClass: CKMergeableRecordValue.self, from: badElem)
            check(decodedBadElem == nil, "CKMergeableRecordValue rejects array with non-CKMergeableDelta element")
        } catch {
            check(false, "corrupt archive construction threw: \(error)")
        }

        // 5. CKMergeableRecordValue.addDeltasToSave(from:)
        let producer = RecordingMergeable(pending: [d1, d2])
        let targetVal = CKMergeableRecordValue()
        do {
            try targetVal.addDeltasToSave(from: producer)
            check(targetVal.deltasToSave == [d1, d2], "addDeltasToSave collects pending deltas")
        } catch {
            check(false, "addDeltasToSave threw unexpectedly: \(error)")
        }

        producer.shouldThrowOnProduce = true
        do {
            try targetVal.addDeltasToSave(from: producer)
            check(false, "addDeltasToSave should propagate error")
        } catch let err as MergeTestError {
            check(err == .produceFailed && targetVal.deltasToSave.count == 2, "addDeltasToSave propagates error without mutation")
        } catch {
            check(false, "addDeltasToSave threw wrong error: \(error)")
        }

        // 6. CKMergeable.merge(_ recordValue:) including empty no-op, duplicate concurrent deltas, and error rollback
        let consumer = RecordingMergeable()
        let emptyVal = CKMergeableRecordValue()
        do {
            try consumer.merge(emptyVal)
            check(consumer.merged.isEmpty, "merge on empty recordValue is no-op")
        } catch {
            check(false, "merge on empty threw: \(error)")
        }

        let incoming = CKMergeableRecordValue()
        incoming.addUnmergedDelta(d1)
        incoming.addUnmergedDelta(d1)
        consumer.onMergeHook = {
            incoming.addUnmergedDelta(d1)
        }
        do {
            try consumer.merge(incoming)
            check(consumer.merged == [d1, d1], "merge delivers duplicate snapshot unmerged deltas")
            check(incoming.unmergedDeltas == [d1], "merge removes only snapshot duplicates, preserving third concurrent arrival")
        } catch {
            check(false, "merge threw unexpectedly: \(error)")
        }

        consumer.onMergeHook = nil
        consumer.shouldThrowOnMerge = true
        do {
            try consumer.merge(incoming)
            check(false, "merge should propagate error")
        } catch let err as MergeTestError {
            check(err == .mergeFailed && incoming.unmergedDeltas == [d1], "failed merge leaves unmergedDeltas intact")
        } catch {
            check(false, "merge threw wrong error: \(error)")
        }

        // 7. Verify exported ABI symbols via dlsym
        let handle = dlopen("/System/Library/PrivateFrameworks/CloudKitCode.framework/CloudKitCode", RTLD_NOW)
        check(handle != nil, "dlopen CloudKitCode")
        if let handle {
            let requiredSymbols = [
                "$s12CloudKitCode11CKMergeablePAAE5mergeyySo0D11RecordValueCKF",
                "$sSo22CKMergeableRecordValueC12CloudKitCodeE15addDeltasToSave4fromyAC0A0_p_tKF",
                "$s12CloudKitCode11CKMergeableMp",
                "$s12CloudKitCode11CKMergeableTL",
            ]
            for sym in requiredSymbols {
                check(dlsym(handle, sym) != nil, "dlsym \(sym)")
            }
            dlclose(handle)
        }

        check(passed >= 24 && failures == 0, "sanity check count")
        if failures == 0 {
            print("PASS \(passed) checks")
        }
        exit(failures)
    }
}
