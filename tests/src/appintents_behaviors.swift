//
// This file is part of Darling.
//
// Copyright (C) 2026 Darling Developers
//
// Darling is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Darling is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Darling.  If not, see <http://www.gnu.org/licenses/>.

// AppIntents: intents that adopt a behavior, entities that are indexed, copied or shared, and a Duration property.

import AppIntents
import CoreSpotlight
import Darwin
import Foundation

nonisolated(unsafe) var failures = 0

func expect(_ condition: Bool, _ what: String) {
	if !condition {
		failures += 1
		print("  failed: \(what)")
	}
}

struct Play: AudioPlaybackIntent {
	static let title: LocalizedStringResource = "Play"
	func perform() async throws -> some IntentResult { .result() }
}

struct Record: AudioRecordingIntent {
	static let title: LocalizedStringResource = "Record"
	func perform() async throws -> some IntentResult { .result() }
}

struct Toggle: SetValueIntent {
	static let title: LocalizedStringResource = "Toggle"
	@Parameter(title: "On") var value: Bool
	func perform() async throws -> some IntentResult { .result() }
}

struct Find: SearchIntent {
	static let title: LocalizedStringResource = "Find"
	var searchPhrase = ""
	func perform() async throws -> some IntentResult { .result() }
}

struct Migrated: CustomIntentMigratedAppIntent {
	static let title: LocalizedStringResource = "Migrated"
	static let intentClassName = "OldIntent"
	func perform() async throws -> some IntentResult { .result() }
}

struct NoteQuery: EntityQuery {
	func entities(for identifiers: [String]) async throws -> [Note] { [] }
}

struct Note: IndexedEntity {
	static let typeDisplayRepresentation: TypeDisplayRepresentation = "Note"
	static let defaultQuery = NoteQuery()
	let id = "1"
	var image: DisplayRepresentation.Image?
	@Property(title: "Length") var length: Duration
	var displayRepresentation: DisplayRepresentation {
		DisplayRepresentation(title: "Shopping", subtitle: "Today", image: image)
	}
}

struct SecretQuery: EntityQuery {
	func entities(for identifiers: [String]) async throws -> [Secret] { [] }
}

struct Secret: IndexedEntity, ShareableEntity {
	static let typeDisplayRepresentation: TypeDisplayRepresentation = "Secret"
	static let defaultQuery = SecretQuery()
	let id: String
	var displayRepresentation: DisplayRepresentation { "Secret" }
	var hideInSpotlight: Bool { true }
	var attributeSet: CSSearchableItemAttributeSet {
		let attributes = CSSearchableItemAttributeSet(itemContentType: "public.data")
		attributes.title = "own"
		return attributes
	}
	let itemProvider = NSItemProvider()
	static func configuration(from entities: [Secret]) -> String { entities.map(\.id).joined(separator: ",") }
}

// Compiles only while both are system intents.
let systemIntents: [any SystemIntent.Type] = [Play.self, Record.self]

func assign<I: SetValueIntent>(_ intent: inout I, _ value: I.ValueType) -> I.ValueType {
	intent.value = value
	return intent.value
}

func search<I: SearchIntent>(_ intent: inout I, _ phrase: String) -> String {
	intent.searchPhrase = phrase
	intent.searchPhrase += "!"
	return intent.searchPhrase
}

func identifier<I: AppIntent>(_ type: I.Type) -> String { type.persistentIdentifier }

func className<I: CustomIntentMigratedAppIntent>(_ type: I.Type) -> String { type.intentClassName }

func indexed<E: IndexedEntity>(_ entity: E) -> (CSSearchableItemAttributeSet, Bool) {
	(entity.attributeSet, entity.hideInSpotlight)
}

func copied<E: CopyableEntity>(_ entity: E) -> NSItemProvider { entity.itemProvider }

func shared<E: ShareableEntity>(_ entities: [E]) -> E.Provider { E.configuration(from: entities) }

let names = [
	"$s10AppIntents020CustomIntentMigratedaD0Mp",
	"$s10AppIntents020CustomIntentMigratedaD0P15intentClassNameSSvgZTq",
	"$s10AppIntents020CustomIntentMigratedaD0PAA0aD0Tb",
	"$s10AppIntents020CustomIntentMigratedaD0PAAE20persistentIdentifierSSvgZ",
	"$s10AppIntents12SearchIntentMp",
	"$s10AppIntents12SearchIntentP12searchPhraseSSvgTq",
	"$s10AppIntents12SearchIntentP12searchPhraseSSvMTq",
	"$s10AppIntents12SearchIntentP12searchPhraseSSvsTq",
	"$s10AppIntents12SearchIntentPAA06SystemD0Tb",
	"$s10AppIntents13IndexedEntityMp",
	"$s10AppIntents13IndexedEntityP12attributeSetSo025CSSearchableItemAttributeF0CvgTq",
	"$s10AppIntents13IndexedEntityP15hideInSpotlightSbvgTq",
	"$s10AppIntents13IndexedEntityPAA0aD0Tb",
	"$s10AppIntents13IndexedEntityPAAE12attributeSetSo025CSSearchableItemAttributeF0Cvg",
	"$s10AppIntents13IndexedEntityPAAE15hideInSpotlightSbvg",
	"$s10AppIntents14CopyableEntityMp",
	"$s10AppIntents14CopyableEntityP12itemProviderSo06NSItemF0CvgTq",
	"$s10AppIntents14CopyableEntityPAA0aD0Tb",
	"$s10AppIntents14EntityPropertyCAAs8DurationV9ValueTypeRtzrlE5titleACyxG10Foundation23LocalizedStringResourceV_tcfC",
	"$s10AppIntents14SetValueIntentMp",
	"$s10AppIntents14SetValueIntentP0D4TypeAC_AA01_eD0Tn",
	"$s10AppIntents14SetValueIntentP5value0D4TypeQzvgTq",
	"$s10AppIntents14SetValueIntentP5value0D4TypeQzvMTq",
	"$s10AppIntents14SetValueIntentP5value0D4TypeQzvsTq",
	"$s10AppIntents14SetValueIntentPAA0aE0Tb",
	"$s10AppIntents15ShareableEntityMp",
	"$s10AppIntents15ShareableEntityP13configuration4from8ProviderQzSayxG_tFZTq",
	"$s10AppIntents15ShareableEntityPAA08CopyableD0Tb",
	"$s10AppIntents19AudioPlaybackIntentMp",
	"$s10AppIntents19AudioPlaybackIntentPAA06SystemE0Tb",
	"$s10AppIntents20AudioRecordingIntentMp",
	"$s10AppIntents20AudioRecordingIntentPAA06SystemE0Tb",
	"$s8Provider10AppIntents15ShareableEntityPTl",
	"$s9ValueType10AppIntents03SetA6IntentPTl",
]

@main
struct Test {
	static func main() {
		var toggle = Toggle()
		expect(assign(&toggle, true) && toggle.value, "the value is set through the protocol")
		var find = Find()
		expect(search(&find, "tea") == "tea!" && find.searchPhrase == "tea!", "the search phrase")

		expect(className(Migrated.self) == "OldIntent", "the class of the replaced intent")
		expect(identifier(Migrated.self) == "OldIntent", "the identifier of a migrated intent")
		expect(Migrated.persistentIdentifier == "OldIntent", "the identifier, not through the protocol")

		var note = Note()
		let (attributes, hidden) = indexed(note)
		expect(attributes.contentType == "public.item", "default content type")
		expect(attributes.title == "Shopping" && attributes.contentDescription == "Today", "default texts")
		expect(attributes.thumbnailData == nil && attributes.thumbnailURL == nil, "no image")
		expect(!hidden, "shown in search results by default")
		note.image = DisplayRepresentation.Image(data: Data([1, 2, 3]))
		expect(indexed(note).0.thumbnailData == Data([1, 2, 3]), "image data")
		let file = URL(fileURLWithPath: "/tmp/note.png")
		note.image = DisplayRepresentation.Image(url: file)
		expect(indexed(note).0.thumbnailURL == file, "image file")
		note.image = DisplayRepresentation.Image(url: file, width: 16, height: 16)
		expect(indexed(note).0.thumbnailURL == file, "image file of a size")

		note.length = .milliseconds(1500)
		expect(note.length == .milliseconds(1500) && note.$length.title.key == "Length", "a Duration property")
		let optional = EntityProperty<Duration?>(title: "Pause")
		expect(optional.isOptional && optional.wrappedValue == nil, "an optional Duration property")

		let secret = Secret(id: "s")
		let (own, secretHidden) = indexed(secret)
		expect(own.title == "own" && secretHidden, "the entity's own answers")
		expect(copied(secret) === secret.itemProvider, "the item provider")
		expect(shared([secret, Secret(id: "t")]) == "s,t", "the sharing description")

		let library = dlopen("/System/Library/Frameworks/AppIntents.framework/AppIntents", RTLD_NOW)
		for name in names {
			expect(library != nil && dlsym(library, name) != nil, name)
		}

		print(failures == 0 ? "PASS" : "FAIL: \(failures) failures")
		exit(failures == 0 ? 0 : 1)
	}
}
