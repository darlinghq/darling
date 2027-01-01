// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

import Foundation

extension RCEndpointConfigEnvironment {
	// GUESS: the value behind the imported name QA is not known. 0 is safe for a caller that treats the type as a string
	// enumeration, which retains and releases what it gets: it is nil then.
	public static var QA: RCEndpointConfigEnvironment { RCEndpointConfigEnvironment(darlingValue: 0) }
}

private let logFetchStub: Void = NSLog("Stub called: RCConfigurationManager.fetchSingleConfiguration(settings:networkActivity:), nothing is fetched")

extension RCConfigurationManager {
	// Stub: there is no configuration to fetch. networkActivity is not called, as its result has no known use.
	public func fetchSingleConfiguration(
		settings: RCConfigurationSettings,
		networkActivity: (() -> RCNetworkActivity)?
	) async throws -> (configuration: Data, treatmentIDs: [Int64], segmentSetIDs: [Int32]) {
		try Task.checkCancellation()
		_ = logFetchStub
		throw NSError(domain: "org.darlinghq.RemoteConfiguration", code: 1,
			userInfo: [NSLocalizedDescriptionKey: "Darling cannot fetch remote configurations."])
	}
}
