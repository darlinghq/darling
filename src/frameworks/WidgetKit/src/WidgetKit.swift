import Foundation

// Darling has no widget host: no widget extension is ever installed, so the center knows no widgets. The reload
// requests and the invalidations have nothing to act on and return. The surface here is the part of the public
// WidgetKit API that an application drives through WidgetCenter (and the value types it returns); the widget
// definition side (Widget, TimelineProvider, the SwiftUI configuration types) is not provided.

@_silgen_name("dyld_get_active_platform")
private func dyld_get_active_platform() -> UInt32

private let processIsCatalyst = dyld_get_active_platform() == 6 // PLATFORM_MACCATALYST

public enum WidgetFamily: RawRepresentable, CustomDebugStringConvertible, CustomStringConvertible, Hashable, Sendable {
    case systemSmall
    case systemMedium
    case systemLarge
    case systemExtraLarge
    case systemExtraLargePortrait
    case accessoryCircular
    case accessoryRectangular
    case accessoryInline

    // QUIRK: the raw values are 0 to 4 and, for the accessory families, 6 to 8, which only a Mac Catalyst process may
    // convert to a family: in a macOS process they give nil. Of -1 to 16 the other numbers give nil in both. Black-box
    // observation on macOS 26.7.3 (x86_64). Tests: widgetkit_values and
    // widgetkit_values_catalyst.
    public init?(rawValue: Int) {
        switch rawValue {
        case 0: self = .systemSmall
        case 1: self = .systemMedium
        case 2: self = .systemLarge
        case 3: self = .systemExtraLarge
        case 4: self = .systemExtraLargePortrait
        case 6 where processIsCatalyst: self = .accessoryCircular
        case 7 where processIsCatalyst: self = .accessoryRectangular
        case 8 where processIsCatalyst: self = .accessoryInline
        default: return nil
        }
    }

    public var rawValue: Int {
        switch self {
        case .systemSmall: return 0
        case .systemMedium: return 1
        case .systemLarge: return 2
        case .systemExtraLarge: return 3
        case .systemExtraLargePortrait: return 4
        case .accessoryCircular: return 6
        case .accessoryRectangular: return 7
        case .accessoryInline: return 8
        }
    }

    public var description: String {
        switch self {
        case .systemSmall: return "systemSmall"
        case .systemMedium: return "systemMedium"
        case .systemLarge: return "systemLarge"
        case .systemExtraLarge: return "systemExtraLarge"
        case .systemExtraLargePortrait: return "systemExtraLargePortrait"
        case .accessoryCircular: return "accessoryCircular"
        case .accessoryRectangular: return "accessoryRectangular"
        case .accessoryInline: return "accessoryInline"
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
