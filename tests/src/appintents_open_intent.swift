// Copyright (C) 2026 Darling Developers
//
// AppIntents: the default perform() of an intent that opens an item, and what Print Center, Mail and Tips ask of
// intents and entities. No display needed.
//
// Build on macOS against Apple's SDK, then run the binary in Darling, so that it binds the framework's ABI. Apple's SDK
// may lack lnAction and fullyQualifiedIdentifier, which are not documented.
import AppIntents
import Foundation

struct Note: AppEntity {
	static var typeDisplayRepresentation: TypeDisplayRepresentation = "Note"
	static var defaultQuery = NoteQuery()
	var id: String
	var displayRepresentation: DisplayRepresentation { "Note" }
}

struct NoteQuery: EntityQuery {
	func entities(for identifiers: [String]) async throws -> [Note] { identifiers.map { Note(id: $0) } }
}

struct Open: OpenIntent {
	static var title: LocalizedStringResource = "Open"
	@Parameter(title: "Note") var target: Note
}

var failures = 0
func check(_ ok: Bool, _ what: String) { if !ok { print("FAIL: \(what)"); failures += 1 } }

// What an application does with an intent it only knows as one that opens something.
func run<I: OpenIntent>(_ intent: I) async throws { _ = try await intent.perform() }

let identifier = Note(id: "n1").fullyQualifiedIdentifier
check(identifier == EntityIdentifier(for: Note.self, identifier: "n1"), "the identifier of an entity")

// On a Mac these may behave differently, so they are only checked where the binary runs in Darling, which has
// /Volumes/SystemRoot.
if FileManager.default.fileExists(atPath: "/Volumes/SystemRoot") {
	let action = Mirror(reflecting: Open().lnAction)
	check(action.displayStyle == .optional && action.children.isEmpty, "there is no action object")

	let sem = DispatchSemaphore(value: 0)
	Task {
		do {
			try await run(Open())
			check(false, "an item was opened by nothing")
		} catch {
			check(error as? AppIntentError == AppIntentError.Unrecoverable.unsupportedOnDevice, "the error of perform()")
		}
		do {
			try await Open().requestConfirmation(output: .result(dialog: "Open?"))
			check(false, "a request with an output was confirmed by nobody")
		} catch {
			check(error as? AppIntentError == AppIntentError.Unrecoverable.unsupportedOnDevice, "the error of a request with an output")
		}
		sem.signal()
	}
	if sem.wait(timeout: .now() + 30) == .timedOut { check(false, "timed out") }
}

print(failures == 0 ? "PASSED" : "FAILED")
exit(failures == 0 ? 0 : 1)
