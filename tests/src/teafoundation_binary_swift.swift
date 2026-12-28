// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Guest test for the binary coding of TeaFoundation. The format is Darling's own.

import Foundation
import TeaFoundation

var failures = 0

func expect(_ condition: Bool, _ what: String) {
	if !condition {
		print("FAIL \(what)")
		failures += 1
	}
}

typealias Codec = BinaryDecodable & BinaryEncodable

func roundTrip<A: Codec & Equatable>(_ value: A, _ what: String) {
	do {
		let data = try BinaryEncoder.encode(value)
		expect(try BinaryDecoder.decode(A.self, from: data) == value, "round trip of \(what)")
		// Every shorter piece of the input is too short.
		for length in 0..<data.count {
			refused(A.self, data.prefix(length), "\(what) cut to \(length)")
		}
		refused(A.self, data + [0], "\(what) with a byte more")
		// A slice does not start at index 0.
		var slice = (Data([9, 9]) + data).dropFirst(2)
		expect(try A.read(from: &slice) == value && slice.isEmpty, "slice of \(what)")
	} catch {
		expect(false, "\(what): \(error)")
	}
}

func refused<A: Codec>(_ type: A.Type, _ data: Data, _ what: String) {
	do {
		_ = try BinaryDecoder.decode(type, from: data)
		expect(false, "accepted \(what)")
	} catch is BinaryDecoder.Error {
	} catch {
		expect(false, "\(what): \(error)")
	}
}

func bytes(_ count: Int) -> Data {
	try! BinaryEncoder.encode(count)
}

roundTrip(Int.min, "Int")
roundTrip(Int16(-2), "Int16")
roundTrip(UInt8(200), "UInt8")
roundTrip(true, "Bool")
roundTrip(Float(1.5), "Float")
roundTrip(-2.25, "Double")
roundTrip("", "empty String")
roundTrip("a\u{0}\u{e9}\u{1F600}", "String")
roundTrip("\u{feff}abc", "String with U+FEFF")
roundTrip(["\u{feff}abc": 1, "abc": 2], "Dictionary with U+FEFF")
roundTrip(Set(["a", "\u{feff}a"]), "Set with U+FEFF")
roundTrip(Date(timeIntervalSinceReferenceDate: 12.5), "Date")
roundTrip(UUID(), "UUID")
roundTrip(URL(string: "https://host/a%20b?c=d#e")!, "URL")
roundTrip(Locale(identifier: "de_CH"), "Locale")
roundTrip(TimeZone(identifier: "Europe/Zurich")!, "TimeZone")
roundTrip([[1, 2], [], [3]], "Array")
roundTrip(["a", nil, "b"] as [String?], "Optional")
roundTrip(Set([1, 2, 3]), "Set")
roundTrip(["a": [1], "b": []], "Dictionary")
roundTrip(3..<7, "Range")
roundTrip(Array(repeating: true, count: 100_000), "long Array")

expect((try? BinaryEncoder.encode(Int16(0x102))) == Data([2, 1]), "little-endian")
expect((try? BinaryEncoder.encode("ab")) == bytes(2) + Data("ab".utf8), "length in front")

for count in [-1, Int.max, Int.min, 1 << 40, 0x10001] {
	refused(String.self, bytes(count), "String of length \(count)")
	refused([Int].self, bytes(count), "Array of count \(count)")
	refused(Set<Int>.self, bytes(count), "Set of count \(count)")
	refused([Int: Int].self, bytes(count), "Dictionary of count \(count)")
	refused([[[String]]].self, bytes(count) + bytes(count), "nested Array of count \(count)")
}
refused(String.self, bytes(2) + Data([0xff, 0xfe]), "bad UTF-8")
refused(String.self, bytes(3) + Data([0xed, 0xa0, 0x80]), "a surrogate in UTF-8")
refused(String.self, bytes(2) + Data([0xc0, 0x80]), "overlong UTF-8")
refused(String.self, bytes(1) + Data([0xc3]), "cut UTF-8")
refused(Bool.self, Data([2]), "a Bool of 2")
refused(Int?.self, Data([7]), "an Optional of 7")
refused(Set<Int>.self, bytes(2) + bytes(5) + bytes(5), "a Set with one element twice")
refused([Int: Int].self, bytes(2) + bytes(5) + bytes(1) + bytes(5) + bytes(2), "a Dictionary with one key twice")
refused(Range<Int>.self, bytes(2) + bytes(1), "a Range that goes down")
refused(Range<Double>.self, try! BinaryEncoder.encode(Double.nan) + BinaryEncoder.encode(1.0), "a Range from NaN")
refused(URL.self, bytes(0), "an empty URL")
refused(TimeZone.self, try! BinaryEncoder.encode("No/Where"), "an unknown TimeZone")

// A type that is not plain bytes must not be made from them.
struct Referring: FixedSizeTypeBinaryCodable {
	var text = "x"
}
var some = Data(count: 64)
do {
	_ = try Referring.read(from: &some)
	expect(false, "made a String from bytes")
} catch {
	expect(error as? BinaryDecoder.Error == .valueNotSupported, "refusal: \(error)")
}

struct Cause: CustomNSError {
	var errorCode: Int { 42 }
}
let cause = Cause()
var stored = Data()
try! CodableError(cause).write(to: &stored)
expect(CodableError(cause).errorCode == 42 && (try? CodableError.read(from: &stored))?.errorCode == 42, "CodableError")
let json = try! JSONEncoder().encode([CodableError(cause)])
expect((try? JSONDecoder().decode([CodableError].self, from: json))?.first?.errorCode == 42, "CodableError as JSON")

print(failures == 0 ? "PASS" : "\(failures) failures")
exit(failures == 0 ? 0 : 1)
