// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

// GUESS: capability flags queried on FindMyMessaging destinations.
public enum MessagingCapability: Equatable, Hashable, Sendable {
	case supportsBeaconSharingV3
}

// GUESS: messaging destination validated from a non-empty identifier string.
public struct Destination: CustomStringConvertible, Sendable {
	public let description: String

	public init?(string: String) {
		let trimmed = string.trimmingCharacters(in: .whitespacesAndNewlines)
		guard !trimmed.isEmpty else {
			return nil
		}
		self.description = trimmed
	}
}

// GUESS: there is no FindMy messaging service here. No destination is registered, and a capability query, which would
// have to ask that service, throws NSFeatureUnsupportedError.
open class QueryController: @unchecked Sendable {
	let serviceName: String

	public init(serviceName: String) {
		self.serviceName = serviceName
	}

	open func isRegistered(destination: Destination) async -> Bool {
		return false
	}

	open func destinationHasCapabilityWithDataReloadIfRequired(
		destination: Destination,
		capability: MessagingCapability
	) async throws -> Bool {
		try Task.checkCancellation()
		throw NSError(domain: NSCocoaErrorDomain, code: NSFeatureUnsupportedError)
	}
}
