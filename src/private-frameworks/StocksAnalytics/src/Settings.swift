// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import TeaSettings

// GUESS: all keys and defaults. Analytics are off, since nothing is recorded.
private func value<A: Settable>(_ key: String, _ defaultValue: A) -> Setting<A> {
	Setting(key, defaultValue: defaultValue, domain: .standard, access: .public)
}

extension Settings {
	public struct Analytics2 {
		public struct Instrumentation {
			public static var ads: Setting<FeatureState> { value("instrumentationAds", FeatureState.disabled) }
		}

		public struct Debugging {
			public final class Jitter {
				public static var enablement: Setting<Bool> { value("jitterEnablement", false) }
				public static var lowerBound: Setting<Double> { value("jitterLowerBound", 0) }
				public static var upperBound: Setting<Double> { value("jitterUpperBound", 0) }
			}

			public static var jitterOverrides: Jitter { Jitter() }
			public static var batchDebugging: Setting<Bool> { value("batchDebugging", false) }
			public static var disableAnalytics: Setting<Bool> { value("disableAnalytics", true) }
			public static var sessionName: Setting<String> { value("sessionName", "") }
			public static var maxUploadRetryCount: Setting<Int> { value("maxUploadRetryCount", 0) }
			// One, as a batch of none would never be full.
			public static var batchSize: Setting<Int> { value("batchSize", 1) }
		}
	}
}
