// Copyright (C) 2026 Darling Developers
//
// AppIntents: the parameters of an intent, their defaults and errors, a summary, and the properties of an entity.
// No display needed.
//
// Build on macOS against Apple's SDK, then run the binary in Darling, so that it binds the framework's ABI:
//   swiftc -target x86_64-apple-macos15.0 -O -o appintents_parameters appintents_parameters.swift
import AppIntents
import Foundation

enum Rotation: String, AppEnum {
	case left, right
	static var typeDisplayRepresentation: TypeDisplayRepresentation = "Rotation"
	static var caseDisplayRepresentations: [Rotation: DisplayRepresentation] = [.left: "Left", .right: "Right"]
}

struct Page: AppEntity {
	static var typeDisplayRepresentation: TypeDisplayRepresentation = "Page"
	static var defaultQuery = PageQuery()
	var id: Int
	@Property(title: "Name") var name: String
	@Property(title: "Rotation") var rotation: Rotation?
	@Property() var number: Int
	@Property(title: "Made") var made: Date
	@Property(title: "Text") var text: AttributedString
	@Property(title: "Scan") var scan: IntentFile?
	var displayRepresentation: DisplayRepresentation { "A page" }
	init(id: Int, name: String) {
		self.id = id
		self.name = name
	}
}

struct PageQuery: EntityQuery {
	func entities(for identifiers: [Int]) async throws -> [Page] { identifiers.map { Page(id: $0, name: "\($0)") } }
}

struct Rotate: AppIntent {
	static var title: LocalizedStringResource = "Rotate"

	@Parameter(title: "Pages") var pages: [Page]
	@Parameter(title: "Rotation", default: .right) var rotation: Rotation
	@Parameter(title: "Note", description: "Is written on each page.") var note: String?
	@Parameter(title: "Name", default: "none", inputOptions: String.IntentInputOptions(multiline: true)) var name: String
	@Parameter(title: "Copy", default: true, displayName: Bool.IntentDisplayName(true: "Yes", false: "No")) var copy: Bool
	@Parameter(description: "A factor.", default: 1.5, controlStyle: .slider, inclusiveRange: (0.5, 2)) var scale: Double
	@Parameter(title: "File", requestValueDialog: "Which file?") var file: IntentFile?

	static var parameterSummary: some ParameterSummary {
		// Apple's SDK does not accept .left alone here; Darling's module does.
		When(\.$rotation, .equalTo, Rotation.left) {
			Summary("Rotate \(\.$pages) to the \(\.$rotation)")
		} otherwise: {
			Summary("Rotate \(\.$pages)", table: "Intents") {
				\.$note
				\.$copy
			}
		}
	}

	func perform() async throws -> some IntentResult {
		if pages.isEmpty { throw $pages.needsValueError("Which pages?") }
		return .result()
	}
}

struct Annotate: AppIntent {
	static var title: LocalizedStringResource = "Annotate"
	@Parameter(title: "Note") var note: String?

	static var parameterSummary: some ParameterSummary {
		When(\.$note, .notEqualTo, "draft") { Summary("Write \(\.$note)") } otherwise: { Summary() }
	}

	func perform() async throws -> some IntentResult { .result() }
}

struct Tag: AppIntent {
	static var title: LocalizedStringResource = "Tag"
	@Parameter(title: "Tag") var tag: Tagged?
	@Parameter(title: "Count", default: 2, controlStyle: .field, inclusiveRange: (1, 9)) var count: Int
	@Parameter(description: "How often.") var times: Int?

	static var parameterSummary: some ParameterSummary {
		When(\.$times, .hasAnyValue) { Summary("Tag \(\.$count) items \(\.$times) times") } otherwise: { Summary("Tag") }
	}

	func perform() async throws -> some IntentResult { .result() }
}

struct Open: AppIntent {
	static var title: LocalizedStringResource = "Open"
	@Parameter(title: "Link", default: URL(string: "https://example.com/")) var link: URL?
	@Parameter(title: "Text", description: "With its style.") var text: AttributedString?
	@Parameter(title: "Page", query: PageQuery()) var page: Page?

	func perform() async throws -> some IntentResult { .result() }
}

struct Turn: AppIntent {
	static var title: LocalizedStringResource = "Turn"
	@Parameter(title: "Rotation", default: .left) var rotation: Rotation

	static var parameterSummary: some ParameterSummary {
		Switch(\.$rotation) {
			Case(Rotation.left) { Summary("Turn left, to \(\.$rotation)") }
			Case([Rotation.right]) { Summary("Turn right, to \(\.$rotation)") }
			DefaultCase { Summary("Turn") }
		}
	}

	func perform() async throws -> some IntentResult { .result() }
}

struct Flip: AppIntent {
	static var title: LocalizedStringResource = "Flip"
	@Parameter(title: "Flips", default: 1) var flips: Int

	static var parameterSummary: some ParameterSummary {
		Switch(\.$flips) {
			Case(1) { Summary("Flip once") }
			DefaultCase { Summary("Flip \(\.$flips) times") }
		}
	}

	func perform() async throws -> some IntentResult { .result() }
}

// Runs a closure when it goes away.
final class Watcher: @unchecked Sendable {
	let whenGone: () -> Void
	init(_ whenGone: @escaping () -> Void) { self.whenGone = whenGone }
	deinit { whenGone() }
}

struct Tagged: AppEntity {
	static var typeDisplayRepresentation: TypeDisplayRepresentation = "Tagged"
	static var defaultQuery = TaggedQuery()
	var id: Int
	var watcher: Watcher?
	var displayRepresentation: DisplayRepresentation { "A tag" }
}

struct TaggedQuery: EntityQuery {
	func entities(for identifiers: [Int]) async throws -> [Tagged] { identifiers.map { Tagged(id: $0) } }
}

// For the checks of what only Darling does: it has the host's files under this path.
let darling = FileManager.default.fileExists(atPath: "/Volumes/SystemRoot")

var failures = 0
func check(_ ok: Bool, _ what: String) { if !ok { print("FAIL: \(what)"); failures += 1 } }
func summary<I: AppIntent>(_ type: I.Type) -> I.SummaryContent { I.parameterSummary }
func title<V: AnyIntentValue>(_ value: V) -> String { value.title.key }
func optional<V: AnyIntentValue>(_ value: V) -> Bool { value.isOptional }

let intent = Rotate()
check(intent.rotation == .right && intent.name == "none" && intent.copy && intent.scale == 1.5, "default values")
check(intent.note == nil && intent.file == nil, "an optional is nil until it is set")
check(intent.$rotation.defaultValue == .right && intent.$note.defaultValue == nil, "the default value itself")
check(title(intent.$note) == "Note", "title of a parameter")
check(optional(intent.$note) && !optional(intent.$name), "optional parameters")
check(intent.$name.inputOptions?.multiline == true, "input options")
check(intent.$name.inputOptions?.keyboardType == .asciiCapable, "the default keyboard")
check(intent.$copy.displayName?.true.key == "Yes", "texts for the values of a Bool")
check(intent.$scale.controlStyle == .slider, "control style")

intent.note = "a"
intent.pages = [Page(id: 1, name: "One")]
intent.rotation = .left
intent.name += "!"
check(intent.note == "a" && intent.rotation == .left && intent.name == "none!", "values that were set")
check(intent.pages.map { $0.name } == ["One"], "entities as a value")
intent.note = nil
check(intent.note == nil, "an optional is nil again")

let page = Page(id: 2, name: "Two")
page.number = 3
check(page.name == "Two" && page.number == 3 && page.rotation == nil, "values of properties")
check(title(page.$name) == "Name", "title of a property")
page.rotation = .left
check(page.rotation == .left, "an optional property")

page.made = Date(timeIntervalSince1970: 60)
page.text = AttributedString("styled")
check(page.made.timeIntervalSince1970 == 60 && String(page.text.characters) == "styled" && page.scan == nil,
      "dates, attributed text and files as properties")
check(title(page.$made) == "Made" && title(page.$text) == "Text" && title(page.$scan) == "Scan", "their titles")

let open = Open()
check(open.link?.absoluteString == "https://example.com/" && open.$link.defaultValue == open.link, "a URL by default")
check(open.text == nil && open.page == nil, "no attributed text and no entity yet")
open.text = AttributedString("a")
open.page = Page(id: 4, name: "Four")
check(open.text.map { String($0.characters) } == "a" && open.page?.name == "Four", "values that were set")
check(title(open.$text) == "Text" && title(open.$page) == "Page", "their titles as parameters")

let tag = Tag()
check(tag.count == 2 && tag.$count.controlStyle == .field && tag.times == nil, "whole numbers")
tag.times = 5
check(tag.times == 5, "an optional whole number")

// The content of a summary cannot be read back: this only checks that the summaries can be built.
_ = summary(Turn.self)
_ = summary(Flip.self)
_ = summary(Rotate.self)
_ = summary(Annotate.self)
_ = summary(Tag.self)
// Measured on macOS 26.7.3: https://github.com/cristim/darling/actions/runs/52049124150
check(AppIntentError.restartPerform != intent.$note.needsValueError(), "asking for a value is not restartPerform")
check(AppIntentError.Unrecoverable.notAllowed != AppIntentError.Unrecoverable.unknown, "errors that differ")

let sem = DispatchSemaphore(value: 0)
Task {
	do {
		var released = false
		var seen: Int?
		// Reading the parameter here is Darling's own choice: on macOS it aborts.
		tag.tag = Tagged(id: 1, watcher: Watcher {
			released = true
			if darling { seen = tag.tag?.id }
		})
		tag.tag = Tagged(id: 2)
		check(released, "the old value goes away")
		if darling { check(seen == 2, "Darling only: the new value can be read while the old one goes away") }

		_ = try await intent.perform()
		intent.pages = []
		do {
			_ = try await intent.perform()
			check(false, "an intent without pages")
		} catch {
			check(error is AppIntentError, "the error of an intent")
			// Not measured for an error with a dialog.
			if darling {
				check(error as? AppIntentError == intent.$pages.needsValueError(), "Darling only: it asks for a value")
				check(error as? AppIntentError != .restartPerform, "Darling only: it is not restartPerform")
			}
		}
		// Nobody can be asked: outside an intent that the system runs, and in Darling.
		check((try? await intent.$name.requestValue("Which name?")) == nil, "a request that nobody answers (not documented)")
	} catch {
		check(false, "threw \(error)")
	}
	sem.signal()
}
// On macOS a request may wait for an answer.
if sem.wait(timeout: .now() + 30) == .timedOut { check(false, "timed out, in a request that waits or a lock") }
print(darling ? "Darling-only checks ran" : "Darling-only checks skipped: not in Darling")
print(failures == 0 ? "PASSED" : "FAILED")
exit(failures == 0 ? 0 : 1)
