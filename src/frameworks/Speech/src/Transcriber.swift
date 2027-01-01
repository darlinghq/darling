// Copyright (C) 2026 Darling developers
//
// Transcriber and the types around it, which Voice Memos and Journal use instead of the public SpeechTranscriber. They
// are not in the public SDK: the names come from the imports of those applications, and the behaviour is that of the
// rest of this framework, which ships no speech models. Types no application looks into are empty.

import AVFoundation
import CoreMedia
import Foundation

public struct ClientInfo: Sendable {
    public let identifier: String

    public init(identifier: String) {
        self.identifier = identifier
    }
}

public struct AnalysisOptions: Sendable {}

public final class AnalysisContext: Sendable {
    public init() {}
}

public enum EARResultType: Sendable, Hashable {
    case partial
    case final
    case finalAndTerminal
}

public enum TranscriptionResultAttributeOption: Sendable, Hashable {
    case audioTimeRange
}

public struct TranscriptionSegment: Sendable {
    public let text: AttributedString
}

public final class Transcriber: SpeechModule, Sendable {
    public struct ModelOptions: Sendable {}

    public enum TranscriptionOption: Sendable, Hashable {
        case contextualizedTranscription
        case emoji
        case etiquetteReplacements
        case punctuation
    }

    public enum ReportingOption: Sendable, Hashable {
        case multisegmentResults
        case volatileResults
    }

    public struct MultisegmentResult: SpeechModuleResult, Sendable {
        public let range: CMTimeRange
        public let resultsFinalizationTime: CMTime
        public let segments: [TranscriptionSegment]
        public let transcriptions: [AttributedString]
        public let earResultType: EARResultType
    }

    public let locale: Locale

    public init(locale: Locale, taskHint: TaskHint?, modelOptions: ModelOptions?,
                transcriptionOptions: Set<TranscriptionOption>, reportingOptions: Set<ReportingOption>,
                attributeOptions: Set<TranscriptionResultAttributeOption>) {
        self.locale = locale
    }

    public var availableCompatibleAudioFormats: [AVAudioFormat] { get async { [] } }
    public var results: some Sendable & AsyncSequence<MultisegmentResult, any Error> { multisegmentResults }
    public var multisegmentResults: some Sendable & AsyncSequence<MultisegmentResult, any Error> {
        noResults(MultisegmentResult.self)
    }
}

extension SpeechAnalyzer {
    // Darling has no speech models: the input is not read and the handler is never called.
    public init<InputSequence>(client: ClientInfo, inputSequence: InputSequence, audioFormat: AVAudioFormat,
                               modules: [any SpeechModule], options: AnalysisOptions?, restrictedLogging: Bool,
                               analysisContext: AnalysisContext,
                               volatileRangeChangedHandler: __owned ((CMTimeRange, Bool, Bool) -> Void)?)
        where InputSequence: Sendable & AsyncSequence, InputSequence.Element == AnalyzerInput {
        self.init(modules: modules)
    }

    public static func bestAudioFormat(compatibleWith modules: [any SpeechModule]) async throws -> AVAudioFormat {
        throw modelsUnavailable()
    }

    public static func bestAudioFormat(compatibleWith modules: [any SpeechModule],
                                       considering format: AVAudioFormat?) async throws -> AVAudioFormat {
        throw modelsUnavailable()
    }
}
