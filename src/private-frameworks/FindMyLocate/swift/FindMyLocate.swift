// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Darwin

// GUESS: ClientOrigin cases beyond .other are not among the imported symbols.
public enum ClientOrigin: Sendable, Hashable {
	case other
}

public struct RequestOrigin: Sendable, Hashable {
	public let origin: ClientOrigin

	public init(_ origin: ClientOrigin) {
		self.origin = origin
	}
}

public struct ClientID: Sendable, Hashable {
	// GUESS: ConnectionType cases beyond .xpc are not among the imported symbols.
	public enum ConnectionType: Sendable, Hashable {
		case xpc
	}

	public let identifier: String?
	public let connectionType: ConnectionType

	public init(identifier: String?, connectionType: ConnectionType) {
		self.identifier = identifier
		self.connectionType = connectionType
	}
}

public enum FriendshipExpiration: Sendable, Hashable, CustomStringConvertible {
	case forever
	case oneHour
	case endOfDay

	// GUESS: textual representation of expiration cases.
	public var description: String {
		switch self {
		case .forever:
			return "forever"
		case .oneHour:
			return "oneHour"
		case .endOfDay:
			return "endOfDay"
		}
	}
}

public struct Fence: Sendable {
	public struct MonitorRegion: Sendable {
		// GUESS: geofence radius bounds in meters.
		public static let minimumRadius: Double = 100.0
		public static let maximumRadius: Double = 100_000.0
	}

	// GUESS: raw integer codes and error domain string.
	public enum Error: Int, Swift.Error, Equatable, Sendable {
		case noMeDevice = 1
		case appUpgradeNeeded = 2

		public static let errorDomain: String = "FindMyLocate.Fence.Error"
	}
}

public struct Handle: Hashable, CustomStringConvertible, Sendable {
	public let identifier: String
	public let prettyName: String?
	public let contactIdentifier: String?
	public let serverID: String?
	public let pushIdentifiers: [String]
	public let expiresByGroupId: [String: Double]
	public let siblingIdentifiers: [String]
	public let favoriteOrder: String?

	public init(
		withID identifier: String,
		serverID: String?,
		pushIdentifiers: [String],
		expiresByGroupId: [String: Double],
		siblingIdentifiers: [String],
		favoriteOrder: String?
	) {
		self.identifier = identifier
		self.prettyName = nil
		self.contactIdentifier = nil
		self.serverID = serverID
		self.pushIdentifiers = pushIdentifiers
		self.expiresByGroupId = expiresByGroupId
		self.siblingIdentifiers = siblingIdentifiers
		self.favoriteOrder = favoriteOrder
	}

	// GUESS: Handle equality and hashing key on identifier.
	public static func == (lhs: Handle, rhs: Handle) -> Bool {
		lhs.identifier == rhs.identifier
	}

	public func hash(into hasher: inout Hasher) {
		hasher.combine(identifier)
	}

	public var hashValue: Int {
		var hasher = Hasher()
		hash(into: &hasher)
		return hasher.finalize()
	}

	public var description: String {
		prettyName ?? identifier
	}
}

public struct Friend: Sendable, Hashable {
	public let handle: Handle

	public init(handle: Handle) {
		self.handle = handle
	}
}

public enum FriendStreamChange: Sendable, Hashable {
	case added(Friend)
	case removed(Friend)
}

public struct Location: Hashable, CustomStringConvertible, Sendable {
	public let latitude: Double
	public let longitude: Double
	public let timestamp: Double

	public init(latitude: Double, longitude: Double, timestamp: Double) {
		self.latitude = latitude
		self.longitude = longitude
		self.timestamp = timestamp
	}

	public static func == (lhs: Location, rhs: Location) -> Bool {
		lhs.latitude == rhs.latitude
			&& lhs.longitude == rhs.longitude
			&& lhs.timestamp == rhs.timestamp
	}

	public func hash(into hasher: inout Hasher) {
		hasher.combine(latitude)
		hasher.combine(longitude)
		hasher.combine(timestamp)
	}

	public var hashValue: Int {
		var hasher = Hasher()
		hash(into: &hasher)
		return hasher.finalize()
	}

	public var description: String {
		"Location(latitude: \(latitude), longitude: \(longitude), timestamp: \(timestamp))"
	}
}

private final class MutexLock: @unchecked Sendable {
	private let mutex: UnsafeMutablePointer<pthread_mutex_t>

	init() {
		mutex = UnsafeMutablePointer<pthread_mutex_t>.allocate(capacity: 1)
		mutex.initialize(to: pthread_mutex_t())
		let rc = pthread_mutex_init(mutex, nil)
		precondition(rc == 0, "pthread_mutex_init failed: \(rc)")
	}

	deinit {
		let rc = pthread_mutex_destroy(mutex)
		precondition(rc == 0, "pthread_mutex_destroy failed: \(rc)")
		mutex.deinitialize(count: 1)
		mutex.deallocate()
	}

	func withLock<T>(_ body: () -> T) -> T {
		let lockRC = pthread_mutex_lock(mutex)
		precondition(lockRC == 0, "pthread_mutex_lock failed: \(lockRC)")
		defer {
			let unlockRC = pthread_mutex_unlock(mutex)
			precondition(unlockRC == 0, "pthread_mutex_unlock failed: \(unlockRC)")
		}
		return body()
	}
}

// GUESS: Darling has no Find My daemon; Session tracks active friend update streams cleanly
// and returns empty location/friend collections without failing callers.
public final class Session: @unchecked Sendable {
	private let origin: RequestOrigin
	private let lock = MutexLock()
	private var nextStreamID: UInt64 = 0
	private var activeStreams: [UInt64: AsyncStream<FriendStreamChange>.Continuation] = [:]

	public init(_ origin: RequestOrigin) async {
		self.origin = origin
	}

	deinit {
		finishAllStreams()
	}

	private func finishAllStreams() {
		let streams = lock.withLock { () -> [AsyncStream<FriendStreamChange>.Continuation] in
			let values = Array(activeStreams.values)
			activeStreams.removeAll()
			return values
		}
		for continuation in streams {
			continuation.finish()
		}
	}

	public func locations(for handles: [Handle], reverseGeocode: Bool) async throws -> [Handle: Location] {
		_ = (handles, reverseGeocode, origin)
		return [:]
	}

	public func latestLocations(
		for handles: [Handle],
		includeAddress: Bool,
		clientID: ClientID
	) async throws -> [Handle: Location] {
		_ = (handles, includeAddress, clientID, origin)
		return [:]
	}

	public func friendsSharingLocationsWithMe(
		filter: @Sendable (Friend) -> Bool
	) async throws -> [Friend] {
		_ = (filter, origin)
		return []
	}

	public func startUpdatingFriends(
		receiveInitialUpdates: Bool
	) async throws -> AsyncStream<FriendStreamChange> {
		_ = receiveInitialUpdates
		return AsyncStream { continuation in
			let id = lock.withLock { () -> UInt64 in
				nextStreamID &+= 1
				let id = nextStreamID
				activeStreams[id] = continuation
				return id
			}
			continuation.onTermination = { [weak self] _ in
				guard let self else { return }
				_ = self.lock.withLock {
					self.activeStreams.removeValue(forKey: id)
				}
			}
		}
	}

	public func stopUpdatingFriends() async throws {
		finishAllStreams()
	}
}
