// Copyright (C) 2026 Darling Developers
//
// The view modifiers that AppIntents adds to SwiftUI: they return the view as it is, and AppEntityVisualState is a set
// of its six states. Compiled with -enable-cross-import-overlays, which imports _AppIntents_SwiftUI.
// With the argument "catalyst" it also checks that it is a Mac Catalyst process.
// Not compared with macOS: the macOS 26.5 SDK does not have the modifiers.
import AppIntents
import Darwin
import Foundation
import SwiftUI

struct Note: AppEntity {
	static var typeDisplayRepresentation: TypeDisplayRepresentation = "Note"
	static var defaultQuery = NoteQuery()
	var id: String
	var displayRepresentation: DisplayRepresentation { "A note" }
}

struct NoteQuery: EntityQuery {
	func entities(for identifiers: [String]) async throws -> [Note] { identifiers.map { Note(id: $0) } }
}

@main
struct Main {
	@MainActor static var failures = 0
	@MainActor static func check(_ ok: Bool, _ what: String) {
		print(ok ? "ok: \(what)" : "FAIL: \(what)")
		if !ok { failures += 1 }
	}

	@MainActor static func size(_ view: some View) -> CGSize {
		var size = CGSize.zero
		ImageRenderer(content: view).render { rendered, _ in size = rendered }
		return size
	}

	@MainActor static func unchanged<Plain: View>(_ view: some View, _ plain: Plain, _ what: String) {
		check(type(of: view) == Plain.self && size(view) == size(plain), what)
	}

	@MainActor static func main() {
		let identifier = EntityIdentifier(for: Note.self, identifier: "1")
		let view = Color.red.frame(width: 30, height: 20)
		check(size(view) == CGSize(width: 30, height: 20), "the plain view")
		unchanged(view.appEntityIdentifier(identifier), view, "an identifier")
		unchanged(view.appEntityIdentifier(nil), view, "no identifier")
		unchanged(view.appEntityIdentifier(forSelectionType: String.self) {
			EntityIdentifier(for: Note.self, identifier: $0)
		}, view, "identifiers for a selection")
		unchanged(view.appEntity(Note(id: "1"), state: []), view, "an entity")
		unchanged(view.appEntity(entityType: Note.self, identifier: "1", state: AppEntityVisualState(isSelected: true)),
			view, "a type and an identifier")

		if CommandLine.arguments.contains("catalyst") {
			let images = (0..<_dyld_image_count()).compactMap { _dyld_get_image_name($0).map { String(cString: $0) } }
			let swiftUI = images.filter { $0.hasSuffix("/SwiftUI") }
			check(swiftUI.count == 1 && swiftUI[0].contains("/System/iOSSupport/"), "SwiftUI for Mac Catalyst: \(swiftUI)")
		}

		let states = [AppEntityVisualState(isSelected: true), AppEntityVisualState(isHighlighted: true),
			AppEntityVisualState(isFocused: true), AppEntityVisualState(isDisabled: true),
			AppEntityVisualState(isEditing: true), AppEntityVisualState(isPrimary: true)]
		let all = AppEntityVisualState(isSelected: true, isHighlighted: true, isFocused: true, isDisabled: true,
			isEditing: true, isPrimary: true)
		check(AppEntityVisualState().isEmpty && AppEntityVisualState() == [], "the empty state")
		check(states.allSatisfy { !$0.isEmpty && all.contains($0) }, "all states contain each state")
		check(states.reduce(into: []) { $0.formUnion($1) } == all, "the union of the six states")
		check(states.indices.allSatisfy { a in states.indices.allSatisfy { a == $0 || states[a].isDisjoint(with: states[$0]) } },
			"the states are different")
		check(all.subtracting(states[0]) == AppEntityVisualState(isHighlighted: true, isFocused: true, isDisabled: true,
			isEditing: true, isPrimary: true), "all but the selected state")
		print(failures == 0 ? "PASS" : "FAILED: \(failures)")
		exit(failures == 0 ? 0 : 1)
	}
}
