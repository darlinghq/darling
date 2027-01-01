// Copyright (C) 2026 Darling Developers
//
// AppIntents with UIKit: symbol images in a color, the entities that views show, and intents for scenes. It makes views
// but no window.
//
// On a Mac, build it for Mac Catalyst 26 without flags: that leaves the parts that Apple's SDK has. With -D PRIVATE_API,
// for Darling only, it also tests what is known from the names that applications import.
import AppIntents
import UIKit
#if PRIVATE_API
import _AppIntents_UIKit
#endif

struct Note: AppEntity {
	static let typeDisplayRepresentation: TypeDisplayRepresentation = "Note"
	static let defaultQuery = NoteQuery()
	var id: String
	var displayRepresentation: DisplayRepresentation { "A note" }
}

struct NoteQuery: EntityQuery {
	func entities(for identifiers: [String]) async throws -> [Note] { identifiers.map { Note(id: $0) } }
}

struct ShowNote: UISceneAppIntent {
	static let title: LocalizedStringResource = "Show"
	func perform() async throws -> some IntentResult { .result() }
}

struct ShowNamed: UISceneAppIntent {
	static let title: LocalizedStringResource = "Show"
	var contentIdentifier: String { "named" }
	func perform() async throws -> some IntentResult { .result() }
}

struct ShowContent: TargetContentProvidingIntent {
	static let title: LocalizedStringResource = "Show"
	func perform() async throws -> some IntentResult { .result() }
}

enum Outer {
	struct ShowInner: UISceneAppIntent {
		static let title: LocalizedStringResource = "Show"
		func perform() async throws -> some IntentResult { .result() }
	}
}

var failures = 0, checks = 0
func check(_ ok: Bool, _ what: String) {
	checks += 1
	print(ok ? "ok: \(what)" : "FAIL: \(what)")
	if !ok { failures += 1 }
}

typealias Image = DisplayRepresentation.Image

func images() {
	let size = UIImage.SymbolConfiguration(pointSize: 30)
	func star(_ color: UIColor?, _ configuration: UIImage.SymbolConfiguration?) -> Image? {
		Image(systemName: "star", tintColor: color, symbolConfiguration: configuration)
	}
	let red = star(.red, size)
	check(red != nil, "a symbol in a color")
	check(Image(systemName: "no.such.symbol.x", tintColor: .red, symbolConfiguration: size) != nil, "an unknown symbol")
	check(Image(systemName: "", tintColor: .red, symbolConfiguration: size) != nil, "an empty name")
	check(red == star(.red, UIImage.SymbolConfiguration(pointSize: 30)), "equal values make equal images")
	check(red != star(.blue, size), "another color")
	check(red != star(nil, size), "no color")
	check(red != star(.red, UIImage.SymbolConfiguration(pointSize: 31)), "another configuration")
	check(red != star(.red, nil), "no configuration")
	check(red != Image(systemName: "moon", tintColor: .red, symbolConfiguration: size), "another symbol")
	check(star(nil, nil) == Image(systemName: "star"), "without both it is the plain symbol")
	check(Image(systemName: "star", tintColor: .red) == star(.red, nil), "the configuration can be left out")

	UIGraphicsBeginImageContext(CGSize(width: 4, height: 4))
	let pattern = UIGraphicsGetImageFromCurrentImageContext().map { UIColor(patternImage: $0) }
	UIGraphicsEndImageContext()
	check(pattern != nil && star(pattern, nil) == star(nil, nil), "a pattern counts as no color")
	check(pattern.map { star(nil, UIImage.SymbolConfiguration(hierarchicalColor: $0)) != star(nil, nil) } == true,
	      "a configuration with a pattern does not count as none")

	let weighted = star(.red, UIImage.SymbolConfiguration(pointSize: 12, weight: .bold, scale: .large))
	for (name, image) in [("both", red), ("a color", star(.red, nil)), ("a configuration", star(nil, size)),
	                      ("neither", star(nil, nil)), ("a weight and a scale", weighted)] {
		let data = try? JSONEncoder().encode(image)
		check(data != nil, "encoded with \(name)")
		check(data.flatMap { try? JSONDecoder().decode(Image.self, from: $0) } == image, "decoded with \(name)")
	}
}

func intents() {
	check(ShowNote().contentIdentifier == "ShowNote", "a scene intent is named after its type")
	check(ShowContent().contentIdentifier == "ShowContent", "so is a content intent")
	check(Outer.ShowInner().contentIdentifier == "ShowInner", "a nested type is named alone")
	func general<I: TargetContentProvidingIntent>(_ intent: I) -> String { intent.contentIdentifier }
	check(general(ShowNote()) == "ShowNote", "and is named alike as a content intent")
	check((ShowNamed() as any TargetContentProvidingIntent).contentIdentifier == "named", "it can have its own name")
	check(ShowNote().uiScene == nil, "an intent that nothing runs has no scene")
}

#if PRIVATE_API
// An image that was encoded before it could have a color: without the two keys. The format is Darling's own.
func oldImages() {
	let data = try? JSONEncoder().encode(Image(systemName: "star", tintColor: .red))
	var values = data.flatMap { try? JSONSerialization.jsonObject(with: $0) as? [String: Any] } ?? [:]
	check(values.removeValue(forKey: "tintColor") != nil, "the color is encoded")
	values.removeValue(forKey: "symbolConfiguration")
	let old = try? JSONSerialization.data(withJSONObject: values)
	check(old.flatMap { try? JSONDecoder().decode(Image.self, from: $0) } == Image(systemName: "star"), "an old image")
}

final class Source: UICollectionViewAppIntentsDataSource, UITableViewAppIntentsDataSource {
	func collectionView(_ collectionView: UICollectionView,
	                    appEntityIdentifierForItemAt indexPath: IndexPath) -> EntityIdentifier? {
		note("item \(indexPath.item)")
	}
	func tableView(_ tableView: UITableView, appEntityIdentifierForRowAt indexPath: IndexPath) -> EntityIdentifier? {
		note("row \(indexPath.row)")
	}
}

struct Configurator: IntentSceneConfigurator {
	func application(_ application: UIApplication, sceneFor intent: any AppIntent) async throws -> IntentSceneConfiguration {
		.newScene
	}
	func scene(_ scene: UIScene, navigateToViewsFor intent: any AppIntent) async throws {}
}

func note(_ id: String) -> EntityIdentifier { EntityIdentifier(for: Note.self, identifier: id) }

@MainActor func views() {
	let first = UIView(frame: .zero), second = UILabel(frame: .zero)
	check(first.appEntityIdentifier == nil, "a new view shows no entity")
	first.appEntityIdentifier = note("a")
	check(first.appEntityIdentifier == note("a") && second.appEntityIdentifier == nil, "one view shows an entity")
	second.setRepresentedAppEntity(Note(id: "b"))
	check(second.appEntityIdentifier == note("b") && first.appEntityIdentifier == note("a"), "the other gets its own")
	second.setRepresentedAppEntity(nil)
	check(second.appEntityIdentifier == nil, "and shows none again")
	first.appEntityIdentifier = nil
	check(first.appEntityIdentifier == nil, "cleared")

	let items = UICollectionView(frame: .zero, collectionViewLayout: UICollectionViewFlowLayout())
	let rows = UITableView(frame: .zero, style: .plain)
	check(items.appIntentsDataSource == nil && rows.appIntentsDataSource == nil, "no data source at first")
	autoreleasepool {
		let source = Source()
		items.appIntentsDataSource = source
		rows.appIntentsDataSource = source
		check(items.appIntentsDataSource === source && rows.appIntentsDataSource === source, "the data source")
		check(items.appIntentsDataSource?.collectionView(items, appEntityIdentifierForItemAt: IndexPath(item: 2, section: 0))
			== note("item 2"), "it answers for an item")
		check(rows.appIntentsDataSource?.tableView(rows, appEntityIdentifierForRowAt: IndexPath(row: 3, section: 0))
			== note("row 3"), "it answers for a row")
	}
	check(items.appIntentsDataSource == nil && rows.appIntentsDataSource == nil, "the views do not keep it")

	let interaction = UIAppIntentInteraction(intent: ShowNote.self, perform: nil)
	first.addInteraction(interaction)
	check(interaction.view === first && first.interactions.contains { $0 === interaction }, "an interaction is added")
	first.removeInteraction(interaction)
	check(interaction.view == nil, "and removed")

	AppManager.sceneConfigurator = Configurator()
	check(AppManager.sceneConfigurator is Configurator, "the configurator is kept")
}
#endif

images()
intents()
#if PRIVATE_API
oldImages()
MainActor.assumeIsolated { views() }
#endif
print(failures == 0 ? "PASS: \(checks) checks" : "FAILED: \(failures) of \(checks) checks")
exit(failures == 0 ? 0 : 1)
