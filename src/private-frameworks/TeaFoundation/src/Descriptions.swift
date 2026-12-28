// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Identifiers, descriptions and JSON values. GUESS throughout: the names are those that applications import.

import Foundation

public protocol Identifiable {
	var identifier: String { get }
}

public protocol ShortDescriptionType {
	func describe(withIndentation indentation: Int) -> String
}

public protocol ShortDescribable: CustomStringConvertible {
	var shortDescription: ShortDescriptionType { get }
}

extension ShortDescribable {
	public var description: String {
		shortDescription.describe(withIndentation: 0)
	}
}

// The descriptions that are being made on a thread, one inside the other.
private let depthKey = "TeaFoundation.ShortDescription.depth"

/// The name of the type, or the given one, and a line for each value in the order of the keys.
public struct ShortDescription<A>: ShortDescriptionType {
	private let name: String
	private let values: [String: Any]

	public init(name: String?, _ values: [String: Any]) {
		self.name = name ?? String(describing: A.self)
		self.values = values
	}

	public func describe(withIndentation indentation: Int) -> String {
		// Objects that reach each other, directly or through a collection, would go on for ever.
		// Darling's Foundation declares the dictionary optional, that of macOS does not.
		let found: NSMutableDictionary? = Thread.current.threadDictionary
		let thread = found!
		let depth = thread[depthKey] as? Int ?? 0
		if depth >= 4 {
			return name
		}
		thread[depthKey] = depth + 1
		defer { thread[depthKey] = depth }
		var lines = [name]
		let inner = indentation + 2
		for (key, value) in values.sorted(by: { $0.key < $1.key }) {
			let text = (value as? ShortDescribable).map { $0.shortDescription.describe(withIndentation: inner) }
				?? String(describing: value)
			lines.append(String(repeating: " ", count: inner) + "\(key): \(text)")
		}
		return lines.joined(separator: "\n")
	}
}

/// A JSON value. A number is text. Decoding makes that text from the number that was read, so it can differ from the
/// input and have fewer digits. Encoding takes JSON number syntax only.
/// It also writes long numbers with fewer digits, and -0 as 0.
public enum JSON: Codable {
	case `true`
	case `false`
	case number(String)
	case string(String)
	case object([String: JSON])
	// Not among the imported names; JSON cannot do without them.
	case array([JSON])
	case null

	public init(from decoder: Decoder) throws {
		let container = try decoder.singleValueContainer()
		if container.decodeNil() {
			self = .null
		} else if let value = try? container.decode(Bool.self) {
			self = value ? .true : .false
		} else if let value = try? container.decode(Int64.self) {
			self = .number(String(value))
		} else if let value = try? container.decode(UInt64.self) {
			self = .number(String(value))
		} else if let value = try? container.decode(Double.self) {
			self = .number(String(value))
		} else if let value = try? container.decode(String.self) {
			self = .string(value)
		} else if let value = try? container.decode([JSON].self) {
			self = .array(value)
		} else {
			self = .object(try container.decode([String: JSON].self))
		}
	}

	public func encode(to encoder: Encoder) throws {
		var container = encoder.singleValueContainer()
		switch self {
		case .true:
			try container.encode(true)
		case .false:
			try container.encode(false)
		case .number(let text):
			// The initializers below also take hexadecimal, a plus sign and leading zeros.
			let syntax = #"^-?(0|[1-9][0-9]*)(\.[0-9]+)?([eE][+-]?[0-9]+)?$"#
			let isNumber = text.range(of: syntax, options: .regularExpression) == text.startIndex..<text.endIndex
			if isNumber, let value = Int64(text) {
				try container.encode(value)
			} else if isNumber, let value = UInt64(text) {
				try container.encode(value)
			} else if isNumber, let value = Double(text), value.isFinite {
				try container.encode(value)
			} else {
				throw EncodingError.invalidValue(text, EncodingError.Context(codingPath: encoder.codingPath,
					debugDescription: "The text of the value is not a JSON number."))
			}
		case .string(let value):
			try container.encode(value)
		case .object(let value):
			try container.encode(value)
		case .array(let value):
			try container.encode(value)
		case .null:
			try container.encodeNil()
		}
	}
}

// Only the type is among the imported names: it has no initializer and no method.
public final class JSONDeserializer<A> {}
