// Copyright (C) 2026 Darling Developers
//
// AppIntents: focus filters. An intent can be one, and its context keeps what it was given. No display needed.
import AppIntents
import Foundation

func check(_ ok: Bool, _ what: String) {
	if !ok {
		print("FAIL: \(what)")
		exit(1)
	}
}

struct WorkFilter: SetFocusFilterIntent {
	static let title: LocalizedStringResource = "Work"
	@Parameter(title: "Account") var account: String?
	var displayRepresentation: DisplayRepresentation { DisplayRepresentation(stringLiteral: account ?? "All") }
	var appContext: FocusFilterAppContext {
		FocusFilterAppContext(notificationFilterPredicate: account.map { NSPredicate(format: "SELF == %@", $0) })
	}
	func perform() async throws -> some IntentResult { .result() }
}

struct HomeFilter: SetFocusFilterIntent {
	static let title: LocalizedStringResource = "Home"
	static func suggestedFocusFilters(for context: FocusFilterSuggestionContext) async -> [HomeFilter] { [HomeFilter()] }
	var displayRepresentation: DisplayRepresentation { "Home" }
	func perform() async throws -> some IntentResult { .result() }
}

/// Asks for suggestions through the protocol, as the system does.
func suggestions<F: SetFocusFilterIntent>(_ type: F.Type) async -> Int {
	// The context has no public initializer. It has no members either, so nothing is made up here.
	await F.suggestedFocusFilters(for: unsafeBitCast((), to: FocusFilterSuggestionContext.self)).count
}

func context(_ filter: some SetFocusFilterIntent) -> FocusFilterAppContext { filter.appContext }

@main
struct Test {
	static func main() async {
		let filter = WorkFilter()
		check(context(filter).notificationFilterPredicate == nil, "no filter without an account")
		filter.account = "me"
		let predicate = context(filter).notificationFilterPredicate
		check(predicate?.evaluate(with: "me") == true && predicate?.evaluate(with: "you") == false, "filter")
		check(String(localized: filter.displayRepresentation.title) == "me", "text")
		check(FocusFilterAppContext().targetContentIdentifierPrefix == nil, "no prefix")
		let both = FocusFilterAppContext(notificationFilterPredicate: predicate, targetContentIdentifierPrefix: "work")
		check(both.targetContentIdentifierPrefix == "work" && both.notificationFilterPredicate === predicate, "prefix")
		let counts = (await suggestions(WorkFilter.self), await suggestions(HomeFilter.self))
		check(counts == (0, 1), "suggestions: \(counts)")
		check(context(HomeFilter()).notificationFilterPredicate == nil, "context of a filter that has none")
		print("PASS: appintents_focus")
	}
}
