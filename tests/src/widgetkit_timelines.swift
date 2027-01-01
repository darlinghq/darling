// The WidgetKit names of a widget's timeline and view modifiers that applications import. Uses only API of the macOS SDK,
// so that it also builds on a Mac (macOS 26): swiftc -parse-as-library widgetkit_timelines.swift
// OWN_WIDGETKIT, set for Darling's build, adds the call that the macOS SDK does not let a Mac program make.
// Darling has no widget host: nothing calls a provider with a context, which only a host can make.

import Darwin
import Foundation
import SwiftUI
import WidgetKit

struct Entry: TimelineEntry {
    var date: Date
}

struct Provider: TimelineProvider {
    func placeholder(in context: Context) -> Entry { Entry(date: Date()) }
    func getSnapshot(in context: Context, completion: @escaping (Entry) -> Void) { _ = context.family }
    func getTimeline(in context: Context, completion: @escaping (Timeline<Entry>) -> Void) {}
}

var failures = 0

func check(_ condition: Bool, _ message: String) {
    if !condition {
        print("FAIL: \(message)")
        failures += 1
    }
}

// Reads an entry and a provider through the protocols, as a widget host does.
func relevance<E: TimelineEntry>(of entry: E) -> TimelineEntryRelevance? { entry.relevance }

func defaults<P: TimelineProvider>(of provider: P) async {
    _ = await provider.relevance()
#if OWN_WIDGETKIT
    _ = await provider.relevances()
#endif
}

@main
struct Main {
    @MainActor static func main() async {
        let date = Date(timeIntervalSince1970: 1000)
        check(relevance(of: Entry(date: date)) == nil, "an entry has a relevance by default")
        _ = TimelineEntryRelevance(score: 2, duration: 60)
        _ = Timeline(entries: [Entry(date: date)], policy: .after(date))
        await defaults(of: Provider())

        var environment = EnvironmentValues()
        check(environment.widgetRenderingMode == .fullColor, "the rendering mode is \(environment.widgetRenderingMode)")
        environment.widgetRenderingMode = .vibrant
        check(environment.widgetRenderingMode == .vibrant, "the rendering mode is not kept")
        check(environment.widgetContentMargins == EdgeInsets(), "the content margins")
        check(environment.widgetFamily == .systemMedium, "the widget family is \(environment.widgetFamily)")

#if OWN_WIDGETKIT
        check(environment[EnvironmentValues.ShowsWidgetBackgroundKey.self], "the default of the background key")
#endif

        // The modifiers give a view for any argument.
        _ = Text("a").widgetAccentable(true).widgetURL(URL(string: "example:a")).widgetURL(nil)
        _ = Image(systemName: "star").widgetAccentedRenderingMode(.fullColor)
        _ = Image(systemName: "star").widgetAccentedRenderingMode(nil)

        print(failures == 0 ? "PASS" : "\(failures) checks failed")
        exit(failures == 0 ? 0 : 1)
    }
}
