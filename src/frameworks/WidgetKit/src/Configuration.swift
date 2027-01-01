@_spi(ForOpenSwiftUIOnly) import SwiftUI

// Darling has no widget host: a configuration keeps what it is given and shows nothing.

@available(macOS 11.0, iOS 14.0, watchOS 7.0, *)
@available(tvOS, unavailable)
public struct StaticConfiguration<Content>: WidgetConfiguration where Content: View {
    private let kind: String
    private let provider: Any
    private let content: Any

    public init<Provider>(kind: String, provider: Provider, @ViewBuilder content: @escaping (Provider.Entry) -> Content)
        where Provider: TimelineProvider {
        self.kind = kind
        self.provider = provider
        self.content = content
    }

    public var body: some WidgetConfiguration { EmptyWidgetConfiguration() }
}

@available(macOS 11.0, iOS 14.0, watchOS 7.0, *)
@available(tvOS, unavailable)
extension WidgetConfiguration {
    nonisolated public func configurationDisplayName(_ displayNameKey: LocalizedStringKey) -> some WidgetConfiguration { self }

    nonisolated public func description(_ descriptionKey: LocalizedStringKey) -> some WidgetConfiguration { self }

    nonisolated public func supportedFamilies(_ families: [WidgetFamily]) -> some WidgetConfiguration { self }

    nonisolated public func enabled(_ enabled: Bool) -> some WidgetConfiguration { self }

    nonisolated public func enableContentMarginsForFirstParty(_ enabled: Bool) -> some WidgetConfiguration { self }
}

@available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
extension ContainerBackgroundPlacement {
    public static let widget = ContainerBackgroundPlacement(name: "widget")
}
