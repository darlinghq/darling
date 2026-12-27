import Foundation
import Observation

// On-device Apple Intelligence models have no Linux backend, so every model instance
// reports .unavailable(.deviceNotEligible), as macOS does on hardware that cannot run the model.
public final class SystemLanguageModel: Observable, Sendable {
    public struct UseCase: Equatable, Sendable {
        private let kind: UInt8

        private init(kind: UInt8) {
            self.kind = kind
        }

        public static let general = UseCase(kind: 0)
        public static let contentTagging = UseCase(kind: 1)
    }

    public struct Guardrails: Sendable {
        private let kind: UInt8

        private init(kind: UInt8) {
            self.kind = kind
        }

        public static let `default` = Guardrails(kind: 0)
        public static let permissiveContentTransformations = Guardrails(kind: 1)
    }

    @frozen public enum Availability: Equatable, Sendable {
        public enum UnavailableReason: Equatable, Hashable, Sendable {
            case deviceNotEligible
            case appleIntelligenceNotEnabled
            case modelNotReady
        }

        case available
        case unavailable(UnavailableReason)
    }

    public static let `default` = SystemLanguageModel()

    public init(useCase: UseCase = .general, guardrails: Guardrails = .default) {}

    public var availability: Availability {
        .unavailable(.deviceNotEligible)
    }

    public var isAvailable: Bool {
        false
    }

    // The set of languages the model supports is a property of the model, not of the hardware:
    // macOS reports it on machines where the model is unavailable.
    public var supportedLanguages: Set<Locale.Language> {
        Set(Self.supportedLanguageIdentifiers.map { Locale.Language(identifier: $0) })
    }

    private static let supportedLanguageIdentifiers = [
        "da-DK", "de-DE", "en-AU", "en-GB", "en-US", "es-419", "es-ES", "es-US",
        "fr-CA", "fr-FR", "it-IT", "ja-JP", "ko-KR", "nb-NO", "nl-NL", "pt-BR",
        "pt-PT", "sv-SE", "tr-TR", "vi-VN", "zh-CN", "zh-HK", "zh-TW",
    ]
}

// Sessions can be made for the unavailable model; asking it to respond fails as documented when the model's assets
// are not available.

public protocol InstructionsRepresentable {
    var instructionsRepresentation: Instructions { get }
}

public struct Instructions: InstructionsRepresentable, Sendable {
    private let segments: [String]

    fileprivate init(segments: [String]) {
        self.segments = segments
    }

    public init(@InstructionsBuilder _ content: () throws -> Instructions) rethrows {
        self = try content()
    }

    public init<each Content: InstructionsRepresentable>(_ content: repeat each Content) {
        var segments: [String] = []
        repeat segments.append(contentsOf: (each content).instructionsRepresentation.segments)
        self.segments = segments
    }

    public var instructionsRepresentation: Instructions { self }
}

extension String: InstructionsRepresentable {
    public var instructionsRepresentation: Instructions { Instructions(segments: [self]) }
}

@resultBuilder
public struct InstructionsBuilder {
    public static func buildExpression<I: InstructionsRepresentable>(_ expression: I) -> Instructions {
        expression.instructionsRepresentation
    }

    public static func buildBlock(_ components: Instructions...) -> Instructions {
        Instructions(segments: components.flatMap { $0.instructionsRepresentation.segmentList })
    }

    public static func buildArray(_ components: [Instructions]) -> Instructions {
        Instructions(segments: components.flatMap { $0.segmentList })
    }

    public static func buildOptional(_ component: Instructions?) -> Instructions {
        component ?? Instructions(segments: [])
    }

    public static func buildEither(first: Instructions) -> Instructions { first }
    public static func buildEither(second: Instructions) -> Instructions { second }
    public static func buildLimitedAvailability(_ component: Instructions) -> Instructions { component }
}

extension Instructions {
    fileprivate var segmentList: [String] { segments }
}

public struct Prompt: Sendable {
    private let text: String

    public init(_ text: String) {
        self.text = text
    }
}

public protocol Tool: Sendable {
    var name: String { get }
    var description: String { get }
}

public struct GenerationOptions: Sendable, Equatable {
    public struct SamplingMode: Sendable, Equatable {
        private let topCount: Int?

        public static var greedy: SamplingMode { SamplingMode(topCount: 1) }
    }

    public var samplingMode: SamplingMode?
    public var temperature: Double?
    public var maximumResponseTokens: Int?

    public var sampling: SamplingMode? {
        get { samplingMode }
        set { samplingMode = newValue }
    }

    public init(samplingMode: SamplingMode? = nil, temperature: Double? = nil, maximumResponseTokens: Int? = nil) {
        self.samplingMode = samplingMode
        self.temperature = temperature
        self.maximumResponseTokens = maximumResponseTokens
    }

    @_disfavoredOverload
    public init(sampling: SamplingMode?, temperature: Double? = nil, maximumResponseTokens: Int? = nil) {
        self.init(samplingMode: sampling, temperature: temperature, maximumResponseTokens: maximumResponseTokens)
    }
}

public final class LanguageModelSession: @unchecked Sendable {
    public struct Response<Content> {
        public let content: Content
    }

    public enum GenerationError: Error, LocalizedError {
        public struct Context: Sendable {
            public let debugDescription: String

            public init(debugDescription: String) {
                self.debugDescription = debugDescription
            }
        }

        case assetsUnavailable(Context)

        public var errorDescription: String? { "The language model is not available." }
    }

    public init(model: SystemLanguageModel = .default, tools: [any Tool] = [], instructions: Instructions? = nil) {}

    public func prewarm(promptPrefix: Prompt? = nil) {}

    public func respond(to prompt: String, options: GenerationOptions = GenerationOptions()) async throws
        -> Response<String> {
        throw GenerationError.assetsUnavailable(
            GenerationError.Context(debugDescription: "Apple Intelligence is not supported on this system."))
    }
}
