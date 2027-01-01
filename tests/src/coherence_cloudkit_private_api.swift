// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CloudKit
import CloudKitCode
import Coherence
import Darwin
import Foundation
import _Coherence_CloudKit_Private

@main
struct CoherenceCloudKitPrivateAPITest {
	static var passed = 0
	static var failed = 0

	static func check(_ cond: Bool, _ msg: String) {
		if cond {
			passed += 1
		} else {
			failed += 1
			fputs("FAIL: \(msg)\n", stderr)
		}
	}

	static func main() {
		let ctxA = CRContext.newTransientContext()
		let ctxB = CRContext.newTransientContext()

		// 1. Nil CRDT produces no deltas and merges cleanly from incoming delta
		let emptyMergeable = CRCKMergeable<CRSet<String>>(crdt: nil, context: ctxB)
		check(emptyMergeable.crdt == nil, "CRCKMergeable(crdt: nil) starts nil")
		do {
			let emptyDeltas = try emptyMergeable.mergeableDeltas()
			check(emptyDeltas.isEmpty, "nil CRDT emits no deltas")
		} catch {
			check(false, "empty mergeableDeltas threw: \(error)")
		}

		// 2. End-to-end delta export via CKMergeableRecordValue.addDeltasToSave(from:)
		var setA = CRSet<String>()
		setA.insert("alpha")
		setA.insert("beta")
		let mergeableA = CRCKMergeable<CRSet<String>>(crdt: setA, context: ctxA)
		check(mergeableA.crdt?.contains("alpha") == true && mergeableA.crdt?.contains("beta") == true, "CRCKMergeable exposes initial CRDT")

		let recordValue = CKMergeableRecordValue()
		do {
			try recordValue.addDeltasToSave(from: mergeableA)
			check(recordValue.deltasToSave.count == 1, "addDeltasToSave queues 1 delta from CRCKMergeable")

			// Repeated export remains retry-safe (returns current state delta).
			let retryDeltas = try mergeableA.mergeableDeltas()
			check(retryDeltas.count == 1, "mergeableDeltas remains retry-safe on repeated call")

			// Bootstrap emptyMergeable from recordValue's exported delta via CKMergeable.merge(_ recordValue).
			let incomingRecord = CKMergeableRecordValue()
			for d in recordValue.deltasToSave {
				incomingRecord.addUnmergedDelta(d)
			}
			try emptyMergeable.merge(incomingRecord)
			check(incomingRecord.unmergedDeltas.isEmpty, "merge(_ recordValue) clears unmergedDeltas")
			check(emptyMergeable.crdt?.contains("alpha") == true && emptyMergeable.crdt?.contains("beta") == true, "Bootstrapped CRCKMergeable contains merged CRSet elements")
		} catch {
			check(false, "CRCKMergeable export/bootstrap failed: \(error)")
		}

		// 3. Merging remote delta into a CRCKMergeable preserves local elements
		var setLocal = CRSet<String>()
		setLocal.insert("local-only")
		let mergeableLocal = CRCKMergeable<CRSet<String>>(crdt: setLocal, context: ctxB)
		do {
			try mergeableLocal.merge(deltas: recordValue.deltasToSave)
			check(mergeableLocal.crdt?.contains("local-only") == true, "merge preserves local elements")
			check(mergeableLocal.crdt?.contains("alpha") == true, "merge incorporates remote elements")
			let exportedMerged = try mergeableLocal.mergeableDeltas()
			check(exportedMerged.count == 1, "merged CRCKMergeable exports combined state")
		} catch {
			check(false, "CRCKMergeable local+remote merge failed: \(error)")
		}

		// 4. File-URL delta, empty Data() + fileURL fallback, non-file URL rejection, and atomic corrupt error
		do {
			let tmpURL = URL(fileURLWithPath: NSTemporaryDirectory()).appendingPathComponent("cckp-\(UUID().uuidString).bin")
			defer { try? FileManager.default.removeItem(at: tmpURL) }
			if let payload = recordValue.deltasToSave.first?.data {
				try payload.write(to: tmpURL)
				let emptyInlineWithFile = CKMergeableDelta(data: Data())
				emptyInlineWithFile.fileURL = tmpURL
				let fileReceiver = CRCKMergeable<CRSet<String>>(crdt: nil, context: ctxB)
				try fileReceiver.merge(deltas: [CKMergeableDelta(), emptyInlineWithFile])
				check(fileReceiver.crdt?.contains("beta") == true, "empty Data() falls back to fileURL and skips empty deltas")
			} else {
				check(false, "expected payload data in saved delta")
			}

			// Non-file URL must be rejected without network I/O.
			var threwScheme = false
			do {
				let remoteDelta = CKMergeableDelta(fileURL: URL(string: "https://example.com/delta.bin")!)
				try mergeableLocal.merge(deltas: [remoteDelta])
			} catch {
				threwScheme = true
			}
			check(threwScheme, "non-file fileURL is rejected")

			// Corrupt delta throws atomically without mutating existing CRDT.
			let beforeSnapshot = mergeableLocal.crdt
			var threwCorrupt = false
			do {
				try mergeableLocal.merge(deltas: [CKMergeableDelta(data: Data([0xFF, 0xFF]))])
			} catch {
				threwCorrupt = true
			}
			check(threwCorrupt, "corrupt delta throws")
			check(mergeableLocal.crdt == beforeSnapshot, "failed merge leaves existing CRDT untouched")
		} catch {
			check(false, "fileURL/corrupt test unexpected error: \(error)")
		}

		// 5. Works with another CRDT type (CRRegister<Int>)
		let reg = CRRegister<Int>(42)
		let regMergeable = CRCKMergeable<CRRegister<Int>>(crdt: reg, context: ctxA)
		check(regMergeable.crdt == reg, "CRCKMergeable works with CRRegister<Int>")

		if failed == 0 {
			print("PASS \(passed) checks")
		} else {
			print("FAIL \(failed) of \(passed + failed) checks")
		}
		exit(failed == 0 ? 0 : 1)
	}
}
