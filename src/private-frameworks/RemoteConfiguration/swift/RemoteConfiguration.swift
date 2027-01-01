// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import RemoteConfigurationShim

// GUESS: QA environment identifier on RCEndpointConfigEnvironment.
public extension RCEndpointConfigEnvironment {
	static var QA: RCEndpointConfigEnvironment {
		return RCEndpointConfigEnvironment(rawValue: 1 << 2)
	}
}

// GUESS: async single-configuration fetch returning configured/empty JSON data and segment IDs.
public extension RCConfigurationManager {
	func fetchSingleConfiguration(
		settings: RCConfigurationSettings,
		networkActivity: (() -> RCNetworkActivity)?
	) async throws -> (configuration: Data, treatmentIDs: [Int64], segmentSetIDs: [Int32]) {
		try Task.checkCancellation()
		let activity = networkActivity?()
		activity?.start()
		var succeeded = false
		defer {
			activity?.complete(withSuccess: succeeded)
		}

		let data = fallbackConfigurationData ?? Data("{}".utf8)
		var segmentSetIDs: [Int32] = []
		if let overrides = settings.debugOverrides {
			if let overrideIDs = overrides.overrideSegmentSetIDs {
				segmentSetIDs.append(contentsOf: overrideIDs.map { $0.int32Value })
			}
			if let additionalIDs = overrides.additionalSegmentSetIDs {
				segmentSetIDs.append(contentsOf: additionalIDs.map { $0.int32Value })
			}
		}
		succeeded = true
		return (configuration: data, treatmentIDs: [], segmentSetIDs: segmentSetIDs)
	}
}
