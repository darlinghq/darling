import Foundation

// Widgets have no host on Linux: no widget extension is ever installed, so the center knows no
// widgets. The reload requests have nothing to reload and return, and the list of configured
// widgets is empty, as on a macOS user account without widgets. GUESS: that a center without a widget
// host answers "no widgets" and not an error.

public enum WidgetFamily: Int, CaseIterable, Equatable, Hashable, Sendable {
    case systemSmall = 0
    case systemMedium = 1
    case systemLarge = 2
    case systemExtraLarge = 3
    case accessoryCorner = 4
    case accessoryCircular = 5
    case accessoryRectangular = 6
    case accessoryInline = 7
}

// The SDK's WidgetInfo also has a `configuration` of type INIntent?; it is left out because the Intents
// framework is not part of this stub.
public struct WidgetInfo: Hashable, Identifiable, Sendable {
    public var id: String { kind + ":" + String(family.rawValue) }
    public let kind: String
    public let family: WidgetFamily

    public init(kind: String, family: WidgetFamily) {
        self.kind = kind
        self.family = family
    }
}

public class WidgetCenter: @unchecked Sendable {
    public static let shared = WidgetCenter()

    private init() {}

    public func reloadTimelines(ofKind kind: String) {}

    public func reloadAllTimelines() {}

    public func invalidateConfigurationRecommendations() {}

    public func getCurrentConfigurations(_ completion: @escaping @Sendable (Result<[WidgetInfo], Error>) -> Void) {
        completion(.success([]))
    }
}
