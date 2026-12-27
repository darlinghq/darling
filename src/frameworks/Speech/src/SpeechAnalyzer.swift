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

// The SpeechAnalyzer API of macOS 26. Darling ships no speech models, so no module supports any locale or audio
// format, asset requests fail, and analyses finish without results.

import AVFoundation
import CoreMedia
import Foundation

private func modelsUnavailable() -> Error {
    CocoaError(.featureUnsupported)
}

public protocol SpeechModule: AnyObject, Sendable {
    associatedtype Result: SpeechModuleResult, Sendable where Result == Results.Element
    associatedtype Results: Sendable, AsyncSequence where Results.Failure == any Error
    var results: Results { get }
    var availableCompatibleAudioFormats: [AVAudioFormat] { get async }
}

public protocol SpeechModuleResult {
    var range: CMTimeRange { get }
    var resultsFinalizationTime: CMTime { get }
}

extension SpeechModuleResult {
    public var isFinal: Bool {
        CMTimeCompare(CMTimeRangeGetEnd(range), resultsFinalizationTime) <= 0
    }
}

public protocol LocaleDependentSpeechModule: SpeechModule {
    static var supportedLocales: [Locale] { get async }
    static func supportedLocale(equivalentTo locale: Locale) async -> Locale?
    var selectedLocales: [Locale] { get }
}

// A result sequence with no results: there is nothing that could produce one.
private func noResults<Element: Sendable>(_: Element.Type) -> AsyncThrowingStream<Element, Error> {
    AsyncThrowingStream { $0.finish() }
}

public final class SpeechTranscriber: LocaleDependentSpeechModule, Sendable {
    public enum TranscriptionOption: Sendable, Hashable, CaseIterable {
        case etiquetteReplacements
    }

    public enum ReportingOption: Sendable, Hashable, CaseIterable {
        case volatileResults
        case alternativeTranscriptions
        case fastResults
    }

    public enum ResultAttributeOption: Sendable, Hashable, CaseIterable {
        case audioTimeRange
        case transcriptionConfidence
    }

    public struct Preset: Sendable, Hashable {
        public var transcriptionOptions: Set<TranscriptionOption>
        public var reportingOptions: Set<ReportingOption>
        public var attributeOptions: Set<ResultAttributeOption>

        public init(transcriptionOptions: Set<TranscriptionOption>, reportingOptions: Set<ReportingOption>,
                    attributeOptions: Set<ResultAttributeOption>) {
            self.transcriptionOptions = transcriptionOptions
            self.reportingOptions = reportingOptions
            self.attributeOptions = attributeOptions
        }

        public static let transcription = Preset(transcriptionOptions: [], reportingOptions: [], attributeOptions: [])
        public static let transcriptionWithAlternatives =
            Preset(transcriptionOptions: [], reportingOptions: [.alternativeTranscriptions], attributeOptions: [])
        public static let timeIndexedTranscriptionWithAlternatives =
            Preset(transcriptionOptions: [], reportingOptions: [.alternativeTranscriptions],
                   attributeOptions: [.audioTimeRange])
        public static let progressiveTranscription =
            Preset(transcriptionOptions: [], reportingOptions: [.volatileResults, .fastResults], attributeOptions: [])
        public static let timeIndexedProgressiveTranscription =
            Preset(transcriptionOptions: [], reportingOptions: [.volatileResults, .fastResults],
                   attributeOptions: [.audioTimeRange])
    }

    public struct Result: SpeechModuleResult, Sendable {
        public let range: CMTimeRange
        public let resultsFinalizationTime: CMTime
        public let alternatives: [AttributedString]
        public var text: AttributedString { alternatives.first ?? AttributedString() }
    }

    public static var isAvailable: Bool { false }
    public static var supportedLocales: [Locale] { get async { [] } }
    public static var installedLocales: [Locale] { get async { [] } }
    public static func supportedLocale(equivalentTo locale: Locale) async -> Locale? { nil }

    private let locale: Locale

    public init(locale: Locale, transcriptionOptions: Set<TranscriptionOption>,
                reportingOptions: Set<ReportingOption>, attributeOptions: Set<ResultAttributeOption>) {
        self.locale = locale
    }

    public convenience init(locale: Locale, preset: Preset) {
        self.init(locale: locale, transcriptionOptions: preset.transcriptionOptions,
                  reportingOptions: preset.reportingOptions, attributeOptions: preset.attributeOptions)
    }

    public var selectedLocales: [Locale] { [locale] }
    public var availableCompatibleAudioFormats: [AVAudioFormat] { get async { [] } }
    public var results: some Sendable & AsyncSequence<Result, any Error> { noResults(Result.self) }
}

public final class DictationTranscriber: LocaleDependentSpeechModule, Sendable {
    public struct ContentHint: Sendable, Hashable {
        private let name: String
        private init(_ name: String) { self.name = name }

        public static let shortForm = ContentHint("shortForm")
        public static let farField = ContentHint("farField")
        public static let atypicalSpeech = ContentHint("atypicalSpeech")
    }

    public enum TranscriptionOption: Sendable, Hashable, CaseIterable {
        case punctuation
        case emoji
        case etiquetteReplacements
    }

    public enum ReportingOption: Sendable, Hashable, CaseIterable {
        case volatileResults
        case alternativeTranscriptions
        case frequentFinalization
    }

    public enum ResultAttributeOption: Sendable, Hashable, CaseIterable {
        case audioTimeRange
        case transcriptionConfidence
    }

    public struct Preset: Sendable, Hashable {
        public var contentHints: Set<ContentHint>
        public var transcriptionOptions: Set<TranscriptionOption>
        public var reportingOptions: Set<ReportingOption>
        public var attributeOptions: Set<ResultAttributeOption>

        public init(contentHints: Set<ContentHint>, transcriptionOptions: Set<TranscriptionOption>,
                    reportingOptions: Set<ReportingOption>, attributeOptions: Set<ResultAttributeOption>) {
            self.contentHints = contentHints
            self.transcriptionOptions = transcriptionOptions
            self.reportingOptions = reportingOptions
            self.attributeOptions = attributeOptions
        }

        public static let phrase =
            Preset(contentHints: [], transcriptionOptions: [], reportingOptions: [], attributeOptions: [])
        public static let shortDictation =
            Preset(contentHints: [.shortForm], transcriptionOptions: [.punctuation], reportingOptions: [],
                   attributeOptions: [])
        public static let progressiveShortDictation =
            Preset(contentHints: [.shortForm], transcriptionOptions: [.punctuation],
                   reportingOptions: [.volatileResults], attributeOptions: [])
        public static let longDictation =
            Preset(contentHints: [], transcriptionOptions: [.punctuation], reportingOptions: [], attributeOptions: [])
        public static let progressiveLongDictation =
            Preset(contentHints: [], transcriptionOptions: [.punctuation], reportingOptions: [.volatileResults],
                   attributeOptions: [])
        public static let timeIndexedLongDictation =
            Preset(contentHints: [], transcriptionOptions: [.punctuation], reportingOptions: [],
                   attributeOptions: [.audioTimeRange])
    }

    public struct Result: SpeechModuleResult, Sendable {
        public let range: CMTimeRange
        public let resultsFinalizationTime: CMTime
        public let alternatives: [AttributedString]
        public var text: AttributedString { alternatives.first ?? AttributedString() }
    }

    public static var supportedLocales: [Locale] { get async { [] } }
    public static var installedLocales: [Locale] { get async { [] } }
    public static func supportedLocale(equivalentTo locale: Locale) async -> Locale? { nil }

    private let locale: Locale

    public init(locale: Locale, contentHints: Set<ContentHint>, transcriptionOptions: Set<TranscriptionOption>,
                reportingOptions: Set<ReportingOption>, attributeOptions: Set<ResultAttributeOption>) {
        self.locale = locale
    }

    public convenience init(locale: Locale, preset: Preset) {
        self.init(locale: locale, contentHints: preset.contentHints,
                  transcriptionOptions: preset.transcriptionOptions, reportingOptions: preset.reportingOptions,
                  attributeOptions: preset.attributeOptions)
    }

    public var selectedLocales: [Locale] { [locale] }
    public var availableCompatibleAudioFormats: [AVAudioFormat] { get async { [] } }
    public var results: some Sendable & AsyncSequence<Result, any Error> { noResults(Result.self) }
}

public struct AnalyzerInput: @unchecked Sendable {
    public let buffer: AVAudioPCMBuffer
    public let bufferStartTime: CMTime?

    public init(buffer: AVAudioPCMBuffer) {
        self.init(buffer: buffer, bufferStartTime: nil)
    }

    public init(buffer: AVAudioPCMBuffer, bufferStartTime: CMTime?) {
        self.buffer = buffer
        self.bufferStartTime = bufferStartTime
    }

    public var bufferFormat: AVAudioFormat { buffer.format }
}

public final actor SpeechAnalyzer {
    public struct Options: Sendable {
        public enum ModelRetention: Sendable, Hashable {
            case whileInUse
            case lingering
            case processLifetime
        }

        public let priority: TaskPriority
        public let modelRetention: ModelRetention
        public let ignoresResourceLimits: Bool

        public init(priority: TaskPriority, modelRetention: ModelRetention) {
            self.init(priority: priority, modelRetention: modelRetention, ignoresResourceLimits: false)
        }

        public init(priority: TaskPriority, modelRetention: ModelRetention, ignoresResourceLimits: Bool) {
            self.priority = priority
            self.modelRetention = modelRetention
            self.ignoresResourceLimits = ignoresResourceLimits
        }
    }

    public private(set) var modules: [any SpeechModule]

    public init(modules: [any SpeechModule], options: Options? = nil) {
        self.modules = modules
    }

    public func setModules(_ newModules: [any SpeechModule]) async throws {
        modules = newModules
    }

    public static func bestAvailableAudioFormat(compatibleWith modules: [any SpeechModule]) async -> AVAudioFormat? {
        nil
    }

    public func analyzeSequence<InputSequence>(_ inputSequence: InputSequence) async throws -> CMTime?
        where InputSequence: Sendable & AsyncSequence, InputSequence.Element == AnalyzerInput {
        throw modelsUnavailable()
    }

    public func analyzeSequence(from audioFile: AVAudioFile) async throws -> CMTime? {
        throw modelsUnavailable()
    }

    public func start<InputSequence>(inputSequence: InputSequence) async throws
        where InputSequence: Sendable & AsyncSequence, InputSequence.Element == AnalyzerInput {
        throw modelsUnavailable()
    }

    // With no input ever accepted, finishing only has to end the session.
    public func finalizeAndFinishThroughEndOfInput() async throws {}
    public func finalizeAndFinish(through: CMTime) async throws {}
    public func cancelAndFinishNow() async {}
}

public final class AssetInventory: Sendable {
    public enum Status: Sendable, Hashable, Comparable {
        case unsupported
        case supported
        case downloading
        case installed
    }

    public static var maximumReservedLocales: Int { 0 }
    public static var reservedLocales: [Locale] { get async { [] } }

    public static func status(forModules modules: [any SpeechModule]) async -> Status { .unsupported }

    public static func assetInstallationRequest(supporting modules: [any SpeechModule]) async throws
        -> AssetInstallationRequest? {
        throw modelsUnavailable()
    }

    @discardableResult
    public static func reserve(locale: Locale) async throws -> Bool {
        throw modelsUnavailable()
    }

    @discardableResult
    public static func release(reservedLocale: Locale) async -> Bool { false }
}

// AssetInventory never hands one out here.
@objc public final class AssetInstallationRequest: NSObject, @unchecked Sendable {
    public let progress = Progress()

    public func downloadAndInstall() async throws {
        throw modelsUnavailable()
    }
}

extension AttributeScopes {
    public struct SpeechAttributes: AttributeScope {
        public struct TimeRangeAttribute: AttributedStringKey {
            public typealias Value = CMTimeRange
            public static let name = "Speech.audioTimeRange"
        }

        public let audioTimeRange: TimeRangeAttribute
    }
}

extension AttributeDynamicLookup {
    public subscript<T: AttributedStringKey>(dynamicMember keyPath: KeyPath<AttributeScopes.SpeechAttributes, T>) -> T {
        self[T.self]
    }
}
