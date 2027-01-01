// SPDX-License-Identifier: GPL-3.0-or-later

import AppAnalytics
import Foundation

// The fields are not known: each type keeps the keyed object it was decoded from.
enum Value: Codable, Sendable {
	case null, bool(Bool), integer(Int64), unsigned(UInt64), number(Double), string(String)
	case array([Value]), object([String: Value])

	init(from decoder: Decoder) throws {
		let container = try decoder.singleValueContainer()
		if container.decodeNil() { self = .null }
		else if let value = try? container.decode(Bool.self) { self = .bool(value) }
		else if let value = try? container.decode(Int64.self) { self = .integer(value) }
		else if let value = try? container.decode(UInt64.self) { self = .unsigned(value) }
		else if let value = try? container.decode(Double.self) { self = .number(value) }
		else if let value = try? container.decode(String.self) { self = .string(value) }
		else if let value = try? container.decode([Value].self) { self = .array(value) }
		else { self = .object(try container.decode([String: Value].self)) }
	}

	func encode(to encoder: Encoder) throws {
		var container = encoder.singleValueContainer()
		switch self {
		case .null: try container.encodeNil()
		case .bool(let value): try container.encode(value)
		case .integer(let value): try container.encode(value)
		case .unsigned(let value): try container.encode(value)
		case .number(let value): try container.encode(value)
		case .string(let value): try container.encode(value)
		case .array(let value): try container.encode(value)
		case .object(let value): try container.encode(value)
		}
	}
}

public struct PlacementData: Codable, Sendable {
	private let fields: [String: Value]
	public init(from decoder: Decoder) throws { fields = try [String: Value](from: decoder) }
	public func encode(to encoder: Encoder) throws { try fields.encode(to: encoder) }
}

public struct PlacementClickData: Codable, Sendable {
	private let fields: [String: Value]
	public init(from decoder: Decoder) throws { fields = try [String: Value](from: decoder) }
	public func encode(to encoder: Encoder) throws { try fields.encode(to: encoder) }
}

public struct PlacementImpressionData: Codable, Sendable {
	private let fields: [String: Value]
	public init(from decoder: Decoder) throws { fields = try [String: Value](from: decoder) }
	public func encode(to encoder: Encoder) throws { try fields.encode(to: encoder) }
}

public struct UserSubscriptionContextData: DataEventType, Sendable {
	private let fields: [String: Value]
	public init(from decoder: Decoder) throws { fields = try [String: Value](from: decoder) }
	public func encode(to encoder: Encoder) throws { try fields.encode(to: encoder) }
}
