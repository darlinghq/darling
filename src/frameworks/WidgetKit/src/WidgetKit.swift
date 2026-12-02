import Foundation

// Darling has no widget host: no widget extension is ever installed, so the center knows no widgets. The reload
// requests and the invalidations have nothing to act on and return. The surface here is the part of the public
// WidgetKit API that an application drives through WidgetCenter (and the value types it returns); the widget
// definition side (Widget, TimelineProvider, the SwiftUI configuration types) is not provided.

// The cases are the ones that exist on macOS; the raw values are the ones the real framework answers to
// init(rawValue:) (0 through 4, nil for any other).
public enum WidgetFamily: Int, RawRepresentable, CustomDebugStringConvertible, CustomStringConvertible, Hashable, Sendable {
    case systemSmall = 0
    case systemMedium = 1
    case systemLarge = 2
    case systemExtraLarge = 3
    case systemExtraLargePortrait = 4

    public var description: String {
        switch self {
        case .systemSmall: return "systemSmall"
        case .systemMedium: return "systemMedium"
        case .systemLarge: return "systemLarge"
        case .systemExtraLarge: return "systemExtraLarge"
        case .systemExtraLargePortrait: return "systemExtraLargePortrait"
        }
    }

    public var debugDescription: String { description }
}

// The SDK's WidgetInfo also has a "configuration" of type INIntent?; it is left out because the Intents
// framework is not part of Darling. As in the SDK the identity of a widget is the value itself and there is no
// public initializer: only a widget center creates them (this one never has any).
public struct WidgetInfo: Hashable, Identifiable, Sendable {
    public var id: WidgetInfo { self }
    public let kind: String
    public let family: WidgetFamily

    init(kind: String, family: WidgetFamily) {
        self.kind = kind
        self.family = family
    }
}

public struct WidgetPushInfo: Sendable {
    public let token: Data
}

public class WidgetCenter: @unchecked Sendable {
    public static let shared = WidgetCenter()

    public struct UserInfoKey {
        public static let kind: String = "WGWidgetUserInfoKeyKind"
        public static let family: String = "WGWidgetUserInfoKeyFamily"
        public static let activityID: String = "WGWidgetUserInfoKeyActivityID"
    }

    private init() {}

    public func reloadTimelines(ofKind kind: String) {}

    public func reloadAllTimelines() {}

    public func invalidateConfigurationRecommendations() {}

    // The completion is not called on the calling thread: it is called later, from a background queue.
    @preconcurrency public func getCurrentConfigurations(_ completion: @escaping @Sendable (Result<[WidgetInfo], Error>) -> Void) {
        DispatchQueue.global().async { completion(WidgetCenter.currentConfigurationsResult()) }
    }

    public func currentConfigurations() async throws -> [WidgetInfo] {
        try WidgetCenter.currentConfigurationsResult().get()
    }

    // QUIRK: the list of configured widgets is empty for an application bundle and an error for a process that
    // is not running from one. On macOS 26.7.3 a bundled application (an .app with a bundle identifier, no
    // widgets installed) gets success with an empty list, while a command line tool, also one with an embedded
    // Info.plist that has a CFBundleIdentifier, gets ChronoCoreErrorDomain code 27; the same for the async form.
    // Black-box observation (tier 2); no public documentation names that domain and code. Macs before macOS 11
    // have no WidgetKit. Test: widgetkit_stub.swift (a tool run and the same binary run inside an .app).
    private static func currentConfigurationsResult() -> Result<[WidgetInfo], Error> {
        if Bundle.main.bundleURL.pathExtension != "app" {
            return .failure(NSError(domain: "ChronoCoreErrorDomain", code: 27))
        }
        return .success([])
    }
}

// Declared in extensions, as in the SDK, so that they are called directly and not through the class's dispatch thunks.
extension WidgetCenter {
    public func invalidateRelevance(ofKind kind: String) {}

    // No push token is ever issued without a widget host.
    public var currentPushInfo: WidgetPushInfo? {
        get async { nil }
    }
}
