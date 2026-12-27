// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
@_exported import HealthKit

extension HKHealthStore {
	/// Returns when the request was made, whatever the user answered. Throws if it could not be made.
	public func requestAuthorization(toShare typesToShare: Set<HKSampleType>, read typesToRead: Set<HKObjectType>) async throws {
		try await withCheckedThrowingContinuation { (continuation: CheckedContinuation<Void, any Error>) in
			requestAuthorization(toShare: typesToShare, read: typesToRead) { _, error in
				if let error {
					continuation.resume(throwing: error)
				} else {
					continuation.resume()
				}
			}
		}
	}
}

extension HKStateOfMind {
	public var labels: [Label] {
		__labels.compactMap { Label(rawValue: Int($0.intValue)) }
	}

	public var associations: [Association] {
		__associations.compactMap { Association(rawValue: Int($0.intValue)) }
	}

	public convenience init(
		date: Date, kind: Kind, valence: Double, labels: [Label], associations: [Association], metadata: [String: Any]? = [:]
	) {
		self.init(
			__date: date, kind: kind, valence: valence, labels: labels.map { NSNumber(value: $0.rawValue) },
			associations: associations.map { NSNumber(value: $0.rawValue) }, metadata: metadata)
	}
}
