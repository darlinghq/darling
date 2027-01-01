import AppIntents
import SwiftUI

// Darling has no widget host: an intent-configured widget keeps what it is given and shows nothing.

@available(macOS 14.0, iOS 17.0, watchOS 10.0, *)
@available(tvOS, unavailable)
public struct AppIntentConfiguration<Intent, Content>: WidgetConfiguration where Intent: WidgetConfigurationIntent, Content: View {
    private let kind: String
    private let provider: Any
    private let content: Any

    public init<Provider>(kind: String, intent: Intent.Type = Intent.self, provider: Provider,
                          @ViewBuilder content: @escaping (Provider.Entry) -> Content)
        where Intent == Provider.Intent, Provider: AppIntentTimelineProvider {
        self.kind = kind
        self.provider = provider
        self.content = content
    }

    public var body: some WidgetConfiguration { EmptyWidgetConfiguration() }
}
