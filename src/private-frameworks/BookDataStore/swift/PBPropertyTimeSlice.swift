// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Protobuf configuration, value, bundle, and time-slice models for BookDataStore.
// GUESS throughout for wire field numbers; struct/property names match dynamic imports.

@preconcurrency import Foundation
import InternalSwiftProtobuf

public struct PBPropertyConfiguration: InternalSwiftProtobuf.Message, Equatable, Hashable, Sendable {
	public static let protoMessageName: String = "PBPropertyConfiguration"
	public var eventName: String = ""
	public var recordType: Int64 = 0
	public var countLimit: Int64 = 0
	public var ageToExpire: Int64 = 0
	public var unknownFields = UnknownStorage()

	public init() {}

	public mutating func decodeMessage<D: InternalSwiftProtobuf.Decoder>(decoder: inout D) throws {
		while let fieldNumber = try decoder.nextFieldNumber() {
			switch fieldNumber {
			case 1: try decoder.decodeSingularStringField(value: &eventName)
			case 2: try decoder.decodeSingularInt64Field(value: &recordType)
			case 3: try decoder.decodeSingularInt64Field(value: &countLimit)
			case 4: try decoder.decodeSingularInt64Field(value: &ageToExpire)
			default: break
			}
		}
	}

	public func traverse<V: InternalSwiftProtobuf.Visitor>(visitor: inout V) throws {
		if !eventName.isEmpty {
			try visitor.visitSingularStringField(value: eventName, fieldNumber: 1)
		}
		if recordType != 0 {
			try visitor.visitSingularInt64Field(value: recordType, fieldNumber: 2)
		}
		if countLimit != 0 {
			try visitor.visitSingularInt64Field(value: countLimit, fieldNumber: 3)
		}
		if ageToExpire != 0 {
			try visitor.visitSingularInt64Field(value: ageToExpire, fieldNumber: 4)
		}
		try unknownFields.traverse(visitor: &visitor)
	}

	public func isEqualTo(message: any InternalSwiftProtobuf.Message) -> Bool {
		guard let other = message as? Self else { return false }
		return self == other
	}
}

public struct PBPropertyValue: InternalSwiftProtobuf.Message, Equatable, Hashable, Sendable {
	public static let protoMessageName: String = "PBPropertyValue"

	public enum OneOf_Params: Equatable, Hashable, Sendable {
		case noParams(PBPropertyNoParams)
		case bookReadParams(PBPropertyBookReadParams)
		case floatParam(PBPropertySingleFloatParam)
		case bookImpressionParam(PBPropertyBookImpressionParam)
		case markedAsFinishedParam(PBPropertyMarkedAsFinishedParam)
	}

	private var _identifier: String?
	public var identifier: String {
		get { _identifier ?? "" }
		set { _identifier = newValue }
	}
	public var hasIdentifier: Bool { _identifier != nil }

	public var assetID: Int64 = 0
	private var _createdAt: Google_Protobuf_Timestamp?
	public var createdAt: Google_Protobuf_Timestamp {
		get { _createdAt ?? Google_Protobuf_Timestamp() }
		set { _createdAt = newValue }
	}

	public var params: OneOf_Params?

	public var floatParam: PBPropertySingleFloatParam {
		get {
			if case .floatParam(let v)? = params { return v }
			return PBPropertySingleFloatParam()
		}
		set { params = .floatParam(newValue) }
	}

	public var bookReadParams: PBPropertyBookReadParams {
		get {
			if case .bookReadParams(let v)? = params { return v }
			return PBPropertyBookReadParams()
		}
		set { params = .bookReadParams(newValue) }
	}

	public var bookImpressionParam: PBPropertyBookImpressionParam {
		get {
			if case .bookImpressionParam(let v)? = params { return v }
			return PBPropertyBookImpressionParam()
		}
		set { params = .bookImpressionParam(newValue) }
	}

	public var markedAsFinishedParam: PBPropertyMarkedAsFinishedParam {
		get {
			if case .markedAsFinishedParam(let v)? = params { return v }
			return PBPropertyMarkedAsFinishedParam()
		}
		set { params = .markedAsFinishedParam(newValue) }
	}

	public var unknownFields = UnknownStorage()

	public init() {}

	public mutating func decodeMessage<D: InternalSwiftProtobuf.Decoder>(decoder: inout D) throws {
		while let fieldNumber = try decoder.nextFieldNumber() {
			switch fieldNumber {
			case 1: try decoder.decodeSingularStringField(value: &_identifier)
			case 2: try decoder.decodeSingularInt64Field(value: &assetID)
			case 3: try decoder.decodeSingularMessageField(value: &_createdAt)
			case 4:
				var v: PBPropertyNoParams?
				if case .noParams(let existing)? = params { v = existing }
				try decoder.decodeSingularMessageField(value: &v)
				if let v { params = .noParams(v) }
			case 5:
				var v: PBPropertyBookReadParams?
				if case .bookReadParams(let existing)? = params { v = existing }
				try decoder.decodeSingularMessageField(value: &v)
				if let v { params = .bookReadParams(v) }
			case 6:
				var v: PBPropertySingleFloatParam?
				if case .floatParam(let existing)? = params { v = existing }
				try decoder.decodeSingularMessageField(value: &v)
				if let v { params = .floatParam(v) }
			case 7:
				var v: PBPropertyBookImpressionParam?
				if case .bookImpressionParam(let existing)? = params { v = existing }
				try decoder.decodeSingularMessageField(value: &v)
				if let v { params = .bookImpressionParam(v) }
			case 8:
				var v: PBPropertyMarkedAsFinishedParam?
				if case .markedAsFinishedParam(let existing)? = params { v = existing }
				try decoder.decodeSingularMessageField(value: &v)
				if let v { params = .markedAsFinishedParam(v) }
			default: break
			}
		}
	}

	public func traverse<V: InternalSwiftProtobuf.Visitor>(visitor: inout V) throws {
		if let v = _identifier {
			try visitor.visitSingularStringField(value: v, fieldNumber: 1)
		}
		if assetID != 0 {
			try visitor.visitSingularInt64Field(value: assetID, fieldNumber: 2)
		}
		if let v = _createdAt {
			try visitor.visitSingularMessageField(value: v, fieldNumber: 3)
		}
		switch params {
		case .noParams(let v)?:
			try visitor.visitSingularMessageField(value: v, fieldNumber: 4)
		case .bookReadParams(let v)?:
			try visitor.visitSingularMessageField(value: v, fieldNumber: 5)
		case .floatParam(let v)?:
			try visitor.visitSingularMessageField(value: v, fieldNumber: 6)
		case .bookImpressionParam(let v)?:
			try visitor.visitSingularMessageField(value: v, fieldNumber: 7)
		case .markedAsFinishedParam(let v)?:
			try visitor.visitSingularMessageField(value: v, fieldNumber: 8)
		case nil:
			break
		}
		try unknownFields.traverse(visitor: &visitor)
	}

	public func isEqualTo(message: any InternalSwiftProtobuf.Message) -> Bool {
		guard let other = message as? Self else { return false }
		return self == other
	}
}

public struct PBPropertyBundle: InternalSwiftProtobuf.Message, Equatable, Hashable, Sendable {
	public static let protoMessageName: String = "PBPropertyBundle"
	private var _configuration: PBPropertyConfiguration?
	public var configuration: PBPropertyConfiguration {
		get { _configuration ?? PBPropertyConfiguration() }
		set { _configuration = newValue }
	}
	public var propertyValues: [PBPropertyValue] = []
	public var unknownFields = UnknownStorage()

	public init() {}

	public mutating func decodeMessage<D: InternalSwiftProtobuf.Decoder>(decoder: inout D) throws {
		while let fieldNumber = try decoder.nextFieldNumber() {
			switch fieldNumber {
			case 1: try decoder.decodeSingularMessageField(value: &_configuration)
			case 2: try decoder.decodeRepeatedMessageField(value: &propertyValues)
			default: break
			}
		}
	}

	public func traverse<V: InternalSwiftProtobuf.Visitor>(visitor: inout V) throws {
		if let v = _configuration {
			try visitor.visitSingularMessageField(value: v, fieldNumber: 1)
		}
		if !propertyValues.isEmpty {
			try visitor.visitRepeatedMessageField(value: propertyValues, fieldNumber: 2)
		}
		try unknownFields.traverse(visitor: &visitor)
	}

	public func isEqualTo(message: any InternalSwiftProtobuf.Message) -> Bool {
		guard let other = message as? Self else { return false }
		return self == other
	}
}

public struct PBPropertyTimeSlice: InternalSwiftProtobuf.Message, Equatable, Hashable, Sendable {
	public static let protoMessageName: String = "PBPropertyTimeSlice"
	private var _startOfTimeSlice: Google_Protobuf_Timestamp?
	public var startOfTimeSlice: Google_Protobuf_Timestamp {
		get { _startOfTimeSlice ?? Google_Protobuf_Timestamp() }
		set { _startOfTimeSlice = newValue }
	}
	public var propertyBundles: [PBPropertyBundle] = []
	public var unknownFields = UnknownStorage()

	public init() {}

	public mutating func decodeMessage<D: InternalSwiftProtobuf.Decoder>(decoder: inout D) throws {
		while let fieldNumber = try decoder.nextFieldNumber() {
			switch fieldNumber {
			case 1: try decoder.decodeSingularMessageField(value: &_startOfTimeSlice)
			case 2: try decoder.decodeRepeatedMessageField(value: &propertyBundles)
			default: break
			}
		}
	}

	public func traverse<V: InternalSwiftProtobuf.Visitor>(visitor: inout V) throws {
		if let v = _startOfTimeSlice {
			try visitor.visitSingularMessageField(value: v, fieldNumber: 1)
		}
		if !propertyBundles.isEmpty {
			try visitor.visitRepeatedMessageField(value: propertyBundles, fieldNumber: 2)
		}
		try unknownFields.traverse(visitor: &visitor)
	}

	public func isEqualTo(message: any InternalSwiftProtobuf.Message) -> Bool {
		guard let other = message as? Self else { return false }
		return self == other
	}
}
