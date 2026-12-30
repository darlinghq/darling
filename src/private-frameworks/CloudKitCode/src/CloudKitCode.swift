// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CloudKit
import Foundation

// MARK: - CKMergeable

/// A value that can produce and absorb CloudKit mergeable deltas.
// Protocol name and extension signatures are read from imported symbols; protocol
// requirements and delta exchange behavior are GUESS.
public protocol CKMergeable {
    /// Returns pending deltas to persist into a `CKMergeableRecordValue`.
    func mergeableDeltas() throws -> [CKMergeableDelta]

    /// Merges incoming deltas from a `CKMergeableRecordValue`.
    func merge(deltas: [CKMergeableDelta]) throws
}

extension CKMergeable {
    /// Merges any unmerged deltas stored in `recordValue` into `self` and
    /// removes the merged deltas from `recordValue.unmergedDeltas` on success.
    public func merge(_ recordValue: CKMergeableRecordValue) throws {
        let deltas = recordValue.unmergedDeltas
        guard !deltas.isEmpty else {
            return
        }
        try merge(deltas: deltas)
        recordValue.removeUnmergedDeltas(deltas)
    }
}

extension CKMergeableRecordValue: @retroactive CKRecordValueProtocol {}

extension CKMergeableRecordValue {
    /// Collects deltas from `mergeable` and queues them on `self` to save.
    public func addDeltasToSave(from mergeable: any CKMergeable) throws {
        let deltas = try mergeable.mergeableDeltas()
        for delta in deltas {
            addDelta(toSave: delta)
        }
    }
}

// MARK: - Record modification serialization

extension CKSerializeRecordModificationsOperation {
    public convenience init(recordsToSave: [CKRecord]?, recordIDsToDelete: [CKRecord.ID]?) {
        self.init(__recordsToSave: recordsToSave, recordIDsToDelete: recordIDsToDelete)
    }

    public var serializeResultBlock: ((Result<Data, Error>) -> ())? {
        @available(*, unavailable)
        get { fatalError() }
        set {
            serializeCompletionBlock = newValue.map { block in
                { data, error in
                    if let data, error == nil {
                        block(.success(data))
                    } else {
                        block(.failure(error ?? CocoaError(.featureUnsupported)))
                    }
                }
            }
        }
    }
}

extension CKDeserializeRecordModificationsOperation {
    public var deserializeResultBlock: ((Result<(recordsToSave: [CKRecord], recordIDsToDelete: [CKRecord.ID]), Error>) -> ())? {
        @available(*, unavailable)
        get { fatalError() }
        set {
            deserializeCompletionBlock = newValue.map { block in
                { records, recordIDs, error in
                    if let records, let recordIDs, error == nil {
                        block(.success((records, recordIDs)))
                    } else {
                        block(.failure(error ?? CocoaError(.featureUnsupported)))
                    }
                }
            }
        }
    }
}
