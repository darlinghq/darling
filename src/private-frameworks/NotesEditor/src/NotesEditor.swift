// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import CloudKit
import NotesShared

private let logLock = NSLock()
private var logged = Set<String>()

private func notImplemented(_ name: String) {
    logLock.lock()
    defer { logLock.unlock() }
    if logged.insert(name).inserted {
        NSLog("NotesEditor: %@ is not implemented", name)
    }
}

public final class SidebarController {
    public func set(sidebarHidden: Bool, animated: Bool) {
        notImplemented("SidebarController.set(sidebarHidden:animated:)")
    }
}

public struct CollaboratorStatus {
    public let participantID: UUID

    public init(participantID: UUID, participant: CKShare.Participant, color: NSColor,
                selection: RealtimeCollaborationSelectionDocument.Selection) {
        self.participantID = participantID
    }
}

public final class CollaboratorStatusView {
    public static func fetchAvatarImage(for participant: CKShare.Participant?, size: CGSize) async -> CGImage? {
        notImplemented("CollaboratorStatusView.fetchAvatarImage(for:size:)")
        return nil
    }
}

public final class AuthorHighlightsUpdater {
    public let authorHighlightsController: ICAuthorHighlightsController
    public var collaboratorStatuses: [CollaboratorStatus] = []

    init(authorHighlightsController: ICAuthorHighlightsController) {
        self.authorHighlightsController = authorHighlightsController
    }

    public var didScheduleUpdate: Bool { false }

    public var showsCollaboratorStatuses: Bool { false }

    public func flashHighlights(for filter: ICTTTextEditFilter) {
        notImplemented("AuthorHighlightsUpdater.flashHighlights(for:)")
    }

    public func scheduleUpdate(animated: Bool) {
        notImplemented("AuthorHighlightsUpdater.scheduleUpdate(animated:)")
    }

    public func update(animated: Bool) {
        notImplemented("AuthorHighlightsUpdater.update(animated:)")
    }
}

extension ICMacTextView {
    public var selection: ICTTMergeableString.Selection? {
        notImplemented("ICMacTextView.selection")
        return nil
    }
}

extension ICMacBaseTextView {
    public func expandAvatar(for participantID: UUID, animated: Bool) {
        notImplemented("ICMacBaseTextView.expandAvatar(for:animated:)")
    }

    public func location(for attachment: ICAttachment) -> ICTTMergeableString.Location? {
        notImplemented("ICMacBaseTextView.location(for:)")
        return nil
    }
}

extension ICTableAttachmentViewController {
    public var collaborationSelection: RealtimeCollaborationSelectionDocument.TableSelection? {
        notImplemented("ICTableAttachmentViewController.collaborationSelection")
        return nil
    }
}
