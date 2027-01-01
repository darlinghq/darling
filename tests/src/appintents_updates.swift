// Copyright (C) 2026 Darling Developers
//
// AppIntents: parts of a view that show entities, the entity of a user activity, entities that an intent changes, and
// parameters and properties without a title. No display needed.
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
	func suggestedEntities() async throws -> [Note] { [Note(id: 1)] }
}

struct Note: _IntentUpdatableAppEntity {
	static let typeDisplayRepresentation: TypeDisplayRepresentation = "Note"
	static let defaultQuery = NoteQuery()
	static var updateIntent: ChangeNotes.Type { ChangeNotes.self }
	var displayRepresentation: DisplayRepresentation { "Note" }
	var id: Int
	@Property() var changed: Date?
	@Property() var text: AttributedString?
	@Property() var file: IntentFile?
	init(id: Int) { self.id = id }
}

struct ChangeNotes: _EntityUpdatingIntent, ForegroundContinuableIntent {
	static let title: LocalizedStringResource = "Change"
	@Parameter(title: "Notes", optionsProvider: NoteQuery()) var target: [Note]
	@Parameter(description: "When") var date: Date?
	@Parameter(default: Date(timeIntervalSince1970: 5), kind: .dateTime) var start: Date
	@Parameter(description: "Text") var text: AttributedString?
	func perform() async throws -> some IntentResult { .result() }
}

/// The intent that an entity names, found through the protocol.
func updater<E: _IntentUpdatableAppEntity>(of entity: E) -> any AppIntent.Type { E.updateIntent }
func setTarget<I: _EntityUpdatingIntent>(_ intent: inout I, _ target: I.Target) { intent.target = target }

@main
struct Test {
	static func main() {
		let note = Note(id: 7)
		let rect = CGRect(x: 1, y: 2, width: 3, height: 4)
		let inner = AppEntityUIElement(note, bounds: rect)
		check(inner.identifier == EntityIdentifier(for: note) && inner.bounds == rect && inner.subelements.isEmpty, "part")
		let outer = AppEntityUIElement(identifier: EntityIdentifier(for: note), bounds: .zero, state: .init(isSelected: true),
		                               subelements: [inner])
		check(outer.subelements.count == 1 && outer.subelements[0].bounds == rect, "part of a part")
		typealias Request = AppEntityUIElementsContext.ElementsRequest
		let requests: Set<Request> = [.visible(rect: rect), .visible(rect: rect), .visible(rect: .zero), .selected, .selected]
		check(requests.count == 3 && requests.contains(.selected) && requests.contains(.visible(rect: rect)), "requests")
		// The same rectangle, given from its other corner
		let flipped = CGRect(x: 4, y: 6, width: -3, height: -4)
		check(flipped == rect && requests.contains(.visible(rect: flipped)), "a flipped rectangle")
		check(outer.state.isSelected && !inner.state.isSelected, "state")

		let activity = NSUserActivity(activityType: "org.darlinghq.test")
		check(activity.appEntityIdentifier == nil, "a new activity has no entity")
		activity.appEntityIdentifier = EntityIdentifier(for: note)
		check(activity.appEntityIdentifier == EntityIdentifier(for: note), "the entity of an activity")
		activity.appEntityIdentifier = nil
		check(activity.appEntityIdentifier == nil, "no entity again")

		check(updater(of: note) == ChangeNotes.self, "the intent that changes a note")
		var change = ChangeNotes()
		check(change.start == Date(timeIntervalSince1970: 5) && change.date == nil && change.text == nil, "parameters")
		setTarget(&change, [note])
		check(change.target.map(\.id) == [7], "target")
		note.changed = Date(timeIntervalSince1970: 9)
		note.text = AttributedString("t")
		check(note.changed == Date(timeIntervalSince1970: 9) && note.text == AttributedString("t") && note.file == nil,
		      "properties")
		let error = change.needsToContinueInForegroundError("Go on?", requestConfirmation: true)
		check(String(localized: error.localizedStringResource) == "Go on?", "the dialog of the error")
		print("PASS: appintents_updates")
	}
}
