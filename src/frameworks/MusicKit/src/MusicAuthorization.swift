/// The permission of the user to access their Apple Music data.
///
/// Darling has no Apple Music service and nobody to ask, so the status is always `restricted`.
public struct MusicAuthorization {
	public enum Status: String, Sendable {
		case notDetermined
		case denied
		/// Not available on this device, and the user cannot change that.
		case restricted
		case authorized
	}

	public static var currentStatus: Status { .restricted }

	public static func request() async -> Status { currentStatus }
}
