// Copyright (C) 2026 Darling Developers
//
// AppIntents: foreground modes, the literals of dialogs and descriptions, and a resolver. Public API only. No display
// needed.
//
// Build on macOS against Apple's SDK, then run the binary in Darling, so that it binds the framework's ABI:
//   swiftc -target x86_64-apple-macos26.0 -O -o appintents_modes appintents_modes.swift
import AppIntents
import Foundation

// Compiles only; nothing but the system can make the context that resolving needs.
struct LengthResolver: Resolver {
	func resolve(from input: String, context: IntentParameterContext<Int>) async throws -> Int? { input.count }
}

var failures = 0
func check(_ ok: Bool, _ what: String) {
	print("\(ok ? "PASS" : "FAIL"): \(what)")
	if !ok { failures += 1 }
}

check(IntentModes.ForegroundMode.immediate != IntentModes.ForegroundMode.deferred, "two foreground modes")
if #available(macOS 26.0, *) {
	check(IntentModes.foreground(.immediate) != IntentModes.foreground(.deferred), "the modes made from them")
}

let count = 3
let dialog: IntentDialog = "Found \(count) notes."
let description: IntentDescription = "Counts the notes."
_ = (dialog, description, LengthResolver())
check(true, "literals and a resolver")

print(failures == 0 ? "PASSED" : "FAILED")
exit(failures == 0 ? 0 : 1)
