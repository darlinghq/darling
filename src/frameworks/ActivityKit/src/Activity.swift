import Foundation

public protocol ActivityAttributes: Decodable, Encodable {
	associatedtype ContentState: Decodable, Encodable, Hashable
}

public struct ActivityContent<State: Decodable & Encodable & Hashable> {
	public let state: State
	public let staleDate: Date?
	public let relevanceScore: Double

	public init(state: State, staleDate: Date?, relevanceScore: Double = 0.0) {
		self.state = state
		self.staleDate = staleDate
		self.relevanceScore = relevanceScore
	}
}

public struct PushType: Equatable {
	private enum Kind: Equatable {
		case token
		case channel(String)
	}
	private let kind: Kind

	public static var token: PushType { PushType(kind: .token) }
	public static func channel(_ name: String) -> PushType { PushType(kind: .channel(name)) }
}

public struct ActivityUIDismissalPolicy: Equatable, Sendable {
	private enum Kind: Equatable {
		case `default`
		case immediate
		case after(Date)
	}
	private let kind: Kind

	public static let `default` = ActivityUIDismissalPolicy(kind: .default)
	public static let immediate = ActivityUIDismissalPolicy(kind: .immediate)
	public static func after(_ date: Date) -> ActivityUIDismissalPolicy { ActivityUIDismissalPolicy(kind: .after(date)) }
}

/// Why a Live Activity did not start.
public enum ActivityAuthorizationError: Error {
	case attributesTooLarge
	case denied
	case globalMaximumExceeded
	case malformedActivityIdentifier
	case missingProcessIdentifier
	case persistenceFailure
	case reconnectNotPermitted
	case targetMaximumExceeded
	case unentitled
	case unsupported
	case unsupportedTarget
	case visibility
}

/// A Live Activity. Darling has no place to show one: a request fails with `unsupported`, so there is never an instance.
public class Activity<Attributes: ActivityAttributes> {
	public typealias ContentState = Attributes.ContentState

	public static var activities: [Activity<Attributes>] { [] }

	public static func request(
		attributes: Attributes, content: ActivityContent<ContentState>, pushType: PushType? = nil
	) throws -> Activity<Attributes> {
		throw ActivityAuthorizationError.unsupported
	}

	private init() {}

	public func update(_ content: ActivityContent<ContentState>) async {}

	public func end(_ content: ActivityContent<ContentState>?, dismissalPolicy: ActivityUIDismissalPolicy = .default) async {}

	/// Not documented. The name is imported by an application of macOS 26.
	public func endSync(_ content: ActivityContent<ContentState>?, dismissalPolicy: ActivityUIDismissalPolicy) {}
}

public final class ActivityAuthorizationInfo {
	public init() {}

	public var areActivitiesEnabled: Bool { false }
	public var frequentPushesEnabled: Bool { false }
}
