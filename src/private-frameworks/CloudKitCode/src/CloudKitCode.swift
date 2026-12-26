// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CloudKit
import Foundation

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
