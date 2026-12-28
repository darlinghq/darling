// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// AppIntents: the entity identifier that an NSUserActivity keeps. No display needed.

import AppIntents
import Foundation

struct Book: AppEntity {
	static let typeDisplayRepresentation: TypeDisplayRepresentation = "Book"
	static let defaultQuery = BookQuery()
	let id: String
	var displayRepresentation: DisplayRepresentation { "Book" }
}

struct BookQuery: EntityQuery {
	func entities(for identifiers: [String]) async throws -> [Book] { identifiers.map { Book(id: $0) } }
}

@main
struct Test {
	static func main() {
		var failures = 0
		func expect(_ ok: Bool, _ what: String) { if !ok { print("FAIL: \(what)"); failures += 1 } }

		let activity = NSUserActivity(activityType: "org.darlinghq.test")
		let identifier = EntityIdentifier(for: Book.self, identifier: "one")
		expect(activity.appEntityIdentifier == nil, "nil at first")
		activity.appEntityIdentifier = identifier
		expect(activity.appEntityIdentifier == identifier, "the identifier that was set")
		let other = NSUserActivity(activityType: "org.darlinghq.test")
		expect(other.appEntityIdentifier == nil, "not shared with a second activity")
		activity.appEntityIdentifier = nil
		expect(activity.appEntityIdentifier == nil, "nil after nil")

		if failures == 0 { print("PASS appintents_useractivity") }
		exit(failures == 0 ? 0 : 1)
	}
}
