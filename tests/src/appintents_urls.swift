// Copyright (C) 2026 Darling Developers
//
// AppIntents: URLs of entities and intents. What an application writes compiles; the text and the perform() that it gets
// without writing them. No display needed.
import AppIntents
import Foundation

func check(_ ok: Bool, _ what: String) {
	if !ok {
		print("FAIL: \(what)")
		exit(1)
	}
}

struct NoteQuery: EntityQuery {
	func entities(for identifiers: [Int]) async throws -> [Note] { [] }
}

struct Note: URLRepresentableEntity {
	static let typeDisplayRepresentation: TypeDisplayRepresentation = "Note"
	static let defaultQuery = NoteQuery()
	static var urlRepresentation: URLRepresentation { "https://example.com/\(\.part)/end" }
	var displayRepresentation: DisplayRepresentation { "Note" }
	var id: Int
	let part = _EntityDeferredPropertyValue<Note, String> { "part \($0.id)" }
}

struct Named: URLRepresentableEntity {
	struct Finder: EntityQuery {
		func entities(for identifiers: [String]) async throws -> [Named] { [] }
	}
	static let typeDisplayRepresentation: TypeDisplayRepresentation = "Named"
	static let defaultQuery = Finder()
	static let urlRepresentation = URLRepresentation("https://example.com")
	var displayRepresentation: DisplayRepresentation { "Named" }
	var id: String
	var urlRepresentationParameter: String? { "own" }
}

struct OpenNote: OpenIntent, URLRepresentableIntent {
	static let title: LocalizedStringResource = "Open"
	var target = Note(id: 7)
}

struct OpenPage: URLRepresentableIntent {
	static let title: LocalizedStringResource = "Open Page"
	static let urlRepresentation: URLRepresentation = "https://example.com/page"
	func perform() async throws -> some IntentResult { .result() }
}

func parameter(_ value: some CustomURLRepresentationParameterConvertible) async -> String? {
	await value.urlRepresentationParameter
}
func run(_ intent: some AppIntent) async throws { _ = try await intent.perform() }

@main
struct Test {
	static func main() async throws {
		let byDefault = await parameter(Note(id: 7))
		check(byDefault == "7", "the identifier is the default text")
		let own = await parameter(Named(id: "x"))
		check(own == "own", "an entity's own text is used")
		_ = Note.urlRepresentation
		_ = OpenNote.urlRepresentation
		try await run(OpenPage())
		do {
			try await run(OpenNote())
			check(false, "opening an entity by its URL does not fail")
		} catch {
			check(error is AppIntentError, "error of opening: \(error)")
		}
		print("PASS: appintents_urls")
	}
}
