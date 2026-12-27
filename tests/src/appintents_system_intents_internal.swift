// Copyright (C) 2026 Darling Developers
//
// AppIntents: what is known only from the names that applications import: the intents that create, close, file,
// favorite and change a setting, the hint of a result, the components of a representation, and the kind and source of
// a run. For Darling only: Apple's public SDK refuses to compile this. No display needed.
import AppIntents
import Foundation

struct Note: AppEntity {
	static var typeDisplayRepresentation: TypeDisplayRepresentation = "Note"
	static var defaultQuery = NoteQuery()
	var id: Int
	var displayRepresentation: DisplayRepresentation { "A note" }
}

struct NoteQuery: EntityQuery {
	func entities(for identifiers: [Int]) async throws -> [Note] { identifiers.map { Note(id: $0) } }
}

enum Setting: String, AppEnum {
	case pins
	static var typeDisplayRepresentation: TypeDisplayRepresentation = "Setting"
	static var caseDisplayRepresentations: [Setting: DisplayRepresentation] = [.pins: "Pins"]
}

struct CreateNote: CreateIntent {
	typealias Entity = Note
	static var title: LocalizedStringResource = "Create Note"
	@Parameter(title: "Name") var name: String?
	func perform() async throws -> some IntentResult { .result() }
}

struct MakeNote: _CreateIntent {
	typealias Entity = Note
	static var title: LocalizedStringResource = "Make Note"
	func perform() async throws -> some IntentResult & ReturnsValue<Note> { .result(value: Note(id: 9)) }
}

struct CloseNote: CloseIntent {
	static var title: LocalizedStringResource = "Close Note"
	@Parameter(title: "Note") var target: Note
	func perform() async throws -> some IntentResult { .result() }
}

struct MoveNotes: PutInContainerIntent {
	static var title: LocalizedStringResource = "Move Notes"
	@Parameter(title: "Notes") var entities: [Note]
	@Parameter(title: "Into") var container: Note
	func perform() async throws -> some IntentResult { .result() }
}

struct FavoriteNotes: FavoriteIntent {
	static var title: LocalizedStringResource = "Favorite Notes"
	@Parameter(title: "Notes") var entities: [Note]
	@Parameter(title: "Operation") var operation: FavoriteOperation
	func perform() async throws -> some IntentResult { .result() }
}

struct ChangeSetting: ChangeBinarySettingIntent {
	static var title: LocalizedStringResource = "Change Setting"
	@Parameter(title: "Setting") var setting: Setting
	@Parameter(title: "Operation") var changeOperation: ChangeOperation
	func perform() async throws -> some IntentResult { .result() }
}

var failures = 0
func check(_ ok: Bool, _ what: String) { if !ok { print("FAIL: \(what)"); failures += 1 } }
func name<I: CreateIntent>(_ intent: I) -> String? { intent.name }
func made<I: _CreateIntent>(_ intent: I) async throws -> Any? { try await intent.perform().value }
func retarget<I: CloseIntent>(_ intent: inout I, _ value: I.Value) { intent.target = value }
func file<I: PutInContainerIntent>(_ intent: inout I, _ entities: [I.Entity], into: I.Container) {
	intent.entities = entities
	intent.container = into
}
func operation<I: FavoriteIntent>(_ intent: I) -> (Int, FavoriteOperation) { (intent.entities.count, intent.operation) }
func change<I: ChangeBinarySettingIntent>(_ intent: inout I, _ operation: ChangeOperation) { intent.changeOperation = operation }

let create = CreateNote()
create.name = "Groceries"
check(name(create) == "Groceries", "the name of the new entity")
var close = CloseNote()
retarget(&close, Note(id: 2))
check(close.target.id == 2, "the item to close")
var move = MoveNotes()
file(&move, [Note(id: 1), Note(id: 2)], into: Note(id: 3))
check(move.entities.count == 2 && move.container.id == 3, "the entities and their container")
let favorite = FavoriteNotes()
favorite.entities = [Note(id: 1)]
favorite.operation = .remove
check(operation(favorite) == (1, .remove), "the favorites and the operation")
var setting = ChangeSetting()
change(&setting, .toggle)
check(setting.changeOperation == .toggle, "the operation on a setting")

check(FavoriteOperation.allCases.contains(.add) && FavoriteOperation.allCases.contains(.remove), "favorite operations")
check([ChangeOperation.enable, .disable, .toggle].allSatisfy { ChangeOperation.allCases.contains($0) }, "change operations")
check(FavoriteOperation(rawValue: FavoriteOperation.add.rawValue) == .add, "a raw value of a favorite operation")
check(ChangeOperation(rawValue: ChangeOperation.enable.rawValue) == .enable, "a raw value of a change operation")

let hinted: IntentResultContainer<Int, Never, Never, Never> = .result(value: 7, opensIntent: CloseNote(), hint: .disable)
check(hinted.value == 7 && hinted.dialog == nil, "a value, an intent to open and a hint")
var parts: DisplayRepresentation.Components = .text
check(!parts.contains(.image), "the text alone")
parts.insert(.image)
check(parts == [.text, .image], "both components")
func isShortcut(_ kind: IntentSystemContext.Kind?) -> Bool { kind == .userShortcut }
check(!isShortcut(CloseNote().systemContext.kind), "no kind of run is known")
check(IntentSystemContext.Source.actionButton != .shortcuts, "the sources")

let sem = DispatchSemaphore(value: 0)
Task {
	do {
		let note = try await made(MakeNote())
		check((note as? Note)?.id == 9, "the entity that was created")
	} catch {
		check(false, "threw \(error)")
	}
	sem.signal()
}
if sem.wait(timeout: .now() + 30) == .timedOut { check(false, "timed out") }

print(failures == 0 ? "PASSED" : "FAILED")
exit(failures == 0 ? 0 : 1)
