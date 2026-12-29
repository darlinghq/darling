// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import FeatureFlags
import os

// GUESS: non-internal, non-Korea-SKU defaults on Darling.
public enum SystemInfo: Sendable {
	public static var isKoreaSKU: Bool { false }
	public static var isInternalBuild: Bool { false }
}

// GUESS: error thrown when withTimeout(_:block:) exceeds its deadline.
public enum FindMyBaseTimeoutError: Error, Sendable {
	case timedOut
}

// GUESS: races block against duration and cancels the losing task on completion.
public func withTimeout<T: Sendable>(
	_ duration: Duration,
	block: @escaping @Sendable () async throws -> T
) async throws -> T {
	try Task.checkCancellation()
	if duration <= .zero {
		throw FindMyBaseTimeoutError.timedOut
	}
	return try await withThrowingTaskGroup(of: T.self) { group in
		group.addTask {
			try await block()
		}
		group.addTask {
			try await Task.sleep(for: duration)
			throw FindMyBaseTimeoutError.timedOut
		}
		guard let result = try await group.next() else {
			throw FindMyBaseTimeoutError.timedOut
		}
		group.cancelAll()
		return result
	}
}

public func isFeatureEnabled(_ key: any FeatureFlagsKey) -> Bool {
	FeatureFlags.isFeatureEnabled(key)
}

public enum Feature: Sendable {
	public enum FindMy: FeatureFlagsKey, Sendable, Hashable {
		case spPlaySound
		case flyingUnicorn
		case spPlaySoundAll
		case separationAlerts
		case springfieldIntegration
		case baAirpods

		// GUESS: domain and feature names mapped to FeatureFlagsKey.
		public var domain: StaticString { "FindMy" }

		public var feature: StaticString {
			switch self {
			case .spPlaySound:
				return "spPlaySound"
			case .flyingUnicorn:
				return "flyingUnicorn"
			case .spPlaySoundAll:
				return "spPlaySoundAll"
			case .separationAlerts:
				return "separationAlerts"
			case .springfieldIntegration:
				return "springfieldIntegration"
			case .baAirpods:
				return "baAirpods"
			}
		}
	}
}

public extension OSAllocatedUnfairLock {
	func callAsFunction<R: Sendable>(_ body: @Sendable () throws -> R) rethrows -> R {
		try withLockUnchecked { _ in try body() }
	}
}

public extension Array where Element: Hashable {
	func uniqued() -> [Element] {
		var seen = Set<Element>()
		seen.reserveCapacity(count)
		var result: [Element] = []
		result.reserveCapacity(count)
		for element in self where seen.insert(element).inserted {
			result.append(element)
		}
		return result
	}
}
