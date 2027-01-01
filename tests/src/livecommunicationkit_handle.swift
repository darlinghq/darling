// Handles of LiveCommunicationKit: display names, equality and the encoded form.
// On macOS only Mac Catalyst programs can use the framework:
// swiftc -target x86_64-apple-ios26.0-macabi -parse-as-library livecommunicationkit_handle.swift

import Foundation
import LiveCommunicationKit

var failures = 0

func check(_ ok: Bool, _ what: String) {
	if !ok {
		failures += 1
		print("FAIL: \(what)")
	}
}

func decoded(_ json: String) -> Handle? {
	try? JSONDecoder().decode(Handle.self, from: Data(json.utf8))
}

@main struct Test {
	static func main() throws {
		let named = Handle(type: .phoneNumber, value: "555-0100", displayName: "Test")
		let plain = Handle(type: .phoneNumber, value: "555-0100")
		check(named.type == .phoneNumber && named.value == "555-0100" && named.displayName == "Test", "properties")
		check(plain.displayName == "555-0100", "the value is the display name when there is none")
		check(Handle(type: .generic, value: "a", displayName: "").displayName == "", "an empty display name stays")
		var changed = plain
		changed.value = "555-0101"
		check(changed.displayName == "555-0100", "the display name does not follow a new value")

		check(named != plain, "different display names")
		check(plain == Handle(type: .phoneNumber, value: "555-0100", displayName: "555-0100"), "equal handles")
		check(plain != Handle(type: .generic, value: "555-0100"), "different types")
		check(plain != changed, "different values")
		check(Set([named, plain, plain]).count == 2, "in a set")

		check(Handle.Kind.generic.rawValue == 1 && Handle.Kind.phoneNumber.rawValue == 2 && Handle.Kind.emailAddress.rawValue == 3, "raw values")
		check(Handle.Kind(rawValue: 0) == nil && Handle.Kind(rawValue: 4) == nil, "no other raw values")

		let object = try JSONSerialization.jsonObject(with: JSONEncoder().encode(named)) as? [String: Any]
		check(object?.count == 3 && object?["type"] as? Int == 2 && object?["value"] as? String == "555-0100"
			&& object?["displayName"] as? String == "Test", "encoded form")
		check(decoded(#"{"type":3,"value":"a@example.com","displayName":"A"}"#) == Handle(type: .emailAddress, value: "a@example.com", displayName: "A"), "decoded form")
		check(decoded(#"{"type":3,"value":"a@example.com"}"#) == nil, "no display name in an archive")
		check(decoded(#"{"value":"a","displayName":"A"}"#) == nil, "no type in an archive")
		check(decoded(#"{"type":3,"displayName":"A"}"#) == nil, "no value in an archive")
		check(decoded(#"{"type":99,"value":"a","displayName":"A"}"#) == nil, "an unknown type in an archive")

		print(failures == 0 ? "PASS" : "FAIL \(failures)")
		exit(failures == 0 ? 0 : 1)
	}
}
