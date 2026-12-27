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

// The Translation framework on a system without translation models: no language pair is supported, so availability
// reports .unsupported and every translation fails with the documented error.

import Foundation

public struct TranslationError: Error, LocalizedError, Sendable {
    private let code: Int
    private init(_ code: Int) { self.code = code }

    public static var nothingToTranslate: TranslationError { TranslationError(1) }
    public static var unableToIdentifyLanguage: TranslationError { TranslationError(2) }
    public static var internalError: TranslationError { TranslationError(3) }
    public static var alreadyCancelled: TranslationError { TranslationError(4) }
    public static var notInstalled: TranslationError { TranslationError(5) }
    public static var unsupportedSourceLanguage: TranslationError { TranslationError(6) }
    public static var unsupportedTargetLanguage: TranslationError { TranslationError(7) }
    public static var unsupportedLanguagePairing: TranslationError { TranslationError(8) }

    public var errorDescription: String? { "Translation is not available." }
    public var failureReason: String? { "This system has no translation models." }

    public static func ~= (match: TranslationError, error: any Error) -> Bool {
        (error as? TranslationError)?.code == match.code
    }
}

public class TranslationSession {
    public struct Strategy: Sendable, Hashable {
        private let fidelity: Int
        private init(_ fidelity: Int) { self.fidelity = fidelity }

        public static var highFidelity: Strategy { Strategy(0) }
        public static var lowLatency: Strategy { Strategy(1) }
    }

    public struct Configuration: Sendable, Equatable {
        public var source: Locale.Language?
        public var target: Locale.Language?
        public var preferredStrategy: Strategy
        public private(set) var version: Int = 0

        public init(source: Locale.Language? = nil, target: Locale.Language? = nil) {
            self.init(source: source, target: target, preferredStrategy: .highFidelity)
        }

        public init(source: Locale.Language? = nil, target: Locale.Language? = nil, preferredStrategy: Strategy) {
            self.source = source
            self.target = target
            self.preferredStrategy = preferredStrategy
        }

        public mutating func invalidate() {
            version += 1
        }
    }

    public struct Response: Sendable {
        public let sourceLanguage: Locale.Language
        public let targetLanguage: Locale.Language
        public let sourceText: String
        public let targetText: String
        public let clientIdentifier: String?

        public init(sourceLanguage: Locale.Language, targetLanguage: Locale.Language, sourceText: String,
                    targetText: String, clientIdentifier: String? = nil) {
            self.sourceLanguage = sourceLanguage
            self.targetLanguage = targetLanguage
            self.sourceText = sourceText
            self.targetText = targetText
            self.clientIdentifier = clientIdentifier
        }
    }

    public let sourceLanguage: Locale.Language?
    public let targetLanguage: Locale.Language?
    public let preferredStrategy: Strategy

    public convenience init(installedSource source: Locale.Language, target: Locale.Language?) {
        self.init(installedSource: source, target: target, preferredStrategy: .highFidelity)
    }

    public init(installedSource source: Locale.Language, target: Locale.Language?, preferredStrategy: Strategy) {
        sourceLanguage = source
        targetLanguage = target
        self.preferredStrategy = preferredStrategy
    }

    public func prepareTranslation() async throws {
        throw TranslationError.unsupportedLanguagePairing
    }

    public func translate(_ string: String) async throws -> Response {
        throw TranslationError.unsupportedLanguagePairing
    }
}

open class LanguageAvailability {
    public enum Status: Sendable, Hashable {
        case installed
        case supported
        case unsupported

        public static func == (lhs: Status, rhs: Status) -> Bool {
            switch (lhs, rhs) {
            case (.installed, .installed), (.supported, .supported), (.unsupported, .unsupported):
                return true
            default:
                return false
            }
        }
    }

    public let preferredStrategy: TranslationSession.Strategy

    public init() {
        preferredStrategy = .highFidelity
    }

    public init(preferredStrategy: TranslationSession.Strategy) {
        self.preferredStrategy = preferredStrategy
    }

    public var supportedLanguages: [Locale.Language] { get async { [] } }

    public func status(from source: Locale.Language, to target: Locale.Language?) async -> Status {
        .unsupported
    }
}
