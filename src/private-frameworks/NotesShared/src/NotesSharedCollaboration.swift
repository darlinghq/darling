// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CloudKit
import CoreData
import Foundation
import GroupActivities

public enum CallerOrigin {
    case local
    case remote

    public var defaultStringForParticipant: String {
        switch self {
        case .local: return "You"
        case .remote: return "Someone"
        }
    }
}

// SharePlay is not there, so no activity can be made.
public struct EditNoteActivity: CustomStringConvertible {
    public let noteID: String
    public let accountID: String
    public let noteTitle: String?
    public let replicaID: UUID

    public var id: String { noteID }
    public var description: String { "EditNoteActivity(\(noteID))" }

    public init?(note: ICNote) {
        unimplemented("EditNoteActivity.init(note:)")
        return nil
    }

    public func validate() throws {
        throw UnimplementedError("EditNoteActivity.validate()")
    }

    public func withNote<Result: Sendable>(in context: NSManagedObjectContext,
                                           _ body: @escaping @Sendable (ICNote) throws -> Result) async throws -> Result {
        throw UnimplementedError("EditNoteActivity.withNote(in:_:)")
    }

    public static func == (lhs: EditNoteActivity, rhs: EditNoteActivity) -> Bool {
        lhs.noteID == rhs.noteID && lhs.accountID == rhs.accountID && lhs.replicaID == rhs.replicaID
    }
}

extension ICTTMergeableString {
    public struct Location {}
    public struct Selection {}
}

public class RealtimeCollaborationSelectionDocument {
    public enum TableSelection {}

    public enum Selection {
        case text(ICTTMergeableString.Selection)
        case table(ICTTMergeableString.Location, TableSelection)
    }

    public struct ParticipantSelection {
        public let participantID: UUID
        public let selection: Selection
    }

    public let localParticipantID: UUID
    public final private(set) var selections: [ParticipantSelection] = []

    public init(identity: UUID, localParticipantID: UUID) {
        self.localParticipantID = localParticipantID
    }

    // The serialised form is not known, so there is no data to send.
    public final func mergeLocalSelection(_ selection: Selection?) -> Data? {
        selections.removeAll { $0.participantID == localParticipantID }
        if let selection {
            selections.append(ParticipantSelection(participantID: localParticipantID, selection: selection))
        }
        unimplemented("RealtimeCollaborationSelectionDocument serialisation")
        return nil
    }

    public final func removeSelection(forParticipantID participantID: UUID) -> Data? {
        selections.removeAll { $0.participantID == participantID }
        unimplemented("RealtimeCollaborationSelectionDocument serialisation")
        return nil
    }

    public final func merge(with data: Data) -> ICCRMergeResult {
        unimplemented("RealtimeCollaborationSelectionDocument.merge(with:)")
        return .unknown
    }
}

extension EditNoteActivity: GroupActivity {
    public var metadata: GroupActivityMetadata {
        var metadata = GroupActivityMetadata()
        metadata.title = noteTitle
        return metadata
    }
}

extension GroupSessionProvider where Self == CKShareGroupSessionProvider<EditNoteActivity> {
    public static func sharedGroupSessionProvider(for activity: EditNoteActivity, share: CKShare,
                                                  container: CKContainer) throws -> Self {
        throw UnimplementedError("GroupSessionProvider.sharedGroupSessionProvider(for:share:container:)")
    }
}

extension GroupSessionProvider where Self == PersonalGroupSessionProvider<EditNoteActivity> {
    // Neither optional nor throwing, and Darling's provider has no public initializer.
    public static func personalGroupSessionProvider(for activity: EditNoteActivity) -> Self {
        fatalError("NotesShared: GroupSessionProvider.personalGroupSessionProvider(for:) is not implemented")
    }
}
