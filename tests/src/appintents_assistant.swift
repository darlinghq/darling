// Copyright (C) 2026 Darling Developers
//
// AppIntents: the documented protocols for an assistant. An application adopts them with macros; adopting them directly
// shows the inheritance. What is not documented is in appintents_assistant_internal.swift. No display needed.
//
// Build on macOS against Apple's SDK, then run the binary in Darling, so that it binds the framework's ABI:
//   swiftc -target x86_64-apple-macos15.0 -O -o appintents_assistant appintents_assistant.swift
// Passes on macOS 26.7.3: https://github.com/cristim/darling/actions/runs/51994315170
import AppIntents
import Foundation

struct Photo: AssistantSchemaEntity {
	static var typeDisplayRepresentation: TypeDisplayRepresentation = "Photo"
	static var defaultQuery = PhotoQuery()
	static var isAssistantOnly: Bool { true }
	var id: Int
	var displayRepresentation: DisplayRepresentation { "A photo" }
}

struct PhotoQuery: EntityQuery {
	func entities(for identifiers: [Int]) async throws -> [Photo] { identifiers.map { Photo(id: $0) } }
}

enum Filter: String, AssistantSchemaEnum {
	case warm, cold
	static var typeDisplayRepresentation: TypeDisplayRepresentation = "Filter"
	static var caseDisplayRepresentations: [Filter: DisplayRepresentation] = [.warm: "Warm", .cold: "Cold"]
	static var isAssistantOnly: Bool { false }
}

struct ApplyFilter: AssistantSchemaIntent {
	static var title: LocalizedStringResource = "Apply Filter"
	static var isAssistantOnly: Bool { true }
	@Parameter(title: "Photo") var photo: Photo
	@Parameter(title: "Filter") var filter: Filter
	func perform() async throws -> some IntentResult & ReturnsValue<Photo> { .result(value: photo) }
}

var failures = 0
func check(_ ok: Bool, _ what: String) { if !ok { print("FAIL: \(what)"); failures += 1 } }
func title<I: AssistantIntent>(_ type: I.Type) -> String { I.title.key }
func identifier<E: AssistantEntity>(_ entity: E) -> E.ID { entity.id }
func count<E: AssistantEnum>(_ type: E.Type) -> Int { E.allCases.count }
func reserved<I: AssistantSchemaIntent>(_ type: I.Type) -> Bool { I.isAssistantOnly }
func reserved<E: AssistantSchemaEntity>(_ type: E.Type) -> Bool { E.isAssistantOnly }
func reserved<E: AssistantSchemaEnum>(_ type: E.Type) -> Bool { E.isAssistantOnly }

check(title(ApplyFilter.self) == "Apply Filter", "an intent")
check(identifier(Photo(id: 3)) == 3, "an entity")
check(count(Filter.self) == 2, "an enum")
check(reserved(ApplyFilter.self) && reserved(Photo.self) && !reserved(Filter.self), "what is only for an assistant")

let sem = DispatchSemaphore(value: 0)
Task {
	do {
		let intent = ApplyFilter()
		intent.photo = Photo(id: 4)
		intent.filter = .cold
		check(try await intent.perform().value?.id == 4 && intent.filter == .cold, "performing the intent")
	} catch {
		check(false, "threw \(error)")
	}
	sem.signal()
}
if sem.wait(timeout: .now() + 30) == .timedOut { check(false, "timed out") }
print(failures == 0 ? "PASSED" : "FAILED")
exit(failures == 0 ? 0 : 1)
