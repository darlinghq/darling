// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Darwin
import Foundation
import RemoteConfiguration
import RemoteConfigurationShim

private var passed = 0
private var failures = 0

private func check(_ condition: Bool, _ label: String) {
	if condition {
		passed += 1
	} else {
		fputs("FAIL: \(label)\n", stderr)
		failures += 1
	}
}

private final class TrackingNetworkActivity: RCNetworkActivity {
	var started = 0
	var completed = 0
	var lastSuccess: Bool?

	override func start() {
		started += 1
	}

	override func complete(withSuccess success: Bool) {
		completed += 1
		lastSuccess = success
	}
}

@main
struct RemoteConfigurationAPITest {
	static func main() async {
		do {
			try await runAll()
		} catch {
			fputs("FAIL: unexpected error: \(error)\n", stderr)
			failures += 1
		}
		if failures == 0 {
			print("PASS: remoteconfiguration_api (\(passed)/\(passed) checks)")
			exit(0)
		} else {
			fputs("FAIL: remoteconfiguration_api (\(passed) passed, \(failures) failed)\n", stderr)
			exit(1)
		}
	}

	static func runAll() async throws {
		// 1. RCEndpointConfigEnvironment.QA
		let qa = RCEndpointConfigEnvironment.QA
		check(qa.rawValue == (1 << 2), "RCEndpointConfigEnvironment.QA rawValue")

		// 2. ObjC model classes & factory methods
		let defaultPolicy = RCCachePolicy.default()
		let ignorePolicy = RCCachePolicy.ignore()
		check(defaultPolicy.requestCachePolicy == 0 && ignorePolicy.requestCachePolicy == 1, "RCCachePolicy factories")

		let endpoint = RCEndpointConfig()
		endpoint.environment = .QA
		endpoint.qaURL = URL(string: "https://example.invalid/qa")
		check(endpoint.environment == .QA && endpoint.qaURL?.absoluteString == "https://example.invalid/qa", "RCEndpointConfig properties")

		let reqInfo = RCRequestInfo()
		reqInfo.requestKey = "app-config"
		reqInfo.responseKey = "config"
		reqInfo.cachePolicy = defaultPolicy
		reqInfo.additionalChangeTags = ["v1"]
		check(reqInfo.requestKey == "app-config" && reqInfo.additionalChangeTags == ["v1"], "RCRequestInfo properties")

		let device = RCDeviceInfo.default()
		check(device.deviceType == "Mac" && !(device.osVersion ?? "").isEmpty, "RCDeviceInfo default")

		let overrides = RCDebugOverrides.default()
		overrides.overrideSegmentSetIDs = [NSNumber(value: 10), NSNumber(value: 20)]
		overrides.additionalSegmentSetIDs = [NSNumber(value: 30)]
		overrides.ignoreCache = true

		let settings = RCConfigurationSettings()
		settings.requestInfos = [reqInfo]
		settings.userID = "user-1"
		settings.storefrontID = "143441"
		settings.bundleID = "com.example.test"
		settings.deviceInfo = device
		settings.debugOverrides = overrides
		check(settings.requestInfos.count == 1 && settings.bundleID == "com.example.test", "RCConfigurationSettings fields")

		let actNil = RCNetworkActivity(domain: 7, label: 11, parentToken: nil)
		let actTok = RCNetworkActivity(domain: 9, label: 13, parentToken: Data([1, 2, 3]))
		check(actNil.domain == 7 && actNil.label == 11 && actTok.domain == 9 && actTok.label == 13, "RCNetworkActivity factory")

		// 3. fetchSingleConfiguration with default JSON + networkActivity + segment overrides
		let manager = RCConfigurationManager()
		let tracker = TrackingNetworkActivity()
		var activityFactoryCalls = 0
		let result = try await manager.fetchSingleConfiguration(settings: settings) {
			activityFactoryCalls += 1
			return tracker
		}
		check(activityFactoryCalls == 1 && tracker.started == 1 && tracker.completed == 1 && tracker.lastSuccess == true,
			"networkActivity lifecycle called")
		check(String(data: result.configuration, encoding: .utf8) == "{}", "default offline configuration JSON")
		check(result.treatmentIDs.isEmpty, "default treatmentIDs empty")
		check(result.segmentSetIDs == [10, 20, 30], "segmentSetIDs propagated from debugOverrides")

		// 4. Custom fallbackConfigurationData + nil networkActivity
		let customPayload = Data("{\"enabled\":true}".utf8)
		manager.fallbackConfigurationData = customPayload
		let plainSettings = RCConfigurationSettings()
		let result2 = try await manager.fetchSingleConfiguration(settings: plainSettings, networkActivity: nil)
		check(result2.configuration == customPayload && result2.segmentSetIDs.isEmpty, "fallbackConfigurationData + nil activity")

		// 5. Shared manager singleton + deterministic cancellation check inside fetchSingleConfiguration
		check(RCConfigurationManager.shared() === RCConfigurationManager.shared(), "RCConfigurationManager.shared() singleton")

		let cancelledResult: Bool = await {
			var cancelledActivityCalls = 0
			let task = Task { () -> Bool in
				while !Task.isCancelled {
					try? await Task.sleep(nanoseconds: 1_000_000)
				}
				do {
					_ = try await manager.fetchSingleConfiguration(settings: plainSettings) {
						cancelledActivityCalls += 1
						return TrackingNetworkActivity()
					}
					return false
				} catch is CancellationError {
					return cancelledActivityCalls == 0
				} catch {
					return false
				}
			}
			task.cancel()
			return await task.value
		}()
		check(cancelledResult, "fetchSingleConfiguration respects Task cancellation without invoking networkActivity")

		// 6. Unknown ObjC instance, class, and initializer selector forwarding safety across all 8 classes
		let handle = dlopen(nil, RTLD_NOW)
		check(handle != nil, "dlopen(nil) succeeded")
		defer {
			if let h = handle {
				dlclose(h)
			}
		}
		if let msgSendPtr = dlsym(handle, "objc_msgSend") {
			typealias ZeroArgMsgSend = @convention(c) (AnyObject, Selector) -> UnsafeRawPointer?
			let sendZeroArg = unsafeBitCast(msgSendPtr, to: ZeroArgMsgSend.self)
			let unknownInstSel = NSSelectorFromString("rc_unimplementedInstanceSelector")
			let unknownClassSel = NSSelectorFromString("rc_unimplementedClassSelector")
			let instances: [NSObject] = [
				defaultPolicy, endpoint, reqInfo, device, overrides, settings, actNil, manager
			]
			for inst in instances {
				check(sendZeroArg(inst, unknownInstSel) == nil, "Unknown instance selector on \(type(of: inst)) forwards to nil")
				let clsObj: AnyObject = type(of: inst)
				check(sendZeroArg(clsObj, unknownClassSel) == nil, "Unknown class selector on \(type(of: inst)) forwards to nil")
			}
		} else {
			check(false, "dlsym(objc_msgSend) succeeded")
		}
		let allocU: Unmanaged<AnyObject>? = (RCConfigurationSettings.self as AnyObject).perform(NSSelectorFromString("alloc"))
		let initU: Unmanaged<AnyObject>? = allocU?.takeUnretainedValue().perform(NSSelectorFromString("initWithUnknownPrivateKey:"), with: "v1")
		let initObj = initU?.takeRetainedValue() as? RCConfigurationSettings
		check(initObj != nil && initObj!.requestInfos.isEmpty, "Unknown init... selector returns initialized object")

		// 7. Verify all 11 exported symbols via dlsym
		let requiredSymbols = [
			"OBJC_CLASS_$_RCCachePolicy",
			"OBJC_CLASS_$_RCConfigurationManager",
			"OBJC_CLASS_$_RCConfigurationSettings",
			"OBJC_CLASS_$_RCDebugOverrides",
			"OBJC_CLASS_$_RCDeviceInfo",
			"OBJC_CLASS_$_RCEndpointConfig",
			"OBJC_CLASS_$_RCNetworkActivity",
			"OBJC_CLASS_$_RCRequestInfo",
			"$sSo22RCConfigurationManagerC19RemoteConfigurationE011fetchSingleD08settings15networkActivity10Foundation4DataV13configuration_Says5Int64VG12treatmentIDsSays5Int32VG010segmentSetO0tSo0A8SettingsC_So09RCNetworkI0CycSgtYaKF",
			"$sSo22RCConfigurationManagerC19RemoteConfigurationE011fetchSingleD08settings15networkActivity10Foundation4DataV13configuration_Says5Int64VG12treatmentIDsSays5Int32VG010segmentSetO0tSo0A8SettingsC_So09RCNetworkI0CycSgtYaKFTu",
			"$sSo27RCEndpointConfigEnvironmentV19RemoteConfigurationE2QAABvgZ",
		]
		for sym in requiredSymbols {
			check(dlsym(handle, sym) != nil, "dlsym(\(sym))")
		}
	}
}
