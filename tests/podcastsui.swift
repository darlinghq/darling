// PodcastsUI: the values it keeps and its plain logic. Exits 0 when every check passes.
// Build against Darling's modules, as the framework is built: swiftc -I <dir of PodcastsUI.swiftmodule> podcastsui.swift
import CoreGraphics
import Foundation
import JetEngine
import JetUI
import PodcastsFoundation
import PodcastsUI
import PodcastsUIShims

var failures = 0
func expect(_ ok: Bool, _ name: String) {
	print(ok ? "ok: \(name)" : "FAIL: \(name)")
	if !ok { failures += 1 }
}

expect(ShelfIDBuilder(named: "shelf").build() == "shelf", "a shelf id without attributes is its name")
expect(ShelfIDBuilder(named: "shelf").addingAttribute("1", named: "a").addingAttribute("2", named: "b").build()
	== "shelf[a=1,b=2]", "attributes are kept in order")

let types: PageRenderContentTypes = [.primaryData, .resource]
expect(types.contains(.resource) && types.contains(.primaryData) && types != .resource, "content types combine")
expect(PageRenderContentTypes(rawValue: types.rawValue) == types, "content types round trip")

expect(InteractionContext.Origin.local != .store && InteractionContext.Origin.store == .store, "origins compare")
let page = InteractionContext.none.page
expect(!page.isShowPage && !page.isEpisodePage && page.adamID == nil, "no context names a page")
expect(SearchResultsGroupID.shows != .channels, "result groups differ")

func notes(_ description: String?, plain: String?, html: Bool, summary: String?) -> String? {
	let item = LibraryEpisodeContextItem(
		summary: summary, cachedDescription: nil, description: description, descriptionWithoutHTML: plain,
		descriptionHasHTML: html, episodeShareURL: nil)
	return EpisodeTextInfoProvider().textInfoDetailForContext(.library(item: item)).notes?.string
}
expect(notes("<b>x</b>", plain: "x", html: true, summary: "s") == "x", "the text without markup comes first")
expect(notes("<b>x</b>", plain: nil, html: true, summary: "s") == "s", "markup is not given out as text")
expect(notes("d", plain: nil, html: false, summary: "s") == "d", "a plain description is used")
expect(notes(nil, plain: nil, html: false, summary: nil) == nil, "no text, no notes")

let rect = CGRect(x: 0, y: 0, width: 10, height: 4)
let bounds = CGRect(x: 100, y: 200, width: 31, height: 31)
expect(CGRectCenterRectInRect(rect, bounds) == CGRect(x: 110.5, y: 213.5, width: 10, height: 4), "centred")
expect(IMRectCenteredXInRectScale(rect, bounds, 2).origin == CGPoint(x: 110.5, y: 0), "centred in x only")
expect(IMRectCenteredYInRectScale(rect, bounds, 1).origin == CGPoint(x: 0, y: 214), "centred in y and rounded")
expect(IMRectCenteredXInRectScale(rect, bounds, 0).origin.x == 111, "a scale of zero counts as one")

let click = MetricsData.clickData(
	targetID: .done, targetType: .button, actionType: nil, actionContext: nil, actionResult: nil, actionURL: nil,
	fields: [:], configuration: .default)
_ = click.withIncludingFields([.pageFields])
let shelf = ImpressionMetrics.shelf(id: "a", idType: nil, uniqueID: nil, impressionType: .button, name: "n")
expect(shelf.id.element == "a" && shelf.fields["name"] as? String == "n" && shelf.fields["uniqueId"] == nil, "a shelf keeps its fields")

struct Thing { let value: Int }
let graph = BaseObjectGraph(name: "test")
expect(graph.satisfying(Thing.self, with: Thing(value: 3)).inject(Thing.self).value == 3, "a value is registered")
let made = try? graph.satisfying(Thing.self, with: { _ in Thing(value: 4) })
expect(made?.inject(Thing.self).value == 4, "a factory is registered")
expect(graph.optional(Thing.self) == nil, "the first graph is unchanged")

struct Box { let thing: Thing }
let aliased = BaseObjectGraph(name: "alias", Dependency(aliasing: Thing.self, with: \Box.thing))
expect(aliased.optional(Thing.self) == nil, "an alias without its source is not registered")
expect(aliased.satisfying(Box.self, with: Box(thing: Thing(value: 5))).inject(Thing.self).value == 5, "an alias resolves")
struct Named: NamedDependency { typealias Name = String }
// Only checks that the call with a name does not abort.
expect(graph.satisfying(Named.self, with: Named()).inject(Named.self, named: "n") is Named, "a name is ignored")
expect(MTImageStore().perform(NSSelectorFromString("sharedStore")) == nil, "an unknown message gives nothing")

// The sizes that macOS gives: none of these is class bound, so a caller passes five words.
expect(MemoryLayout<any ImageProvider>.size == 40 && MemoryLayout<any ImageStore>.size == 40
	&& MemoryLayout<any SettingsBridge>.size == 40 && MemoryLayout<any EpisodeTextInfoProviderProtocol>.size == 40
	&& MemoryLayout<any RecommendationsMetadataProviderProtocol>.size == 40, "the protocols of PodcastsUI are not class bound")
expect(MemoryLayout<any StorePurchaseDelegate>.size == 40 && MemoryLayout<any DownloadedAssetIssueIdentifier>.size == 40
	&& MemoryLayout<any Trace>.size == 40, "the protocols of PodcastsFoundation are not class bound")

expect(isMac() && !isPad() && !isTV() && !isTouch(), "the platform is a Mac")
exit(failures == 0 ? 0 : 1)
