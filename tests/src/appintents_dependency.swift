// Copyright (C) 2026 Darling Developers
//
// AppIntents: registering dependencies. Public API only. No display needed. Reading a registered dependency is in appintents_dependency_internal.swift: the public
// API has no way to do it here that works on macOS.
//
// Build on macOS against Apple's SDK, then run the binary in Darling, so that it binds the framework's ABI:
//   swiftc -target x86_64-apple-macos15.2 -O -o appintents_dependency appintents_dependency.swift
import AppIntents
import Foundation

final class Store: Sendable {
	let name: String
	init(_ name: String) { self.name = name }
}

struct Index: Sendable {}

struct ReadStore: AppIntent {
	static var title: LocalizedStringResource = "Read Store"
	static var description: IntentDescription? = "Reads the store."
	@AppDependency var store: Store
	@AppDependency(key: "other") var other: Store
	func perform() async throws -> some IntentResult & ReturnsValue<String> { .result(value: store.name) }
}

var failures = 0
func check(_ ok: Bool, _ what: String) {
	print("\(ok ? "PASS" : "FAIL"): \(what)")
	if !ok { failures += 1 }
}
setvbuf(stdout, nil, _IONBF, 0)

// Not documented: macOS 26 does not run the functions at registration either, but before perform starts.
var made = 0
func make(_ name: String) -> Store {
	made += 1
	return Store(name)
}
let shared = AppDependencyManager.shared
shared.add(dependency: make("main"))
shared.add(key: "other", dependency: make("other"))
let throwing: @Sendable () throws -> Store = { make("throwing") }
shared.add(key: "throwing", dependency: throwing)
shared.add(dependency: { () async throws -> Index in
	made += 1
	return Index()
})
AppDependencyManager().add(dependency: make("own"))
_ = ReadStore()
check(made == 0, "registering does not make the dependencies")

// Property wrappers cannot be used on top-level variables.
func set() {
	@AppDependency var store: Store
	let value = Store("set")
	store = value
	check(store === value, "a value that was set")
	check($store.wrappedValue === value, "the projected value")
}
set()

print(failures == 0 ? "PASSED" : "FAILED")
exit(failures == 0 ? 0 : 1)
