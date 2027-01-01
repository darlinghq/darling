import Foundation

// Darling has no widget host, so no system ever asks a provider for its timelines. The types hold what they are given.

public struct TimelineEntryRelevance {
    let score: Float
    let duration: TimeInterval

    public init(score: Float, duration: TimeInterval) {
        self.score = score
        self.duration = duration
    }
}

public protocol TimelineEntry {
    var date: Date { get }
    var relevance: TimelineEntryRelevance? { get }
}

extension TimelineEntry {
    public var relevance: TimelineEntryRelevance? { nil }
}

public struct TimelineReloadPolicy {
    private let date: Date

    public static func after(_ date: Date) -> TimelineReloadPolicy { TimelineReloadPolicy(date: date) }
}

public struct Timeline<EntryType> where EntryType: TimelineEntry {
    private let entries: [EntryType]
    private let policy: TimelineReloadPolicy

    public init(entries: [EntryType], policy: TimelineReloadPolicy) {
        self.entries = entries
        self.policy = policy
    }
}

// Only a widget host makes a context.
public struct TimelineProviderContext {
    public let family: WidgetFamily
}

// What a provider says about when its widget matters. Darling has nothing that reads it, so it holds nothing.
public struct WidgetRelevance<Intent> {
    init() {}
}

public struct WidgetRelevances<Intent> {
    init() {}
}

public protocol TimelineProvider {
    associatedtype Entry: TimelineEntry
    typealias Context = TimelineProviderContext

    func placeholder(in context: Context) -> Entry
    func getSnapshot(in context: Context, completion: @escaping (Entry) -> Void)
    func getTimeline(in context: Context, completion: @escaping (Timeline<Entry>) -> Void)
    func relevances() async -> WidgetRelevances<Void>
    func relevance() async -> WidgetRelevance<Void>
}

extension TimelineProvider {
    public func relevances() async -> WidgetRelevances<Void> { WidgetRelevances() }

    public func relevance() async -> WidgetRelevance<Void> { WidgetRelevance() }
}
