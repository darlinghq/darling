// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Guest test for FeatureFlags.framework: isFeatureEnabled(_:) must give the same answer as the system
// feature-flag query (libsystem_featureflags) for the key's domain/feature pair. Run with tests/src/featureflags.sh.
import FeatureFlags
import Darwin
import FeatureFlagsShim

struct Key: FeatureFlagsKey {
	let domain: StaticString
	let feature: StaticString
}

var failures = 0

func check(_ key: Key) {
	let expected = _os_feature_enabled_impl(key.domain.utf8Start.withMemoryRebound(to: CChar.self, capacity: 1) { $0 },
	                                key.feature.utf8Start.withMemoryRebound(to: CChar.self, capacity: 1) { $0 })
	let actual = isFeatureEnabled(key)
	if actual == expected {
		print("PASS \(key.domain)/\(key.feature) -> \(actual)")
	} else {
		print("FAIL \(key.domain)/\(key.feature): isFeatureEnabled \(actual), system query \(expected)")
		failures += 1
	}
}

// A pair the system query answers YES for, one it answers NO for, and an unknown pair.
check(Key(domain: "Foundation", feature: "NSSwiftURL"))
check(Key(domain: "Notes", feature: "NoSuchFeature"))
check(Key(domain: "NoSuchDomain", feature: "NoSuchFeature"))
check(Key(domain: "", feature: ""))

// The Swift API is compared with the C query's answer for this pair (YES, from black-box probe P35 of the C query).
if !isFeatureEnabled(Key(domain: "Foundation", feature: "NSSwiftURL")) {
	print("FAIL Foundation/NSSwiftURL expected YES (the C query's probed answer, P35)")
	failures += 1
}
if isFeatureEnabled(Key(domain: "NoSuchDomain", feature: "NoSuchFeature")) {
	print("FAIL unknown pair expected NO")
	failures += 1
}

print(failures == 0 ? "ALL PASS" : "\(failures) FAILURES")
exit(failures == 0 ? 0 : 1)
