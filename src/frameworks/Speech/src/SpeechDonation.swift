// This file is part of Darling.
//
// Copyright (C) 2026 Lubos Dolezel
//
// Darling is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Darling is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Darling.  If not, see <http://www.gnu.org/licenses/>.

// Speech donation and audio file input. Apple does not document these types: the names and signatures are the
// ones applications import, and everything else here (the element type, most TaskHint cases, the behaviour) is
// inferred.

import AVFoundation
import Foundation

private func check(_ status: OSStatus) throws {
    if status != noErr {
        throw NSError(domain: NSOSStatusErrorDomain, code: Int(status))
    }
}

// The audio of a file in PCM buffers, in the processing format if one is given and else in deinterleaved float
// at the file's sample rate and channel count. The sequence is its own iterator, so the file is read once.
// ExtAudioFile rather than AVAudioFile and AVAudioConverter, which do nothing in Darling.
public struct AudioBufferSequence: AsyncSequence, AsyncIteratorProtocol {
    public typealias Element = AVAudioPCMBuffer

    private final class Reader {
        let file: ExtAudioFileRef
        var format: AVAudioFormat!

        init(url: URL) throws {
            // ExtAudioFileOpenURL would open the path of any URL as a local file.
            if !url.isFileURL { try check(OSStatus(kAudioFileUnspecifiedError)) }
            var opened: ExtAudioFileRef?
            try check(ExtAudioFileOpenURL(url as CFURL, &opened))
            file = opened!
        }

        deinit { ExtAudioFileDispose(file) }
    }

    private let reader: Reader

    public init(url: URL, processingFormat: AVAudioFormat?) throws {
        reader = try Reader(url: url)

        var stored = AudioStreamBasicDescription()
        var size = UInt32(MemoryLayout<AudioStreamBasicDescription>.size)
        try check(ExtAudioFileGetProperty(reader.file, ExtAudioFilePropertyID(kExtAudioFileProperty_FileDataFormat), &size, &stored))
        guard let format = processingFormat
            ?? AVAudioFormat(standardFormatWithSampleRate: stored.mSampleRate, channels: stored.mChannelsPerFrame)
        else {
            throw CocoaError(.featureUnsupported)
        }
        try check(ExtAudioFileSetProperty(reader.file, ExtAudioFilePropertyID(kExtAudioFileProperty_ClientDataFormat), size,
                                          format.streamDescription))
        reader.format = format
    }

    public func makeAsyncIterator() -> AudioBufferSequence { self }

    public mutating func next() async throws -> AVAudioPCMBuffer? {
        guard let buffer = AVAudioPCMBuffer(pcmFormat: reader.format, frameCapacity: 4096) else {
            throw CocoaError(.featureUnsupported)
        }
        // The read takes the room in each buffer from the list's byte sizes, which follow the frame length.
        buffer.frameLength = buffer.frameCapacity
        var frames = buffer.frameCapacity
        try check(ExtAudioFileRead(reader.file, &frames, buffer.mutableAudioBufferList))
        if frames == 0 { return nil }
        buffer.frameLength = frames
        return buffer
    }
}

public enum TaskHint: Sendable, Hashable {
    case liveTranscription
    case offlineTranscription
    // Inferred from SFSpeechRecognitionTaskHint: applications import only the two above.
    case unspecified
    case dictation
    case search
    case confirmation
}

// Darling has no service that takes donations: donate() keeps and sends nothing and returns no identifier.
public struct SpeechDonation: Sendable {
    // No members are known, so there are no values of these two.
    public struct AudioSource: Sendable, Hashable {}
    public struct SpeechAttribute: Sendable, Hashable {}

    public struct TranscriptionEvaluation: Sendable, Hashable {
        private let isAccurate: Bool

        public static let accurate = TranscriptionEvaluation(isAccurate: true)
        public static let inaccurate = TranscriptionEvaluation(isAccurate: false)
    }

    public init(donorBundleID: String, recordingDate: Date, audioBuffers: [AVAudioPCMBuffer], locale: Locale,
                transcription: String, evaluation: TranscriptionEvaluation?,
                speechAttributes: Set<SpeechAttribute>, taskHint: TaskHint?, audioSource: AudioSource?) {}

    public func donate() async -> UUID? { nil }
}
