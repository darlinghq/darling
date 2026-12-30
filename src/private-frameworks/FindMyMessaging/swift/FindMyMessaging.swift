// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

// GUESS: capability flags queried on FindMyMessaging destinations.
public enum MessagingCapability: Equatable, Hashable, Sendable {
	case supportsBeaconSharingV3
}

// GUESS: messaging destination validated from a non-empty identifier string.
public struct Destination: Equatable, Hashable, CustomStringConvertible, Sendable {
	public let description: String

	public init?(string: String) {
		let trimmed = string.trimmingCharacters(in: .whitespacesAndNewlines)
		guard !trimmed.isEmpty else {
			return nil
		}
		self.description = trimmed
	}
}

// GUESS: thread-safe in-memory registration and capability query controller.
open class QueryController: @unchecked Sendable {
	public let serviceName: String

	private let lock = NSLock()
	private var capabilitiesByDestination: [Destination: Set<MessagingCapability>] = [:]

	public init(serviceName: String) {
		self.serviceName = serviceName
	}

	private func withLock<T>(_ body: () -> T) -> T {
		lock.lock()
		defer { lock.unlock() }
		return body()
	}

	// GUESS: local-store mutator for registering a destination and its capabilities.
	public func register(
		destination: Destination,
		capabilities: Set<MessagingCapability> = []
	) {
		withLock {
			capabilitiesByDestination[destination] = capabilities
		}
	}

	// GUESS: local-store mutator for removing a destination registration.
	public func unregister(destination: Destination) {
		withLock {
			_ = capabilitiesByDestination.removeValue(forKey: destination)
		}
	}

	open func isRegistered(destination: Destination) async -> Bool {
		return withLock {
			capabilitiesByDestination[destination] != nil
		}
	}

	open func destinationHasCapabilityWithDataReloadIfRequired(
		destination: Destination,
		capability: MessagingCapability
	) async throws -> Bool {
		try Task.checkCancellation()
		return withLock {
			capabilitiesByDestination[destination]?.contains(capability) ?? false
		}
	}
}
