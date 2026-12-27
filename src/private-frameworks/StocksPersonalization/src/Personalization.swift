// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Clean-room StocksPersonalization.framework. There is no public documentation: the types and signatures come
// from the names that applications import.

import TeaSettings

// GUESS: the keys, and that both are off.
private func flag(_ key: String) -> Setting<Bool> {
	Setting(key, defaultValue: false, domain: .standard, access: .public)
}

extension Settings {
	public struct UserEventHistory {
		public static var verboseLoggingEnabled: Setting<Bool> { flag("verboseLoggingEnabled") }
	}

	public struct ComputationalGraph {
		public static var supplyConfigurationFromUserDefaults: Setting<Bool> { flag("supplyConfigurationFromUserDefaults") }
	}
}

// Its conformance to TeaFoundation.BundleAssemblyType is missing with that protocol.
public final class Assembly {
	public init() {}
}
