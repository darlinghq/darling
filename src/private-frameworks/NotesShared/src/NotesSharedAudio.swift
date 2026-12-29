// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreData
import Foundation

public class Transcription {
    public static let shared = Transcription()

    public func addCallRecordingTranscriptionTaskToQueue(speakers: [String], attachmentIdentifier: NSManagedObjectID) {
        unimplemented("Transcription.addCallRecordingTranscriptionTaskToQueue(speakers:attachmentIdentifier:)")
    }
}

public class SiriSpeechRecognitionManager {
    public static func asrModelNeedsDownload(NGASR: Bool) async throws -> Bool {
        unimplemented("SiriSpeechRecognitionManager.asrModelNeedsDownload(NGASR:)")
        return false
    }

    public static func downloadASRModel(NGASR: Bool, progress: @escaping (Int) -> Void) async throws {
        throw UnimplementedError("SiriSpeechRecognitionManager.downloadASRModel(NGASR:progress:)")
    }
}

public struct AudioTranscriptionContactsUtility {
    public static func speakerNameFromContacts(handle: String) -> String? {
        unimplemented("AudioTranscriptionContactsUtility.speakerNameFromContacts(handle:)")
        return nil
    }
}

public class ICTTTranscriptSegment {
    public init(document: ICTTAudioDocument, identity: UUID) {}
}

extension ICTTAudioRecording {
    public class Fragment {
        public init(document: ICTTAudioDocument, identity: UUID) {}
    }
}

extension ICTTAudioDocument {
    public var root: ICTTAudioRecording? {
        unimplemented("ICTTAudioDocument.root")
        return nil
    }
}

extension ICTTAttachment {
    public convenience init(identifier: String?, universalTypeIdentifier: String?) {
        unimplemented("ICTTAttachment.init(identifier:universalTypeIdentifier:)")
        self.init()
    }
}

extension ICTTMergeableAttributedString {
    public func insertAuthorAttributedString(_ string: NSAttributedString, at index: Int) {
        unimplemented("ICTTMergeableAttributedString.insertAuthorAttributedString(_:at:)")
    }

    public func authorAttributedString(for range: NSRange, object: ICCloudSyncingObject) -> NSAttributedString {
        unimplemented("ICTTMergeableAttributedString.authorAttributedString(for:object:)")
        return NSAttributedString()
    }
}
