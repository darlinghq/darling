// Copyright (C) 2026 Darling Developers
//
// AppIntents: a type conforms to _SystemIntentValue with only the requirements of the protocols that it refines.
// No display needed.
//
// Build on macOS against Apple's SDK, then run the binary in Darling, so that it binds the framework's ABI:
//   swiftc -target x86_64-apple-macos26.0 -parse-as-library -O -o appintents_system_intent_value \
//       appintents_system_intent_value.swift
import AppIntents
import Foundation

struct Sample: _SystemIntentValue {
	static let typeDisplayRepresentation: TypeDisplayRepresentation = "zz type"
	static var defaultResolverSpecification: some ResolverSpecification { EmptyResolverSpecification<Sample>() }

	var displayRepresentation: DisplayRepresentation { DisplayRepresentation(title: "zz title") }
}

var failures = 0

func check(_ condition: Bool, _ name: String) {
	if !condition {
		print("FAIL: \(name)")
		failures += 1
	}
}

func inspect<Value: _SystemIntentValue>(_ value: Value) {
	func isSendableIntentValue<T: _IntentValue & Sendable>(_: T.Type) -> Bool { true }

	check(isSendableIntentValue(Value.self), "it is a value for intents")
	check(Value.persistentIdentifier == "Sample", "the identifier is the type's name")
	check(String(localized: Value.typeDisplayRepresentation.name) == "zz type", "the type's name is shown")
	check(String(localized: value.displayRepresentation.title) == "zz title", "the title is shown")
	check(String(localized: value.localizedStringResource) == "zz title", "the text is the title")
	check(!((value as Any) is any AppValue), "it is not an application's value")
}

@main
struct Main {
	static func main() {
		inspect(Sample())
		check(Sample.ValueType.self == Sample.self, "the value's type is the type itself")
		check(Sample.UnwrappedType.self == Sample.self, "the unwrapped type is the type itself")
		print(failures == 0 ? "PASS" : "FAIL \(failures)")
		exit(failures == 0 ? 0 : 1)
	}
}
