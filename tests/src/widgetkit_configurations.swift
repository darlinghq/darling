// The WidgetKit names of widget configurations and of providers that take an intent. Uses only API of the macOS SDK, so that
// it also builds on a Mac (macOS 26): swiftc -parse-as-library widgetkit_configurations.swift
// OWN_WIDGETKIT, set for Darling's build, adds the calls that the macOS SDK does not let a Mac program make.
// Darling has no widget host: nothing shows a configuration or calls a provider.

import AppIntents
import Darwin
import Foundation
import SwiftUI
import WidgetKit

@available(macOS 14.0, *)
struct Configure: WidgetConfigurationIntent {
    static var title: LocalizedStringResource { "Configure" }
}

struct Entry: TimelineEntry {
    var date: Date
}

struct StaticProvider: TimelineProvider {
    func placeholder(in context: Context) -> Entry { Entry(date: Date()) }
    func getSnapshot(in context: Context, completion: @escaping (Entry) -> Void) {}
    func getTimeline(in context: Context, completion: @escaping (Timeline<Entry>) -> Void) {}
}

@available(macOS 14.0, *)
struct IntentProvider: AppIntentTimelineProvider {
    func placeholder(in context: Context) -> Entry { Entry(date: Date()) }
    func snapshot(for configuration: Configure, in context: Context) async -> Entry { Entry(date: Date()) }
    func timeline(for configuration: Configure, in context: Context) async -> Timeline<Entry> {
        Timeline(entries: [], policy: .after(Date()))
    }
}

var failures = 0

func check(_ condition: Bool, _ message: String) {
    if !condition {
        print("FAIL: \(message)")
        failures += 1
    }
}

// Calls the provider through the protocol, as a widget host does.
@available(macOS 14.0, *)
func defaults<P: AppIntentTimelineProvider>(of provider: P) async {
    let recs: [AppIntentRecommendation<P.Intent>] = provider.recommendations()
    let _: any Sendable = recs
    check(recs.isEmpty, "there are recommendations")
    _ = await provider.relevance()
#if OWN_WIDGETKIT
    _ = await provider.relevances()
#endif
}

#if OWN_WIDGETKIT
// Verifies the completion-based default requirements exist on the protocol without needing a host context.
@available(macOS 14.0, *)
func checkCompletionDefaults<P: AppIntentTimelineProvider>(_ provider: P, config: P.Intent, context: P.Context) {
    provider.getSnapshot(for: config, in: context) { _ in }
    provider.getTimeline(for: config, in: context) { _ in }
}
#endif

@available(macOS 11.0, *)
@MainActor
func readBody<C: WidgetConfiguration>(_ configuration: C) {
    _ = configuration.body
}

@available(macOS 11.0, *)
func checkConfig<C: WidgetConfiguration>(_ configuration: C) {
    _ = configuration
}

@available(macOS 14.0, *)
@main
struct Main {
    @MainActor static func main() async {
        var shown = 0
        let fixed = StaticConfiguration(kind: "a", provider: StaticProvider()) { _ -> Text in
            shown += 1
            return Text("a")
        }
        let configured = AppIntentConfiguration(kind: "b", intent: Configure.self, provider: IntentProvider()) { _ -> Text in
            shown += 1
            return Text("b")
        }
        let inferred = AppIntentConfiguration(kind: "c", provider: IntentProvider()) { _ -> Text in
            shown += 1
            return Text("c")
        }
        readBody(fixed)
        readBody(configured)
        readBody(inferred)
        checkConfig(fixed.configurationDisplayName("name").description("description").supportedFamilies([.systemSmall]))
        checkConfig(configured.configurationDisplayName("name").supportedFamilies([]))
#if OWN_WIDGETKIT
        readBody(fixed.configurationDisplayName("name").description("description").supportedFamilies([.systemSmall]))
        readBody(configured.configurationDisplayName("name").supportedFamilies([]))
        readBody(fixed.enabled(false).enableContentMarginsForFirstParty(true))
#endif
        check(shown == 0, "a configuration drew its content")

        check(ContainerBackgroundPlacement.widget == .widget, "the widget placement is not equal to itself")
        check(ContainerBackgroundPlacement.widget != .window, "the widget placement is the window's")
        _ = Text("bg").containerBackground(Color.clear, for: .widget)
        _ = Text("bg").containerBackground(for: .widget) { Text("back") }
        await defaults(of: IntentProvider())

        print(failures == 0 ? "PASS" : "\(failures) checks failed")
        exit(failures == 0 ? 0 : 1)
    }
}
