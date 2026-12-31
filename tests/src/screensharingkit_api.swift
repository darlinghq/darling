// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Regression test for ScreenSharingKit.framework (562/562 Swift exports).
// Prints PASS when all checks succeed; exit code is the number of failed checks.

import Combine
import CoreGraphics
import Darwin
import Foundation
import Network
import os
import QuartzCore
import ScreenContinuityServices
import ScreenSharingKit
import UniformTypeIdentifiers

private final class StubLaunchRequestAuthority: LaunchRequestAuthority {
	var currentLaunchRequest: ContinuityLaunchRequest?
	private let subject = PassthroughSubject<ContinuityLaunchRequest, Never>()
	var requests: AnyPublisher<ContinuityLaunchRequest, Never> { subject.eraseToAnyPublisher() }
	func checkForLaunchRequest() {}
	func haveProcessedCurrentLaunchRequest() { currentLaunchRequest = nil }
}

private final class SilentContinuityDevicePrimitives: ContinuityDevicePrimitives {
	private let subject = PassthroughSubject<ContinuityDeviceInfo, Never>()
	var continuityDeviceChangedPublisher: AnyPublisher<ContinuityDeviceInfo, Never> {
		subject.eraseToAnyPublisher()
	}
}

@main
struct ScreenSharingKitAPITest {
	static func main() async {
		var failures: Int32 = 0
		var passed: Int32 = 0
		func check(_ condition: Bool, _ label: String, _ line: Int = #line) {
			if !condition {
				print("FAIL line \(line): \(label)")
				failures += 1
			} else {
				passed += 1
			}
		}

		// 1. Feature flags, preference keys, telemetry payload, enums & errors
		_ = FeatureFlagsBackedFeatureFlagPrimitives().isFeatureEnabled(.RemoteTextInput)
		_ = FeatureFlagsBackedFeatureFlagPrimitives().isFeatureEnabled(.AppLaunch)
		check(!AppPreferenceKeys.isAuthFrequencySet.isEmpty && !AppPreferenceKeys.Debug.showDebugMenu.isEmpty, "AppPreferenceKeys")
		check(!TaskTimeoutsDisabledKey.isEmpty, "TaskTimeoutsDisabledKey")
		let payload = telemetryPayload("msg", ServerError.deviceIneligible)
		check((payload["message"] as? String) == "msg" && payload["error"] != nil, "telemetryPayload")
		check(ServerError.deviceIneligible != .inactivityTimeout, "ServerError Equatable")
		let authErr = RemoteAuthenticationError.timeoutReached(reason: "expired")
		check(authErr.failureReason == "expired" && authErr.errorDescription?.contains("expired") == true, "RemoteAuthenticationError")
		check(RemoteAuthenticationError.macLocked == .macLocked, "RemoteAuthenticationError Equatable")
		check(SceneInteractorBlockedReasons.cameraInUse.rawValue == "cameraInUse", "SceneInteractorBlockedReasons")
		check(Capabilities.dragAndDrop.union(.accessibility).contains(.accessibility), "Capabilities OptionSet")

		// 2. Device & RTI models
		let dev = ContinuityDevice(
			identifier: "dev-1",
			name: "Test Device",
			remoteScreenSupported: true,
			remoteScreenPaired: true,
			modelTypeIdentifier: UTType.data,
			marketingName: "Phone",
			isBlocked: false,
			size: CGSize(width: 390, height: 844),
			scale: 3.0,
			cornerRadius: 47.0
		)
		check(dev.identifier == "dev-1" && dev.screenInfo?.size == CGSize(width: 390, height: 844) && dev.screenInfo?.cornerRadius == 47.0, "ContinuityDevice + DeviceScreenInfo")
		let devInfo = ContinuityDeviceInfo(continuityDevice: dev, configuredDevices: [dev], isContinuityEnabled: true)
		check(devInfo.continuityDevice == dev && devInfo.configuredDevices.count == 1 && devInfo.isContinuityEnabled == true, "ContinuityDeviceInfo")
		let timeouts = TimeoutPrimitives.defaultForBuildConfiguration()
		check(Int(timeouts.shortDurationInSeconds) < Int(timeouts.longDurationInSeconds), "TimeoutPrimitives")
		let rtiMsg = RTIMessage(sessionID: UUID(), sessionState: .sessionDidPause(reason: "bg"))
		check(rtiMsg.sessionState == .sessionDidPause(reason: "bg"), "RTIMessage + RTISessionState")

		// 3. Logger, Task.withTimeout, GuaranteedCalledCompletion, ActivityAssertionManager, HIDDebugInfo
		Logger.app.debugMarker("dbg")
		Logger.hid.logMarker("hid")
		Logger.rti.errorMarker(TaskTimeoutError.timedOut)

		let fastResult = try? await Task.withTimeout(duration: .seconds(5), clock: ContinuousClock()) {
			return 42
		}
		check(fastResult == 42, "Task.withTimeout completes normally")
		do {
			_ = try await Task.withTimeout(duration: .milliseconds(30), clock: ContinuousClock()) {
				try await Task.sleep(nanoseconds: 5_000_000_000)
				return 1
			}
			check(false, "Task.withTimeout should time out")
		} catch TaskTimeoutError.timedOut {
			check(true, "Task.withTimeout throws timedOut")
		} catch {
			check(false, "Task.withTimeout unexpected error: \(error)")
		}

		var completionCalls = 0
		do {
			let gcc = GuaranteedCalledCompletion { completionCalls += 1 }
			gcc.call()
			gcc.call()
		}
		check(completionCalls == 1, "GuaranteedCalledCompletion invokes exactly once")

		var deinitCalls = 0
		do {
			_ = GuaranteedCalledCompletion { deinitCalls += 1 }
		}
		check(deinitCalls == 1, "GuaranteedCalledCompletion invokes on deinit")

		let assertions = ActivityAssertionManager()
		var activityHistory: [Bool] = []
		let cancellable = assertions.occurringActivityPublisher.sink { activityHistory.append($0) }
		do {
			let a1 = assertions.takeAssertion()
			let a2 = assertions.takeAssertion()
			_ = (a1, a2)
		}
		cancellable.cancel()
		check(activityHistory.first == false && activityHistory.contains(true) && activityHistory.last == false, "ActivityAssertionManager lifecycle")

		let dbg = HIDDebugInfo()
		dbg.receivedNSEvent()
		dbg.updatedHIDInputDevices([1, 2])
		dbg.receivedHIDReportForServiceID(1)
		let pkgLayer = CAPackageViewLayer()
		let childLayer = CALayer()
		pkgLayer.packageLayer = childLayer
		pkgLayer.packageLayer = childLayer
		check(pkgLayer.sublayers?.contains(childLayer) == true, "CAPackageViewLayer")
		pkgLayer.packageLayer = pkgLayer
		check(pkgLayer.sublayers?.contains(pkgLayer) != true, "CAPackageViewLayer rejects self-sublayer")

		// 4. Concrete primitives & vendors
		let defaults = MockUserDefaultsPrimitives()
		defaults.set(7, forKey: "n")
		defaults.set(true, forKey: "b")
		defaults.set("42", forKey: "s_int")
		defaults.set("YES", forKey: "s_bool")
		defaults.set(NSNumber(value: 9), forKey: "ns_num")
		check(defaults.integer(forKey: "n") == 7 && defaults.bool(forKey: "b", internalOnly: false) == true, "MockUserDefaultsPrimitives")
		check(defaults.integer(forKey: "s_int") == 42 && defaults.bool(forKey: "s_bool") && defaults.integer(forKey: "ns_num") == 9, "MockUserDefaultsPrimitives coercions")
		let checker = MobileStoreDemoBackedDemoCheckerPrimitives()
		let udVendor = DemoModeCheckingUserDefaultsPrimitivesVendor(
			demoModeChecker: checker,
			demoModeIsEnabledPrimitives: DemoModeUserDefaultsPrimitives(),
			demoModeIsDisabledPrimitives: defaults
		)
		check(udVendor.vend().integer(forKey: "n") == 7, "DemoModeCheckingUserDefaultsPrimitivesVendor")

		let hid = UHIDBackedHIDServicePrimitives()
		check(hid.basicKeyboardAndMouseServiceProperties().count == 2, "HIDServicePrimitives")
		let localAuth = LocalAuthenticationManager()
		check(localAuth.canAuthorize && !localAuth.isAutomaticAuthenticationEnabled, "LocalAuthenticationManager initial")
		try? await localAuth.enableAutomaticAuthentication(true)
		check(localAuth.isAutomaticAuthenticationEnabled, "LocalAuthenticationManager enableAutomaticAuthentication")
		let remoteVendor = ContinuityDeviceBackedRemoteAuthenticationPrimitivesVendor()
		let remoteAuth = remoteVendor.vend(with: dev)
		try? await remoteAuth.pairDeviceForMacUnlock()
		let paired = (try? await remoteAuth.isDevicePairedForMacUnlock()) ?? false
		check(paired, "RemoteAuthenticationPrimitives pairing")

		let captureMonitor = SkyLightBackedLocalWindowCaptureMonitor()
		await captureMonitor.replayCaptureStateIfLastKnown(is: .screenShot)
		let capSeq = await captureMonitor.startMonitoring(for: 1)
		var capValues: [LocalWindowCaptureType] = []
		for await v in capSeq { capValues.append(v) }
		check(capValues == [.screenShot], "LocalWindowCaptureMonitor replay")

		let notifPrefs = NotificationSettingsBackedRemoteNotificationsPrimitives()
		notifPrefs.allowNotificationsFromiPhone = true
		check(notifPrefs.allowNotificationsFromiPhone, "RemoteNotificationsPrimitives")

		let icloudNeedsRepair = (try? await CDPStateControllerBackediCloudHealthPrimitives().iCloudHealthNeedsRepair()) ?? true
		check(!icloudNeedsRepair, "CDPStateControllerBackediCloudHealthPrimitives")

		let nwMon = NWPathMonitorBackedNetworkStatusMonitor(monitor: NWPathMonitor())
		nwMon.startMonitoringNetwork()
		nwMon.startMonitoringNetwork()
		nwMon.stopMonitoringNetwork()

		let scsDev = ScreenContinuityServicesBackedContinuityDevicePrimitives(fetchUnlockabilityStatus: false)
		let currentInfo = await scsDev.currentContinuityDeviceInfo(timeout: .seconds(1))
		check(currentInfo != nil && currentInfo?.isContinuityEnabled == false, "ContinuityDevicePrimitives.currentContinuityDeviceInfo value")
		let silentDev = SilentContinuityDevicePrimitives()
		let timedOutInfo = await silentDev.currentContinuityDeviceInfo(timeout: .milliseconds(30))
		check(timedOutInfo == nil, "ContinuityDevicePrimitives.currentContinuityDeviceInfo timeout")

		// 5. ScreenSharingSession actor & vendor
		let sessionVendor = MediaTransportBackedScreenSharingSessionVendor(
			thisDeviceIdentifier: UUID(),
			timeoutPrimitives: timeouts,
			mediaTransportClientSessionVendor: ContinuityDeviceBackedMediaTransportClientSessionVendor(
				userDefaults: defaults,
				timeoutPrimitives: timeouts
			),
			localDeviceInformationPrimitives: MobileGestaltBackedLocalDeviceInformationPrimitives(),
			hidServicePrimitives: hid,
			launchRequestAuthority: StubLaunchRequestAuthority(),
			telemetryVendor: AppTelemetryVendor(),
			userDefaultsPrimitives: defaults,
			rtiStateCoordinator: MockRTIStateCoordinator(),
			featureFlagPrimitives: FeatureFlagsBackedFeatureFlagPrimitives()
		)
		let session = sessionVendor.vend(with: dev)
		let supportsAll = await session.serverSupportsCapabilities([.dragAndDrop, .accessibility, .remoteTextInput])
		check(supportsAll, "ScreenSharingSession.serverSupportsCapabilities")
		if let stream = try? await session.activate(for: dev) {
			await session.invalidate(.userQuit)
			var states: [ScreenSharingSession.ScreenSharingSessionState] = []
			for await st in stream { states.append(st) }
			check(states.count >= 3, "ScreenSharingSession activate + invalidate stream")
			if let afterInv = try? await session.activate(for: dev) {
				var invStates: [ScreenSharingSession.ScreenSharingSessionState] = []
				for await st in afterInv { invStates.append(st) }
				check(invStates.count == 1, "ScreenSharingSession stays terminal after invalidate")
			}
		} else {
			check(false, "ScreenSharingSession.activate failed")
		}

		// 6. Verify dlsym of core ScreenSharingKit ABI exports
		let handle = dlopen("/System/Library/PrivateFrameworks/ScreenSharingKit.framework/ScreenSharingKit", RTLD_NOW)
		check(handle != nil, "dlopen ScreenSharingKit")
		if let handle {
			let required = [
				"$s16ScreenSharingKit0aB7SessionCScAAAMc",
				"$s16ScreenSharingKit16ContinuityDeviceVMa",
				"$s16ScreenSharingKit29LocalAuthenticationPrimitivesMp",
				"$s16ScreenSharingKit30RemoteAuthenticationPrimitivesMp",
				"$s16ScreenSharingKit25LocalWindowCaptureMonitorMp",
				"$s16ScreenSharingKit19OnenessFeatureFlagsO0eF00eF3KeyAAMc",
				"$sScT16ScreenSharingKits5Error_pRs_rlE11withTimeout8priority8duration5clock9operationxScPSg_8DurationQyd__qd__xyYaYbKctYaKs5ClockRd__lFZ",
			]
			for sym in required {
				check(dlsym(handle, sym) != nil, "dlsym \(sym)")
			}
			dlclose(handle)
		}

		check(passed >= 35 && failures == 0, "sanity check count")
		if failures == 0 {
			print("PASS \(passed) checks")
		}
		exit(failures)
	}
}
