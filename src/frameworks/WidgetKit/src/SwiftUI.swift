import Foundation
import SwiftUI

// What WidgetKit adds to SwiftUI. Darling draws no widgets: the environment keeps what is written to it, and the
// modifiers return the view as it is.

extension EnvironmentValues {
    private struct WidgetRenderingModeKey: EnvironmentKey {
        static var defaultValue: WidgetRenderingMode { .fullColor }
    }

    public struct ShowsWidgetBackgroundKey: EnvironmentKey {
        public static var defaultValue: Bool { true }
    }

    public var widgetRenderingMode: WidgetRenderingMode {
        get { self[WidgetRenderingModeKey.self] }
        set { self[WidgetRenderingModeKey.self] = newValue }
    }

    public var widgetContentMargins: EdgeInsets { EdgeInsets() }
}

extension View {
    nonisolated public func widgetAccentable(_ accentable: Bool) -> some View { self }

    nonisolated public func widgetURL(_ url: URL?) -> some View { self }
}

extension Image {
    nonisolated public func widgetAccentedRenderingMode(_ renderingMode: WidgetAccentedRenderingMode?) -> some View { self }
}
