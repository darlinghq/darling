// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Protobuf parameter models and OSLog extension for BookDataStore.
// GUESS throughout for wire field numbers; struct/property names match dynamic imports.

@preconcurrency import Foundation
import InternalSwiftProtobuf
import os

extension OSLog {
	// GUESS: dedicated reading activity log handle.
	public static let readingActivity = OSLog(
		subsystem: "com.apple.BookDataStore",
		category: "ReadingActivity"
	)
}

public enum MarkedAsFinishedMechanism: InternalSwiftProtobuf.Enum, Equatable, Hashable, Sendable {
	public typealias RawValue = Int

	case unknown
	case manually
	case automatically
	case UNRECOGNIZED(Int)

	public init() {
		self = .unknown
	}

	public init?(rawValue: Int) {
		switch rawValue {
		case 0: self = .unknown
		case 1: self = .manually
		case 2: self = .automatically
		default: self = .UNRECOGNIZED(rawValue)
		}
	}

	public var rawValue: Int {
		switch self {
		case .unknown: return 0
		case .manually: return 1
		case .automatically: return 2
		case .UNRECOGNIZED(let i): return i
		}
	}
}

public struct PBPropertyNoParams: InternalSwiftProtobuf.Message, Equatable, Hashable, Sendable {
	public static let protoMessageName: String = "PBPropertyNoParams"
	public var unknownFields = UnknownStorage()

	public init() {}

	public mutating func decodeMessage<D: InternalSwiftProtobuf.Decoder>(decoder: inout D) throws {
		while let _ = try decoder.nextFieldNumber() {}
	}

	public func traverse<V: InternalSwiftProtobuf.Visitor>(visitor: inout V) throws {
		try unknownFields.traverse(visitor: &visitor)
	}

	public func isEqualTo(message: any InternalSwiftProtobuf.Message) -> Bool {
		guard let other = message as? Self else { return false }
		return self == other
	}
}

public struct PBPropertyBookReadParams: InternalSwiftProtobuf.Message, Equatable, Hashable, Sendable {
	public static let protoMessageName: String = "PBPropertyBookReadParams"
	public var isSample: Bool = false
	public var progress: Float = 0.0
	public var unknownFields = UnknownStorage()

	public init() {}

	public mutating func decodeMessage<D: InternalSwiftProtobuf.Decoder>(decoder: inout D) throws {
		while let fieldNumber = try decoder.nextFieldNumber() {
			switch fieldNumber {
			case 1: try decoder.decodeSingularBoolField(value: &isSample)
			case 2: try decoder.decodeSingularFloatField(value: &progress)
			default: break
			}
		}
	}

	public func traverse<V: InternalSwiftProtobuf.Visitor>(visitor: inout V) throws {
		if isSample != false {
			try visitor.visitSingularBoolField(value: isSample, fieldNumber: 1)
		}
		if progress.bitPattern != 0 {
			try visitor.visitSingularFloatField(value: progress, fieldNumber: 2)
		}
		try unknownFields.traverse(visitor: &visitor)
	}

	public func isEqualTo(message: any InternalSwiftProtobuf.Message) -> Bool {
		guard let other = message as? Self else { return false }
		return self == other
	}
}

public struct PBPropertyBookImpressionParam: InternalSwiftProtobuf.Message, Equatable, Hashable, Sendable {
	public static let protoMessageName: String = "PBPropertyBookImpressionParam"
	public var wasRecommendedByBooksPersonalization: Bool = false
	public var unknownFields = UnknownStorage()

	public init() {}

	public mutating func decodeMessage<D: InternalSwiftProtobuf.Decoder>(decoder: inout D) throws {
		while let fieldNumber = try decoder.nextFieldNumber() {
			switch fieldNumber {
			case 1: try decoder.decodeSingularBoolField(value: &wasRecommendedByBooksPersonalization)
			default: break
			}
		}
	}

	public func traverse<V: InternalSwiftProtobuf.Visitor>(visitor: inout V) throws {
		if wasRecommendedByBooksPersonalization != false {
			try visitor.visitSingularBoolField(value: wasRecommendedByBooksPersonalization, fieldNumber: 1)
		}
		try unknownFields.traverse(visitor: &visitor)
	}

	public func isEqualTo(message: any InternalSwiftProtobuf.Message) -> Bool {
		guard let other = message as? Self else { return false }
		return self == other
	}
}

public struct PBPropertySingleFloatParam: InternalSwiftProtobuf.Message, Equatable, Hashable, Sendable {
	public static let protoMessageName: String = "PBPropertySingleFloatParam"
	public var value: Float = 0.0
	public var unknownFields = UnknownStorage()

	public init() {}

	public mutating func decodeMessage<D: InternalSwiftProtobuf.Decoder>(decoder: inout D) throws {
		while let fieldNumber = try decoder.nextFieldNumber() {
			switch fieldNumber {
			case 1: try decoder.decodeSingularFloatField(value: &value)
			default: break
			}
		}
	}

	public func traverse<V: InternalSwiftProtobuf.Visitor>(visitor: inout V) throws {
		if value.bitPattern != 0 {
			try visitor.visitSingularFloatField(value: value, fieldNumber: 1)
		}
		try unknownFields.traverse(visitor: &visitor)
	}

	public func isEqualTo(message: any InternalSwiftProtobuf.Message) -> Bool {
		guard let other = message as? Self else { return false }
		return self == other
	}
}

public struct PBPropertyMarkedAsFinishedParam: InternalSwiftProtobuf.Message, Equatable, Hashable, Sendable {
	public static let protoMessageName: String = "PBPropertyMarkedAsFinishedParam"
	public var value: MarkedAsFinishedMechanism = .unknown
	public var unknownFields = UnknownStorage()

	public init() {}

	public mutating func decodeMessage<D: InternalSwiftProtobuf.Decoder>(decoder: inout D) throws {
		while let fieldNumber = try decoder.nextFieldNumber() {
			switch fieldNumber {
			case 1: try decoder.decodeSingularEnumField(value: &value)
			default: break
			}
		}
	}

	public func traverse<V: InternalSwiftProtobuf.Visitor>(visitor: inout V) throws {
		if value != .unknown {
			try visitor.visitSingularEnumField(value: value, fieldNumber: 1)
		}
		try unknownFields.traverse(visitor: &visitor)
	}

	public func isEqualTo(message: any InternalSwiftProtobuf.Message) -> Bool {
		guard let other = message as? Self else { return false }
		return self == other
	}
}
