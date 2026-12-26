// Darling has no Control Center that hosts the controls of an application, so a request to reload them has nothing to
// act on and returns.
public class ControlCenter: @unchecked Sendable {
    public static let shared = ControlCenter()

    private init() {}

    public func reloadControls(ofKind kind: String) {}

    public func reloadAllControls() {}
}
