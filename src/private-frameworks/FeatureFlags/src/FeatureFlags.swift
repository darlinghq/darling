// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Clean-room FeatureFlags.framework. The module's 7 exported names (public SDK .tbd) give a protocol
// FeatureFlagsKey with two StaticString getters (domain, feature) and a free function
// isFeatureEnabled(_: any FeatureFlagsKey) -> Bool. The answer is the one the system feature-flag
// query gives for the key's domain/feature pair, i.e. libsystem_featureflags.

internal import FeatureFlagsShim

public protocol FeatureFlagsKey {
	var domain: StaticString { get }
	var feature: StaticString { get }
}

public func isFeatureEnabled(_ key: any FeatureFlagsKey) -> Bool {
	String(describing: key.domain).withCString { domain in
		String(describing: key.feature).withCString { feature in
			_os_feature_enabled_impl(domain, feature)
		}
	}
}
