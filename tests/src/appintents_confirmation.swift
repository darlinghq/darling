// Copyright (C) 2026 Darling Developers
//
// AppIntents: requests for confirmation when nobody can be asked. No display needed.
//
// Build on macOS against Apple's SDK, then run the binary in Darling, so that it binds the framework's ABI:
//   swiftc -target x86_64-apple-macos15.0 -O -o appintents_confirmation appintents_confirmation.swift
import AppIntents
import Foundation

struct Erase: AppIntent {
	static var title: LocalizedStringResource = "Erase"
	func perform() async throws -> some IntentResult { .result() }
}

// What macOS 26.7.3 throws outside an intent that the system runs: https://github.com/cristim/darling/actions/runs/53095046068
func isNoRunningIntent(_ error: Error) -> Bool {
	let e = error as NSError
	return e.domain == "LNContextErrorDomain" && e.code == 2004
}

var failures = 0
func check(_ ok: Bool, _ what: String) { if !ok { print("FAIL: \(what)"); failures += 1 } }

let conditions: ConfirmationConditions = [.lowConfidenceSource]
check(conditions.contains(.lowConfidenceSource) && ConfirmationConditions().isEmpty, "the conditions")

let custom = ConfirmationActionName.custom(acceptLabel: "Erase", acceptAlternatives: ["Wipe"], denyLabel: "Keep",
                                           denyAlternatives: [], destructive: true)

// On a Mac the system may ask somebody, or refuse in its own way, so what a request does is only checked where the
// binary runs in Darling, which has /Volumes/SystemRoot.
if FileManager.default.fileExists(atPath: "/Volumes/SystemRoot") {
	let sem = DispatchSemaphore(value: 0)
	Task {
		do {
			try await Erase().requestConfirmation()
			check(false, "a request without arguments was confirmed by nobody")
		} catch {
			check(isNoRunningIntent(error), "the error of a request without arguments")
		}
		do {
			try await Erase().requestConfirmation(actionName: custom, dialog: "Erase?")
			check(false, "a request with a dialog was confirmed by nobody")
		} catch {
			check(isNoRunningIntent(error), "the error of a request with a dialog")
		}
		do {
			try await Erase().requestConfirmation(result: .result(dialog: "Erase?"))
			check(false, "a request with a result was confirmed by nobody")
		} catch {
			check(isNoRunningIntent(error), "the error of a request with a result")
		}
		sem.signal()
	}
	if sem.wait(timeout: .now() + 30) == .timedOut { check(false, "timed out") }
}

print(failures == 0 ? "PASSED" : "FAILED")
exit(failures == 0 ? 0 : 1)
