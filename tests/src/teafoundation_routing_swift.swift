// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Guest test for the URL routing of TeaFoundation. The framework has no public documentation, so this checks what
// Darling decided.

import Foundation
import TeaFoundation

var failures = 0

func expect(_ condition: Bool, _ what: String) {
	if !condition {
		print("FAIL \(what)")
		failures += 1
	}
}

var log: [String] = []

struct Handler: URLHandlerType {
	let name: String
	let answer: Bool
	let patterns: [URLHandlerPattern]

	func handleURL(for context: URLHandlerContext<Int>) -> Bool {
		log.append("\(name) \(context.clientContext) \(context.match.values["id"] ?? "-") \(context.match.values["q"] ?? "-")")
		return answer
	}
}

struct Processor: URLHandlerProcessorType {
	let name: String
	let patterns: [URLHandlerPattern]

	func processURL(for context: URLHandlerContext<Int>) {
		log.append("\(name) \(context.match.url.absoluteString)")
	}
}

func pattern(_ host: String?, _ path: String?, fragment: String? = nil, params: [URLHandlerPattern.Param] = []) -> URLHandlerPattern {
	URLHandlerPattern(scheme: "app", host: host, path: path, fragment: fragment, params: params, conditions: [:])
}

/// What the manager answers and who was called.
func handle(_ manager: URLHandlerManager<Int>, _ url: String) -> (Bool, [String]) {
	log = []
	let handled = manager.handle(url: URL(string: url)!, context: 7)
	return (handled, log)
}

func only(_ pattern: URLHandlerPattern) -> URLHandlerManager<Int> {
	let manager = URLHandlerManager<Int>()
	manager.add(handler: Handler(name: "h", answer: true, patterns: [pattern]))
	return manager
}

func matches(_ pattern: URLHandlerPattern, _ url: String) -> Bool {
	handle(only(pattern), url).0
}

let manager = URLHandlerManager<Int>()
expect(handle(manager, "app://a") == (false, []), "no handler")
manager.add(handler: Handler(name: "first", answer: false, patterns: [pattern("item", ":id")]))
manager.add(handler: Handler(name: "second", answer: true, patterns: [pattern("other", nil), pattern("item", nil)]))
manager.add(handler: Handler(name: "third", answer: true, patterns: [pattern(nil, nil)]))
manager.add(processor: Processor(name: "one", patterns: [pattern("item", nil)]))
manager.add(processor: Processor(name: "two", patterns: [pattern("item", nil)]))
expect(handle(manager, "app://item/5") == (true, ["one app://item/5", "two app://item/5", "first 7 5 -", "second 7 - -"]),
	"order: \(log)")
expect(handle(manager, "app://else") == (true, ["third 7 - -"]), "the last one: \(log)")
expect(handle(manager, "web://item/5") == (false, []), "no match")

let twice = URLHandlerManager<Int>()
let again = Handler(name: "again", answer: false, patterns: [pattern(nil, nil)])
twice.add(handler: again)
twice.add(handler: again)
expect(handle(twice, "app://x") == (false, ["again 7 - -", "again 7 - -"]), "added twice: \(log)")

expect(matches(pattern("Item", nil), "APP://iTEM"), "case of scheme and host")
expect(!matches(pattern("item", nil), "app://items"), "another host")
expect(matches(URLHandlerPattern(scheme: "app", host: nil, path: nil, fragment: nil), "app:anything"), "the short initializer")
expect(matches(pattern("h", "/a/b"), "app://h/a/b/") && !matches(pattern("h", "/a/b"), "app://h/a/B"), "path")
expect(!matches(pattern("h", "/a/b"), "app://h/a") && !matches(pattern("h", "/a"), "app://h/a/b"), "number of parts")
expect(matches(pattern("h", "/a/*"), "app://h/a") && matches(pattern("h", "/a/*"), "app://h/a/b/c"), "rest")
expect(!matches(pattern("h", "/a/*"), "app://h/b/c"), "rest after another part")
expect(matches(pattern("h", ""), "app://h") && !matches(pattern("h", ""), "app://h/a"), "empty path")
expect(handle(only(pattern("h", "/:id")), "app://h/a%2Fb%20c").1 == ["h 7 a/b c -"], "decoded value: \(log)")
expect(matches(pattern("h", nil, fragment: "f"), "app://h#f") && !matches(pattern("h", nil, fragment: "f"), "app://h#g")
	&& !matches(pattern("h", nil, fragment: "f"), "app://h"), "fragment")
expect(handle(only(pattern("h", "/:id")), "app://h/%FF").1 == ["h 7 %FF -"], "a part that cannot be decoded: \(log)")
let query = only(pattern("h", nil, params: [.optionalExists("q")]))
expect(handle(query, "app://h?x=1&q=two%20words").1 == ["h 7 - two words"], "query: \(log)")
expect(handle(query, "app://h?x=1") == (true, ["h 7 - -"]), "query item that is not there: \(log)")

// A handler may add another one while it runs.
final class Adding: URLHandlerType {
	weak var manager: URLHandlerManager<Int>?
	let patterns = [pattern(nil, nil)]

	func handleURL(for context: URLHandlerContext<Int>) -> Bool {
		manager?.add(handler: Handler(name: "late", answer: true, patterns: patterns))
		return false
	}
}
let growing = URLHandlerManager<Int>()
let adding = Adding()
adding.manager = growing
growing.add(handler: adding)
expect(handle(growing, "app://x") == (false, []) && handle(growing, "app://x") == (true, ["late 7 - -"]), "added while handling")

final class Own: URLHandlerManager<Int> {}
expect(handle(Own(), "app://x").0 == false, "subclass")

print(failures == 0 ? "PASS" : "\(failures) failures")
exit(failures == 0 ? 0 : 1)
