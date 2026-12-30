// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Bridges Coherence CRDT values to CloudKitCode.CKMergeable delta exchange.
// Struct, initializer, property, and conformance names come from dynamic imports;
// delta encoding and merge behavior are GUESS.

import CloudKit
import CloudKitCode
import Coherence
import Foundation

public struct CRCKMergeable<Value: CRDT>: CKMergeable {
	private final class Storage {
		let lock = NSLock()
		var crdt: Value?
		let context: CRContext

		init(crdt: Value?, context: CRContext) {
			self.crdt = crdt
			self.context = context
		}
	}

	private let storage: Storage

	public init(crdt: Value?, context: CRContext) {
		self.storage = Storage(crdt: crdt, context: context)
	}

	public var crdt: Value? {
		storage.lock.lock()
		defer { storage.lock.unlock() }
		return storage.crdt
	}

	public func mergeableDeltas() throws -> [CKMergeableDelta] {
		storage.lock.lock()
		defer { storage.lock.unlock() }
		guard let current = storage.crdt else {
			return []
		}
		let payload = try current.serializedData(storage.context, version: .version4)
		return [CKMergeableDelta(data: payload)]
	}

	public func merge(deltas: [CKMergeableDelta]) throws {
		guard !deltas.isEmpty else { return }
		var decoded: [Value] = []
		decoded.reserveCapacity(deltas.count)
		for delta in deltas {
			let data: Data?
			if let inlineData = delta.data, !inlineData.isEmpty {
				data = inlineData
			} else if let url = delta.fileURL {
				guard url.isFileURL else {
					throw CocoaError(.fileReadUnsupportedScheme)
				}
				data = try Data(contentsOf: url)
			} else {
				data = nil
			}
			guard let payload = data, !payload.isEmpty else {
				continue
			}
			decoded.append(try Value(serializedData: payload))
		}
		guard !decoded.isEmpty else { return }

		storage.lock.lock()
		defer { storage.lock.unlock() }
		var current = storage.crdt
		for incoming in decoded {
			if var existing = current {
				_ = existing.merge(incoming) as MergeResult
				current = existing
			} else {
				current = incoming
			}
		}
		storage.crdt = current
	}
}
