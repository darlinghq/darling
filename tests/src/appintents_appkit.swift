// Copyright (C) 2026 Darling Developers
//
// AppIntents with AppKit: NSView keeps the identifier of the entity that it shows. It makes views but no window.
//
// For Darling only: the SDK of macOS 26 does not have the property, so this does not compile on a Mac
// (https://github.com/cristim/darling/actions/runs/51994315170). Build it against Darling's modules, with
// -Xfrontend -enable-cross-import-overlays.
import AppIntents
import AppKit

struct Note: AppEntity {
	static var typeDisplayRepresentation: TypeDisplayRepresentation = "Note"
	static var defaultQuery = NoteQuery()
	var id: String
	var displayRepresentation: DisplayRepresentation { "A note" }
}

struct NoteQuery: EntityQuery {
	func entities(for identifiers: [String]) async throws -> [Note] { identifiers.map { Note(id: $0) } }
}

final class NoteView: NSView {}

var failures = 0
func check(_ ok: Bool, _ what: String) { if !ok { print("FAIL: \(what)"); failures += 1 } }
@inline(never) func change(_ identifier: inout EntityIdentifier?, _ value: EntityIdentifier?) { identifier = value }
func note(_ id: String) -> EntityIdentifier { EntityIdentifier(for: Note.self, identifier: id) }

func bytesInUse() -> Int {
	var statistics = malloc_statistics_t()
	malloc_zone_statistics(nil, &statistics)
	return Int(statistics.size_in_use)
}

// How much memory is still in use after many views were made, with or without an identifier of 4096 characters. The
// views go away unless they are kept until the memory was measured.
@MainActor func growth(views: Int, identifiers: Bool, kept: Bool = false) -> Int {
	var all: [NSView] = []
	all.reserveCapacity(views)
	let before = bytesInUse()
	for number in 0..<views {
		autoreleasepool {
			let view = NSView(frame: .zero)
			if identifiers { view.appEntityIdentifier = note(String(number) + String(repeating: "x", count: 4080)) }
			if kept { all.append(view) }
		}
	}
	return withExtendedLifetime(all) { bytesInUse() - before }
}

@MainActor func run() {
	let first = NSView(frame: .zero), second = NoteView(frame: .zero)
	check(first.appEntityIdentifier == nil, "a new view has none")
	first.appEntityIdentifier = note("a")
	check(first.appEntityIdentifier == note("a"), "it is kept")
	check(second.appEntityIdentifier == nil, "another view has none")
	second.appEntityIdentifier = EntityIdentifier(for: Note(id: "b"))
	check(first.appEntityIdentifier?.identifier == "a" && second.appEntityIdentifier?.identifier == "b", "two views")
	check(second.appEntityIdentifier?.entityType == Note.self, "the type of the entity")
	first.appEntityIdentifier = note("c")
	check(first.appEntityIdentifier == note("c") && second.appEntityIdentifier == note("b"), "replaced in one view")
	change(&first.appEntityIdentifier, note("d"))
	check(first.appEntityIdentifier == note("d"), "changed in place")
	first.appEntityIdentifier = nil
	check(first.appEntityIdentifier == nil && second.appEntityIdentifier == note("b"), "cleared in one view")

	weak var gone: NSView?
	autoreleasepool {
		let view = NSView(frame: .zero)
		view.appEntityIdentifier = note("e")
		gone = view
	}
	check(gone == nil, "the view goes away")
	// Views without an identifier show what a view itself leaves behind. Kept identifiers would take 8 MB more.
	_ = growth(views: 100, identifiers: true)
	let without = growth(views: 2000, identifiers: false), with = growth(views: 2000, identifiers: true)
	let kept = growth(views: 2000, identifiers: true, kept: true)
	let bare = growth(views: 2000, identifiers: false, kept: true)
	check(kept - bare > 4_000_000, "kept identifiers can be measured: \(kept) bytes, \(bare) for the views alone")
	check(with - without < 4_000_000, "the identifier goes away with the view: \(with) bytes, \(without) without")
}

MainActor.assumeIsolated { run() }
print(failures == 0 ? "PASSED" : "FAILED")
exit(failures == 0 ? 0 : 1)
