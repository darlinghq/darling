// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2027 Darling Developers

import Darwin
import Foundation
import RemoteConfiguration

@main
struct RemoteConfigurationTest {
	static var failures = 0

	static func expect(_ condition: Bool, _ message: String) {
		if !condition {
			fputs("FAIL: \(message)\n", stderr)
			failures += 1
		}
	}

	static func checkNames() {
		let path = "/System/Library/PrivateFrameworks/RemoteConfiguration.framework/Versions/A/RemoteConfiguration"
		guard let handle = dlopen(path, RTLD_NOW) else {
			expect(false, "dlopen failed: \(dlerror().map { String(cString: $0) } ?? "unknown")")
			return
		}
		let classes = ["CachePolicy", "ConfigurationManager", "ConfigurationSettings", "DebugOverrides", "DeviceInfo",
			"EndpointConfig", "NetworkActivity", "RequestInfo"]
		let fetch = "$sSo22RCConfigurationManagerC19RemoteConfigurationE011fetchSingleD08settings15networkActivity"
			+ "10Foundation4DataV13configuration_Says5Int64VG12treatmentIDsSays5Int32VG010segmentSetO0tSo0A8SettingsC_"
			+ "So09RCNetworkI0CycSgtYaKF"
		let symbols = classes.map { "OBJC_CLASS_$_RC" + $0 }
			+ [fetch, fetch + "Tu", "$sSo27RCEndpointConfigEnvironmentV19RemoteConfigurationE2QAABvgZ"]
		for symbol in symbols {
			expect(dlsym(handle, symbol) != nil, "missing symbol \(symbol)")
		}
	}

	static func fetch() async throws {
		let activity: () -> RCNetworkActivity = {
			expect(false, "networkActivity was called")
			return RCNetworkActivity()
		}
		_ = try await RCConfigurationManager().fetchSingleConfiguration(settings: RCConfigurationSettings(), networkActivity: activity)
	}

	static func main() async {
		checkNames()
		expect(RCEndpointConfigEnvironment.QA.darlingValue == 1, "environment value")

		// Twice: the second call must behave like the first, which logs.
		for _ in 0..<2 {
			do {
				try await fetch()
				expect(false, "fetch returned a configuration")
			} catch {
				let error = error as NSError
				expect(error.domain == "org.darlinghq.RemoteConfiguration" && error.code == 1, "unexpected error \(error)")
			}
		}

		let cancelled = Task {
			withUnsafeCurrentTask { $0?.cancel() }
			try await fetch()
		}
		do {
			try await cancelled.value
			expect(false, "cancelled fetch returned")
		} catch {
			expect(error is CancellationError, "cancelled fetch threw \(error)")
		}

		if failures != 0 {
			exit(1)
		}
		print("PASS")
	}
}
