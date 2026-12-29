// Copyright (C) 2026 Darling Developers
//
// AppIntents: an app entity, its query and EntityIdentifier, with the defaults the framework gives. No display needed.
//
// Build on macOS against Apple's SDK, then run the binary in Darling, so that it binds the framework's ABI:
//   swiftc -target x86_64-apple-macos14.0 -O -o appintents_entity_identifier appintents_entity_identifier.swift
import AppIntents
import Foundation

struct Note: AppEntity {
	static var typeDisplayRepresentation: TypeDisplayRepresentation = "Note"
	static var defaultQuery = NoteQuery()
	var id: String
	var displayRepresentation: DisplayRepresentation { DisplayRepresentation(title: "A note") }
}

struct NoteQuery: EntityQuery {
	func entities(for identifiers: [String]) async throws -> [Note] {
		identifiers.filter { $0 != "gone" }.map { Note(id: $0) }
	}
}

struct Page: AppEntity {
	static var typeDisplayRepresentation: TypeDisplayRepresentation = "Page"
	static var defaultQuery = PageQuery()
	var id: Int
	var displayRepresentation: DisplayRepresentation { "A page" }
}

struct PageQuery: EntityQuery {
	func entities(for identifiers: [Int]) async throws -> [Page] { identifiers.map { Page(id: $0) } }
	func suggestedEntities() async throws -> [Page] { [Page(id: 1)] }
}

// Unchecked, for a Foundation whose UUID is not declared Sendable.
struct Photo: AppEntity, @unchecked Sendable {
	static var typeDisplayRepresentation: TypeDisplayRepresentation = "Photo"
	static var defaultQuery = PhotoQuery()
	var id: UUID
	var displayRepresentation: DisplayRepresentation { "A photo" }
}

struct PhotoQuery: EntityQuery {
	func entities(for identifiers: [UUID]) async throws -> [Photo] { identifiers.map { Photo(id: $0) } }
}

struct Size: AppEntity {
	static var typeDisplayRepresentation: TypeDisplayRepresentation = "Size"
	static var defaultQuery = SizeQuery()
	var id: Float
	var displayRepresentation: DisplayRepresentation { "A size" }
}

struct SizeQuery: EntityQuery {
	func entities(for identifiers: [Float]) async throws -> [Size] { identifiers.map { Size(id: $0) } }
}

var failures = 0
func check(_ ok: Bool, _ what: String) { if !ok { print("FAIL: \(what)"); failures += 1 } }

let first = EntityIdentifier(for: Note.self, identifier: "a")
check(first.identifier == "a", "string identifier")
check(first.entityType == Note.self, "entity type")
check(first == EntityIdentifier(for: Note.self, identifier: "a"), "equal for the same type and identifier")
check(first != EntityIdentifier(for: Note.self, identifier: "b"), "differs by identifier")
check(EntityIdentifier(for: Page.self, identifier: 7).identifier == "7", "integer identifier")
check(EntityIdentifier(for: Note.self, identifier: "7") != EntityIdentifier(for: Page.self, identifier: 7), "differs by type")
check(Set([first, EntityIdentifier(for: Note.self, identifier: "a")]).count == 1, "hashes alike")
check(first.hashValue == EntityIdentifier(for: Note.self, identifier: "a").hashValue, "equal hash values")
check(Set([first, EntityIdentifier(for: Note.self, identifier: "b"), EntityIdentifier(for: Page.self, identifier: 7)]).count == 3,
	"a set keeps identifiers that differ")
check(EntityIdentifier(for: Note(id: "a")) == first, "identifier of an entity")

func readsBack<ID: EntityIdentifierConvertible & Equatable>(_ id: ID) -> Bool {
	ID.entityIdentifier(for: id.entityIdentifierString) == id
}
let uuid = UUID()
check(readsBack("a string") && readsBack(""), "String reads back")
check(readsBack(0) && readsBack(Int.min) && readsBack(Int.max), "Int reads back")
check(readsBack(uuid), "UUID reads back")
check(readsBack(Float(1.5)) && readsBack(Float(0.1)) && readsBack(-Float.greatestFiniteMagnitude), "Float reads back")
check(Int.entityIdentifier(for: "x") == nil, "no Int in the string")
check(UUID.entityIdentifier(for: "x") == nil, "no UUID in the string")
check(Float.entityIdentifier(for: "x") == nil, "no Float in the string")
check(EntityIdentifier(for: Photo.self, identifier: uuid).identifier == uuid.entityIdentifierString, "UUID identifier")
check(EntityIdentifier(for: Size.self, identifier: 1.5).identifier == Float(1.5).entityIdentifierString, "Float identifier")

// The text itself is not documented.
check(!first.description.isEmpty, "description")
check(first.description == EntityIdentifier(for: Note.self, identifier: "a").description, "same description")

let limit = EntityIdentifier.valueMaximumLength
check(limit == 4096, "maximum length")
let longest = String(repeating: "a", count: limit)
check(EntityIdentifier(for: Note.self, identifier: longest).identifier == longest, "the maximum length is kept")
// The documentation says that a longer one is truncated. macOS 26.7.3 keeps it whole.
let longer = EntityIdentifier(for: Note.self, identifier: longest + "\u{e9}b")
check(longer.identifier == longest + "\u{e9}b", "a longer identifier is kept whole")
check(EntityIdentifier(for: Note(id: longest + "b")).identifier == longest + "b", "a longer entity identifier is kept whole")
check(longer != EntityIdentifier(for: Note.self, identifier: longest + "\u{e9}c"), "differs after the maximum length")

func query<E: AppEntity>(_ type: E.Type) -> E.DefaultQuery { E.defaultQuery }

let sem = DispatchSemaphore(value: 0)
Task {
	do {
		let notes = try await query(Note.self).entities(for: ["a", "gone"])
		check(notes.map { $0.id } == ["a"], "entities(for:)")
		let pages = try await query(Page.self).suggestedEntities()
		check(pages.map { $0.id } == [1], "suggestedEntities()")
	} catch {
		check(false, "a query threw")
	}
	sem.signal()
}
sem.wait()
print(failures == 0 ? "PASSED" : "FAILED")
exit(failures == 0 ? 0 : 1)
