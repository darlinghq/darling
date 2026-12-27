// Copyright (C) 2026 Darling Developers
//
// AppIntents: a query by text and by properties, with its comparators and sorting options. No display needed.
//
// Build on macOS against Apple's SDK, then run the binary in Darling, so that it binds the framework's ABI:
//   swiftc -target x86_64-apple-macos14.0 -O -o appintents_queries appintents_queries.swift
import AppIntents
import Foundation

struct Note: AppEntity {
	static var typeDisplayRepresentation: TypeDisplayRepresentation = "Note"
	static var defaultQuery = NoteQuery()
	var id: Int
	@Property(title: "Title") var title: String
	@Property(title: "Author") var author: String?
	var displayRepresentation: DisplayRepresentation { DisplayRepresentation(title: "\(title)") }
	init(id: Int, title: String) {
		self.id = id
		self.title = title
	}
}

let notes = [Note(id: 1, title: "Bread"), Note(id: 2, title: "Milk"), Note(id: 3, title: "Bread and milk")]

enum Filter { case title(String), titlePart(String), author(String) }

struct NoteQuery: EntityStringQuery, EntityPropertyQuery {
	static var properties = QueryProperties {
		Property(\.$title) {
			EqualToComparator { Filter.title($0) }
			ContainsComparator { Filter.titlePart($0) }
		}
		Property(\.$author) {
			ContainsComparator { Filter.author($0) }
		}
	}
	static var sortingOptions = SortingOptions {
		SortableBy(\.$title)
		SortableBy(\.$author)
	}

	func entities(for identifiers: [Int]) async throws -> [Note] { notes.filter { identifiers.contains($0.id) } }
	func entities(matching string: String) async throws -> [Note] { notes.filter { $0.title.contains(string) } }
	func entities(matching comparators: [Filter], mode: ComparatorMode, sortedBy: [Sort<Note>], limit: Int?) async throws -> [Note] {
		let found = notes.filter { note in
			let results = comparators.map { filter -> Bool in
				switch filter {
				case .title(let text): return note.title == text
				case .titlePart(let text): return note.title.contains(text)
				case .author(let text): return note.author?.contains(text) == true
				}
			}
			return mode == .and ? !results.contains(false) : results.contains(true)
		}
		return Array(found.prefix(limit ?? found.count))
	}
}

var failures = 0
func check(_ ok: Bool, _ what: String) { if !ok { print("FAIL: \(what)"); failures += 1 } }
func byText<Q: EntityStringQuery>(_ query: Q, _ text: String) async throws -> Q.Result { try await query.entities(matching: text) }
func byProperties<Q: EntityPropertyQuery>(_ query: Q, _ filters: [Q.ComparatorMappingType], _ mode: EntityQueryComparatorMode,
                                          limit: Int? = nil) async throws -> Q.Result {
	try await query.entities(matching: filters, mode: mode, sortedBy: [], limit: limit)
}
func first<Q: EntityPropertyQuery>(_ query: Q) -> EntityQueryPropertyDeclaration<Q.Entity, Q.ComparatorMappingType> { Q.properties[0] }
func description<Q: EntityPropertyQuery>(_ query: Q) -> IntentDescription? { Q.findIntentDescription }

check(first(NoteQuery()) === NoteQuery.properties[0], "the properties are in order")
check(NoteQuery.properties[0] !== NoteQuery.properties[1], "properties that differ")
_ = NoteQuery.sortingOptions[1]
check(description(NoteQuery()) == nil, "no description by default")
check(EntityQueryComparatorMode.and != .or, "modes")
check(EntityQuerySort<Note>.Ordering.ascending != .descending, "orders")
// Both types are frozen, so applications contain the numbers, which the documentation does not give. The compiler takes
// them from the module: to check them, the test has to be compiled on a Mac, not only run there. That was done with
// macOS 26.7.3 and Swift 6.3.3, and it passed.
typealias Ordering = EntityQuerySort<Note>.Ordering
check(unsafeBitCast(EntityQueryComparatorMode.and, to: UInt8.self) == 0, "number of .and")
check(unsafeBitCast(EntityQueryComparatorMode.or, to: UInt8.self) == 1, "number of .or")
check(unsafeBitCast(Ordering.ascending, to: UInt8.self) == 0, "number of .ascending")
check(unsafeBitCast(Ordering.descending, to: UInt8.self) == 1, "number of .descending")

let sem = DispatchSemaphore(value: 0)
Task {
	do {
		let query = NoteQuery()
		let milk = try await byText(query, "ilk")
		check(milk.map { $0.id } == [2, 3], "by text")
		let both = try await byProperties(query, [.titlePart("Bread"), .titlePart("milk")], .and)
		check(both.map { $0.id } == [3], "all comparisons")
		let either = try await byProperties(query, [.title("Milk"), .titlePart("Bread")], .or, limit: 2)
		check(either.map { $0.id } == [1, 2], "one comparison, with a limit")
		let byAuthor = try await byProperties(query, [.author("A")], .and)
		check(byAuthor.isEmpty, "by an optional property")
	} catch {
		check(false, "threw \(error)")
	}
	sem.signal()
}
sem.wait()
print(failures == 0 ? "PASSED" : "FAILED")
exit(failures == 0 ? 0 : 1)
