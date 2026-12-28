// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Binary coding. GUESS throughout: the names are those that applications import. The format is our own, so data
// written by macOS is not readable here and the reverse: numbers are little-endian with a fixed width, strings and
// collections have their length or count in front as an Int, optionals have a Bool in front.
// The input is not trusted: for the built-in types, whatever it holds, reading fails with an error. A trivial type of
// a client is made from its bytes as they are: an enum or Bool in it with invalid bytes is not detected, and padding
// bytes are written as they are.

import Foundation

public protocol BinaryDecodable {
	/// Takes the value from the front of the data.
	static func read(from data: inout Data) throws -> Self
}

public protocol BinaryEncodable {
	/// Appends the value to the data.
	func write(to data: inout Data) throws
}

/// Types whose bytes in memory are their encoding.
public protocol FixedSizeTypeBinaryCodable: BinaryDecodable, BinaryEncodable {}

public final class BinaryDecoder {
	public enum Error: Swift.Error {
		case valueNotSupported
		case unexpectedEnd
		case invalidValue
	}

	public static func decode<A: BinaryDecodable & BinaryEncodable>(_ type: A.Type, from data: Data) throws -> A {
		var rest = data
		let value = try A.read(from: &rest)
		guard rest.isEmpty else {
			throw Error.invalidValue
		}
		return value
	}
}

public final class BinaryEncoder {
	public static func encode<A: BinaryDecodable & BinaryEncodable>(_ value: A) throws -> Data {
		var data = Data()
		try value.write(to: &data)
		return data
	}
}

private func take(_ count: Int, from data: inout Data) throws -> Data {
	guard count >= 0, count <= data.count else {
		throw BinaryDecoder.Error.unexpectedEnd
	}
	let front = data.prefix(count)
	data = data.dropFirst(count)
	return front
}

/// A count of elements. An element takes at least a byte unless its type writes nothing, so only a few more
/// elements than there are bytes are believed.
private func readCount(from data: inout Data) throws -> Int {
	let count = try Int.read(from: &data)
	guard count >= 0, count <= max(data.count, 0x10000) else {
		throw BinaryDecoder.Error.invalidValue
	}
	return count
}

extension FixedSizeTypeBinaryCodable {
	// A type with references cannot be made of bytes.
	public static func read(from data: inout Data) throws -> Self {
		guard _isPOD(Self.self) else {
			throw BinaryDecoder.Error.valueNotSupported
		}
		return try take(MemoryLayout<Self>.size, from: &data).withUnsafeBytes { $0.loadUnaligned(as: Self.self) }
	}

	public func write(to data: inout Data) throws {
		guard _isPOD(Self.self) else {
			throw BinaryDecoder.Error.valueNotSupported
		}
		withUnsafeBytes(of: self) { data.append(contentsOf: $0) }
	}
}

extension Int: FixedSizeTypeBinaryCodable {}
extension Int16: FixedSizeTypeBinaryCodable {}
extension UInt8: FixedSizeTypeBinaryCodable {}
extension Float: FixedSizeTypeBinaryCodable {}
extension Double: FixedSizeTypeBinaryCodable {}

extension Bool: FixedSizeTypeBinaryCodable {
	// Any other byte is not a Bool.
	public static func read(from data: inout Data) throws -> Bool {
		switch try UInt8.read(from: &data) {
		case 0: return false
		case 1: return true
		default: throw BinaryDecoder.Error.invalidValue
		}
	}
}

extension String: BinaryDecodable, BinaryEncodable {
	public static func read(from data: inout Data) throws -> String {
		let count = try Int.read(from: &data)
		// Decoding repairs what is not UTF-8, so the bytes must come out as they were. It also keeps a leading U+FEFF.
		let bytes = try take(count, from: &data)
		let string = String(decoding: bytes, as: UTF8.self)
		guard string.utf8.elementsEqual(bytes) else {
			throw BinaryDecoder.Error.invalidValue
		}
		return string
	}

	public func write(to data: inout Data) throws {
		try utf8.count.write(to: &data)
		data.append(contentsOf: utf8)
	}
}

extension UUID: FixedSizeTypeBinaryCodable {
	public static func read(from data: inout Data) throws -> UUID {
		try take(16, from: &data).withUnsafeBytes { UUID(uuid: $0.loadUnaligned(as: uuid_t.self)) }
	}

	public func write(to data: inout Data) throws {
		withUnsafeBytes(of: uuid) { data.append(contentsOf: $0) }
	}
}

extension Date: BinaryDecodable, BinaryEncodable {
	public static func read(from data: inout Data) throws -> Date {
		Date(timeIntervalSinceReferenceDate: try Double.read(from: &data))
	}

	public func write(to data: inout Data) throws {
		try timeIntervalSinceReferenceDate.write(to: &data)
	}
}

// A relative URL is written resolved against its base.
extension URL: BinaryDecodable, BinaryEncodable {
	public static func read(from data: inout Data) throws -> URL {
		guard let url = URL(string: try String.read(from: &data)) else {
			throw BinaryDecoder.Error.invalidValue
		}
		return url
	}

	public func write(to data: inout Data) throws {
		try absoluteString.write(to: &data)
	}
}

extension Locale: BinaryDecodable, BinaryEncodable {
	public static func read(from data: inout Data) throws -> Locale {
		Locale(identifier: try String.read(from: &data))
	}

	public func write(to data: inout Data) throws {
		try identifier.write(to: &data)
	}
}

extension TimeZone: BinaryDecodable, BinaryEncodable {
	public static func read(from data: inout Data) throws -> TimeZone {
		guard let zone = TimeZone(identifier: try String.read(from: &data)) else {
			throw BinaryDecoder.Error.invalidValue
		}
		return zone
	}

	public func write(to data: inout Data) throws {
		try identifier.write(to: &data)
	}
}

extension Optional: BinaryDecodable where Wrapped: BinaryDecodable & BinaryEncodable {
	public static func read(from data: inout Data) throws -> Wrapped? {
		try Bool.read(from: &data) ? try Wrapped.read(from: &data) : nil
	}
}

extension Optional: BinaryEncodable where Wrapped: BinaryDecodable & BinaryEncodable {
	public func write(to data: inout Data) throws {
		try (self != nil).write(to: &data)
		try self?.write(to: &data)
	}
}

extension Array: BinaryDecodable where Element: BinaryDecodable & BinaryEncodable {
	public static func read(from data: inout Data) throws -> [Element] {
		let count = try readCount(from: &data)
		var result: [Element] = []
		for _ in 0..<count {
			result.append(try Element.read(from: &data))
		}
		return result
	}
}

extension Array: BinaryEncodable where Element: BinaryDecodable & BinaryEncodable {
	public func write(to data: inout Data) throws {
		try count.write(to: &data)
		for element in self {
			try element.write(to: &data)
		}
	}
}

extension Set: BinaryDecodable where Element: BinaryDecodable & BinaryEncodable {
	public static func read(from data: inout Data) throws -> Set<Element> {
		var result: Set<Element> = []
		for _ in 0..<(try readCount(from: &data)) {
			guard result.insert(try Element.read(from: &data)).inserted else {
				throw BinaryDecoder.Error.invalidValue
			}
		}
		return result
	}
}

extension Set: BinaryEncodable where Element: BinaryDecodable & BinaryEncodable {
	public func write(to data: inout Data) throws {
		try count.write(to: &data)
		for element in self {
			try element.write(to: &data)
		}
	}
}

extension Dictionary: BinaryDecodable
	where Key: BinaryDecodable & BinaryEncodable, Value: BinaryDecodable & BinaryEncodable {
	public static func read(from data: inout Data) throws -> [Key: Value] {
		var result: [Key: Value] = [:]
		for _ in 0..<(try readCount(from: &data)) {
			let key = try Key.read(from: &data)
			guard result.updateValue(try Value.read(from: &data), forKey: key) == nil else {
				throw BinaryDecoder.Error.invalidValue
			}
		}
		return result
	}
}

extension Dictionary: BinaryEncodable
	where Key: BinaryDecodable & BinaryEncodable, Value: BinaryDecodable & BinaryEncodable {
	public func write(to data: inout Data) throws {
		try count.write(to: &data)
		for (key, value) in self {
			try key.write(to: &data)
			try value.write(to: &data)
		}
	}
}

extension Range: BinaryDecodable where Bound: BinaryDecodable & BinaryEncodable {
	public static func read(from data: inout Data) throws -> Range<Bound> {
		let lower = try Bound.read(from: &data)
		let upper = try Bound.read(from: &data)
		// The range operator stops the program when this does not hold.
		guard lower <= upper else {
			throw BinaryDecoder.Error.invalidValue
		}
		return lower..<upper
	}
}

extension Range: BinaryEncodable where Bound: BinaryDecodable & BinaryEncodable {
	public func write(to data: inout Data) throws {
		try lowerBound.write(to: &data)
		try upperBound.write(to: &data)
	}
}

/// An error that can be stored: its code.
public struct CodableError: Error, Codable, BinaryDecodable, BinaryEncodable {
	public let errorCode: Int

	public init(_ error: Error) {
		errorCode = (error as NSError).code
	}

	private init(code: Int) {
		errorCode = code
	}

	public static func read(from data: inout Data) throws -> CodableError {
		CodableError(code: try Int.read(from: &data))
	}

	public func write(to data: inout Data) throws {
		try errorCode.write(to: &data)
	}
}
