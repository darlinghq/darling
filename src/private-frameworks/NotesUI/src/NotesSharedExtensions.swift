// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CloudKit
import Foundation
import NotesShared
import SwiftUI

extension CloudRecordSnapshot where Record == CKShare {
    public var isOwnedByCurrentUser: Bool {
        notImplemented("CloudRecordSnapshot.isOwnedByCurrentUser")
        return false
    }

    public init?(record: CKShare.Type, from notification: Notification) {
        notImplemented("CloudRecordSnapshot.init(record:from:)")
        return nil
    }
}

extension ICTTTextStorage {
    public enum Selection {
        public var range: NSRange {
            switch self {}
        }
    }

    public func canResolve(_ selection: RealtimeCollaborationSelectionDocument.Selection) -> Bool {
        false
    }

    public func resolvedSelections(_ selection: RealtimeCollaborationSelectionDocument.Selection) -> [Selection] {
        notImplemented("ICTTTextStorage.resolvedSelections(_:)")
        return []
    }
}

extension ICActivityStreamDigest {
    public convenience init(object: ICCloudSyncingObject) throws {
        throw unsupported("ICActivityStreamDigest.init(object:)")
    }
}

extension ICActivityStreamDigest.Summary {
    public var formattedText: Text? {
        notImplemented("ICActivityStreamDigest.Summary.formattedText")
        return nil
    }
}
