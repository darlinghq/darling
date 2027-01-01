// Copyright (C) 2026 Darling Developers
//
// AppIntents: what is known only from the names that applications import: _AssistantIntent with its builders, the
// provider, and the defaults of the schema protocols. For Darling only: Apple's public SDK may refuse to compile this,
// and the test reads what the types store. No display needed.
import AppIntents
import Foundation

struct Album: AssistantSchemaEntity {
	static var defaultQuery = AlbumQuery()
	var id: Int
	var displayRepresentation: DisplayRepresentation { "An album" }
}

struct AlbumQuery: EntityQuery {
	func entities(for identifiers: [Int]) async throws -> [Album] { identifiers.map { Album(id: $0) } }
}

enum Order: String, AssistantSchemaEnum {
	case name, date
	static var caseDisplayRepresentations: [Order: DisplayRepresentation] = [.name: "Name", .date: "Date"]
}

struct ShowAlbum: AssistantSchemaIntent {
	@Parameter(title: "Name") var name: String
	@Parameter(title: "Count") var count: Int?
	func perform() async throws -> some IntentResult { .result() }
}

var failures = 0
func check(_ ok: Bool, _ what: String) { if !ok { print("FAIL: \(what)"); failures += 1 } }

var given: [PartialKeyPath<ShowAlbum>] = []
var listed = (phrases: 0, values: 0, strings: 0)

struct Provider: _AssistantIntentsProvider {
	static var intents: [_AssistantIntent] {
		_AssistantIntent(ShowAlbum(), phrases: { intent in
			"Show \(intent.name) in \(.applicationName)"
			"Show \(intent.count) albums"
			"Show the albums"
		}, parameterValues: { intent in
			_AssistantIntent.Value(for: intent.name) {
				"Holidays"
				"Family"
			}
		})
		_AssistantIntent(ShowAlbum(), phrases: { intent in
			given = [intent.name, intent.count]
			let phrases = _AssistantIntent.PhraseBuilder<ShowAlbum>.buildBlock(["One"], ["Two", "Three"])
			listed.phrases = phrases.count
			return phrases
		}, parameterValues: { intent in
			let value = _AssistantIntent.Value(for: intent.name) {
				let strings = _AssistantIntent.StringValueBuilder.buildBlock(["b"], ["a", "c"])
				listed.strings = strings == ["b", "a", "c"] ? 3 : 0
				return strings
			}
			let values = _AssistantIntent.ParameterValueBuilder.buildBlock(
				[value], [_AssistantIntent.Value(for: intent.count) { "2" }])
			listed.values = values.count
			return values
		})
	}
}

// What a value stores under a name.
func stored(_ value: Any, _ name: String) -> Any? {
	Mirror(reflecting: value).children.first { $0.label == name }?.value
}
func list(_ value: Any?) -> [Any] { value.map { Mirror(reflecting: $0).children.map { $0.value } } ?? [] }

// The pieces of a phrase: text as it is, key paths and placeholders in brackets.
func pieces(_ phrase: Any) -> [String] {
	list(phrase).map { piece in
		guard let (name, value) = Mirror(reflecting: piece).children.first else { return "?" }
		switch value {
		case let text as String: return text
		case let path as AnyKeyPath: return path == \ShowAlbum.name ? "[name]" : path == \ShowAlbum.count ? "[count]" : "?"
		default: return "[\(name ?? "?") \(value)]"
		}
	}
}

struct Refusals: _AssistantIntentsProvider {
	static var intents: [_AssistantIntent] {}
	static var negativePhrases: [_AssistantIntent.NegativeAssistantIntentPhrases] {
		_AssistantIntent.NegativeAssistantIntentPhrases(for: ShowAlbum.self) {
			"Hide the albums"
			"Delete the albums"
		}
	}
}

func intents<P: _AssistantIntentsProvider>(_ type: P.Type) -> Int { P.intents.count }
func others<P: _AssistantIntentsProvider>(_ type: P.Type) -> Int { P.negativePhrases.count + P.uniqueEntities.count }
func isReserved<I: AssistantSchemaIntent>(_ type: I.Type) -> Bool { I.isAssistantOnly }

check(intents(Provider.self) == 2, "the intents of a provider")
let refused = Refusals.negativePhrases
check(refused.count == 1 && stored(refused[0], "phrases") as? [String] == ["Hide the albums", "Delete the albums"],
      "phrases that do not run an intent")
check(_AssistantIntent.ParameterValueBuilder.buildBlock().isEmpty, "no examples")
let kept = Provider.intents
let phrases = kept.map { list(stored($0, "phrases")).map(pieces) }
check(phrases.first == [["Show ", "[name]", " in ", "[token applicationName]"], ["Show ", "[count]", " albums"],
                        ["Show the albums"]], "the phrases: \(phrases)")
check(phrases.last == [["One"], ["Two"], ["Three"]], "the phrases of the second intent: \(phrases)")
let values = list(kept.first.flatMap { stored($0, "parameterValues") })
check(values.map { stored($0, "examples") as? [String] } == [["Holidays", "Family"]], "the examples: \(values)")
check(values.map { stored($0, "parameter") as? AnyKeyPath } == [\ShowAlbum.name], "the parameter of the examples")
let paths = list(kept.last.flatMap { stored($0, "parameterValues") }).map { stored($0, "parameter") as? AnyKeyPath }
check(paths == [\ShowAlbum.name, \ShowAlbum.count], "the parameters of the second intent: \(paths)")
check(kept.allSatisfy { stored($0, "intent") is ShowAlbum }, "the intents themselves")
check(others(Provider.self) == 0, "no negative phrases and no unique entities by default")
check(given == [\ShowAlbum.name, \ShowAlbum.count], "the key paths of the parameters")
check(listed == (3, 2, 3), "the builders keep everything")
check(!isReserved(ShowAlbum.self) && !Album.isAssistantOnly && !Order.isAssistantOnly, "not only for an assistant")
check(ShowAlbum.title.key == "ShowAlbum", "the default title")
check(Album.typeDisplayRepresentation.name.key == "Album", "the default name of an entity")
check(Order.typeDisplayRepresentation.name.key == "Order", "the default name of an enum")
print(failures == 0 ? "PASSED" : "FAILED")
exit(failures == 0 ? 0 : 1)
