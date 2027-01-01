// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Dispatch
import Foundation
import os

@frozen public struct LoggingConfiguration {}

public protocol LogProducer {
    var loggingConfiguration: LoggingConfiguration { get }
}

public enum AnsiStylings {
    case cyan
    case reset
}

extension DefaultStringInterpolation {
    public mutating func appendInterpolation(ansi styling: AnsiStylings) {
        switch styling {
        case .cyan: appendLiteral("\u{1B}[36m")
        case .reset: appendLiteral("\u{1B}[0m")
        }
    }
}

private func logger(_ category: String) -> Logger {
    Logger(subsystem: "com.apple.Notes", category: category)
}

extension Logger {
    public static var activityStream: Logger { logger("activityStream") }
    public static var analytics: Logger { logger("analytics") }
    public static var application: Logger { logger("application") }
    public static var archiving: Logger { logger("archiving") }
    public static var audioTranscription: Logger { logger("audioTranscription") }
    public static var collaboration: Logger { logger("collaboration") }
    public static var fastSyncPresence: Logger { logger("fastSyncPresence") }
    public static var hashtag: Logger { logger("hashtag") }
    public static var launchTask: Logger { logger("launchTask") }
    public static var link: Logger { logger("link") }
    public static var realtimeCollaboration: Logger { logger("realtimeCollaboration") }
    public static var ui: Logger { logger("ui") }
    public static var verboseRealtimeCollaboration: Logger? { nil }
}

public protocol ArgumentDecodable: Decodable {
    init?(fromArgument argument: String)
    static var defaultArgument: Self { get }
    static func typeSummary(forName name: String) -> String
}

extension ArgumentDecodable where Self: CaseIterable & RawRepresentable, RawValue: ArgumentDecodable {
    public init?(fromArgument argument: String) {
        guard let raw = RawValue(fromArgument: argument) else { return nil }
        self.init(rawValue: raw)
    }

    public static var defaultArgument: Self { allCases.first! }

    public static func typeSummary(forName name: String) -> String {
        "\(name): one of " + allCases.map { "\($0.rawValue)" }.joined(separator: ", ")
    }
}

extension String: ArgumentDecodable {
    public init?(fromArgument argument: String) {
        self = argument
    }

    public static var defaultArgument: String { "" }

    public static func typeSummary(forName name: String) -> String {
        "\(name): text"
    }
}
