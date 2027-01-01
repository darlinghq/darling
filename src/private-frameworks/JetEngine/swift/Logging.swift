// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

/// The text of one log line. A value given as sensitive never enters it.
public struct LogMessage: ExpressibleByStringLiteral, ExpressibleByStringInterpolation, CustomStringConvertible {
	public let description: String

	public init(stringLiteral value: String) {
		description = value
	}

	public init(stringInterpolation: StringInterpolation) {
		description = stringInterpolation.text
	}

	public struct StringInterpolation: StringInterpolationProtocol {
		var text = ""

		public init(literalCapacity: Int, interpolationCount: Int) {
			text.reserveCapacity(literalCapacity)
		}

		public mutating func appendLiteral(_ literal: String) {
			text += literal
		}

		public mutating func appendInterpolation(safe value: Any?) {
			text += LogMessage.safe(value).description
		}

		public mutating func appendInterpolation(sensitive value: Any?) {
			text += LogMessage.sensitive(value).description
		}
	}

	public static func safe(_ value: Any?) -> LogMessage {
		LogMessage(stringLiteral: value.map { String(describing: $0) } ?? "nil")
	}

	public static func sensitive(_ value: Any?) -> LogMessage {
		"<private>"
	}

	// The hash is seeded anew in every process: equal values match within one run only.
	public static func traceableSensitive(_ value: Any?) -> LogMessage {
		let hash = value.map { String(describing: $0).hashValue } ?? 0
		return LogMessage(stringLiteral: "<private \(String(UInt(bitPattern: hash), radix: 16))>")
	}

	public static func identity(_ object: AnyObject) -> LogMessage {
		LogMessage(stringLiteral: "<\(type(of: object)) \(Unmanaged.passUnretained(object).toOpaque())>")
	}
}

// The app's imports name no requirement of this protocol; write(_:level:) is our own.
public protocol Logger {
	func write(_ message: LogMessage, level: String)
}

extension Logger {
	public func debug(_ messages: LogMessage...) {
		messages.forEach { write($0, level: "debug") }
	}

	public func info(_ messages: LogMessage...) {
		messages.forEach { write($0, level: "info") }
	}

	public func warning(_ messages: LogMessage...) {
		messages.forEach { write($0, level: "warning") }
	}

	public func error(_ messages: LogMessage...) {
		messages.forEach { write($0, level: "error") }
	}
}

public struct OSLogger: Logger {
	public struct Subsystem: RawRepresentable {
		public let rawValue: String

		public init(rawValue: String) {
			self.rawValue = rawValue
		}
	}

	private let prefix: String

	public init(subsystem: Subsystem, category: String) {
		prefix = "\(subsystem.rawValue):\(category)"
	}

	public func write(_ message: LogMessage, level: String) {
		NSLog("%@", "[\(prefix)] \(level): \(message)")
	}
}

public struct CompoundLogger: Logger {
	private let loggers: [Logger]

	public init(loggers: [Logger]) {
		self.loggers = loggers
	}

	public func write(_ message: LogMessage, level: String) {
		loggers.forEach { $0.write(message, level: level) }
	}
}

/// Keeps nothing: no name that the App Store imports replays what was logged.
public final class ReplayLogger: Logger {
	public init() {}

	public func write(_ message: LogMessage, level: String) {}
}

// Only the type of its configuration is imported.
public final class MetricsLogger {
	public struct Configuration {}
}
