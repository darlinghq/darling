// Copyright (C) 2026 Darling Developers
//
// AppIntents: searching in an application. No display needed.
//
// Build on macOS against Apple's SDK, then run the binary in Darling, so that it binds the framework's ABI:
//   swiftc -target x86_64-apple-macos15.0 -O -o appintents_search appintents_search.swift
import AppIntents
import Foundation

// The example of the documentation of ShowInAppSearchResultsIntent, without its dependency.
struct MySearchIntent: ShowInAppSearchResultsIntent {
	static let title: LocalizedStringResource = "Search my entities."
	static let searchScopes: [StringSearchScope] = [.general]
	@Parameter var criteria: StringSearchCriteria
	func perform() async throws -> some IntentResult {
		_ = criteria.term
		return .result()
	}
}

struct Search: ShowInAppSearchResultsIntent {
	static var title: LocalizedStringResource = "Search"
	static var searchScopes: [StringSearchScope] = [.general]
	@Parameter(title: "Criteria") var criteria: StringSearchCriteria
	func perform() async throws -> some IntentResult { .result() }
}

var failures = 0
func check(_ ok: Bool, _ what: String) { if !ok { print("FAIL: \(what)"); failures += 1 } }
func search<I: ShowInAppSearchResultsIntent>(_ intent: inout I, _ criteria: I.Criteria) { intent.criteria = criteria }
func inFront<I: AppIntent>(_ type: I.Type) -> Bool { I.openAppWhenRun }

var intent = Search()
search(&intent, StringSearchCriteria(term: "milk"))
check(intent.criteria.term == "milk", "the term")
check(intent.criteria == StringSearchCriteria(term: "milk"), "equal criteria")
check(intent.criteria != StringSearchCriteria(term: "bread"), "different criteria")
check(Search.searchScopes == [.general], "the scopes")
check(inFront(Search.self), "a search needs the application in front")
var example = MySearchIntent()
search(&example, StringSearchCriteria(term: "eggs"))
check(example.criteria.term == "eggs" && MySearchIntent.searchScopes == [.general], "the documented example")

print(failures == 0 ? "PASSED" : "FAILED")
exit(failures == 0 ? 0 : 1)
