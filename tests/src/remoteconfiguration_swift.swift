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

	static let classNames = ["CachePolicy", "ConfigurationManager", "ConfigurationSettings", "DebugOverrides", "DeviceInfo",
		"EndpointConfig", "NetworkActivity", "RequestInfo"]

	static func checkNames() {
		let path = "/System/Library/PrivateFrameworks/RemoteConfiguration.framework/Versions/A/RemoteConfiguration"
		guard let handle = dlopen(path, RTLD_NOW) else {
			expect(false, "dlopen failed: \(dlerror().map { String(cString: $0) } ?? "unknown")")
			return
		}
		let fetch = "$sSo22RCConfigurationManagerC19RemoteConfigurationE011fetchSingleD08settings15networkActivity"
			+ "10Foundation4DataV13configuration_Says5Int64VG12treatmentIDsSays5Int32VG010segmentSetO0tSo0A8SettingsC_"
			+ "So09RCNetworkI0CycSgtYaKF"
		let symbols = classNames.map { "OBJC_CLASS_$_RC" + $0 }
			+ [fetch, fetch + "Tu", "$sSo27RCEndpointConfigEnvironmentV19RemoteConfigurationE2QAABvgZ"]
		for symbol in symbols {
			expect(dlsym(handle, symbol) != nil, "missing symbol \(symbol)")
		}
	}

	static func send(_ target: NSObjectProtocol, _ selector: String) -> AnyObject? {
		// perform is declared never nil, so the optimiser drops a nil check on its result: compare the word.
		let word = unsafeBitCast(target.perform(NSSelectorFromString(selector)), to: UInt.self)
		guard word != 0 else { return nil }
		return Unmanaged<AnyObject>.fromOpaque(UnsafeRawPointer(bitPattern: word)!).takeUnretainedValue()
	}

	// Made-up messages: without forwarding, each of these ends the test with an exception.
	static func checkForwarding() {
		for name in classNames {
			guard let type = NSClassFromString("RC" + name),
				let cls = (type as AnyObject) as? NSObjectProtocol,
				let allocated = send(cls, "alloc") as? NSObject
			else {
				expect(false, "no class RC\(name)")
				continue
			}
			expect(send(cls, "darlingMadeUpFactory") == nil, "RC\(name) class message")
			let made = send(allocated, "initWithDarlingMadeUpValue:")
			expect(made === allocated, "RC\(name) initializer")
			expect(send(allocated, "darlingMadeUpMessage") == nil, "RC\(name) instance message")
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
		checkForwarding()
		expect(RCEndpointConfigEnvironment.QA.darlingValue == 0, "environment value")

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
