// How the system draws a widget. Without a widget host nothing is ever drawn in another mode than fullColor.
public struct WidgetRenderingMode: Equatable, CustomStringConvertible, Sendable {
    private enum Mode { case fullColor, accented, vibrant }

    private let mode: Mode

    public static var fullColor: WidgetRenderingMode { WidgetRenderingMode(mode: .fullColor) }
    public static var accented: WidgetRenderingMode { WidgetRenderingMode(mode: .accented) }
    public static var vibrant: WidgetRenderingMode { WidgetRenderingMode(mode: .vibrant) }

    public var description: String { String(describing: mode) }
}
