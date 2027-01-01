// Copyright (C) 2026 Darling Developers
//
// AppIntents: the default perform() of an intent that opens an item, and what Print Center, Mail and Tips ask of
// intents and entities. For Darling only: Apple's public SDK lacks lnAction and fullyQualifiedIdentifier. No display
// needed. What is expected of perform() and the request was measured on macOS 26.7.3:
// https://github.com/cristim/darling/actions/runs/53094177693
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

// Only compiled: these get a default perform() from two protocols, and a direct call must not be ambiguous.
struct OpenLink: OpenIntent, URLRepresentableIntent {
	static var title: LocalizedStringResource = "Open Link"
	@Parameter(title: "Note") var target: Note
	static var urlRepresentation: IntentURLRepresentation<OpenLink> { "x-note://open/\(\.$target)" }
}

struct OpenWidget: OpenIntent, WidgetConfigurationIntent {
	static var title: LocalizedStringResource = "Open Widget"
	@Parameter(title: "Note") var target: Note
}

func direct(_ link: OpenLink, _ widget: OpenWidget) async throws {
	let _: Never = try await link.perform()
	let _: Never = try await widget.perform()
}

var failures = 0
func check(_ ok: Bool, _ what: String) { if !ok { print("FAIL: \(what)"); failures += 1 } }

// What an application does with an intent it only knows as one that opens something.
func run<I: OpenIntent>(_ intent: I) async throws -> I.PerformResult { try await intent.perform() }

func empty() -> some IntentResult { .result() }

let identifier = Note(id: "n1").fullyQualifiedIdentifier
check(identifier == EntityIdentifier(for: Note.self, identifier: "n1"), "the identifier of an entity")

let action = Mirror(reflecting: Open().lnAction)
check(action.displayStyle == .optional && action.children.isEmpty, "there is no action object")

let sem = DispatchSemaphore(value: 0)
Task {
	do {
		let result = try await run(Open())
		check(type(of: result as Any) == type(of: empty() as Any), "the type of the result of perform()")
		if case .some = result.value { check(false, "perform() returned a value") }
	} catch {
		check(false, "perform() threw")
	}
	do {
		try await Open().requestConfirmation(output: .result())
		check(false, "a request with an output was confirmed by nobody")
	} catch {
		let e = error as NSError
		check(e.domain == "LNContextErrorDomain" && e.code == 2004, "the error of a request with an output")
	}
	sem.signal()
}
if sem.wait(timeout: .now() + 30) == .timedOut { check(false, "timed out") }

print(failures == 0 ? "PASSED" : "FAILED")
exit(failures == 0 ? 0 : 1)
