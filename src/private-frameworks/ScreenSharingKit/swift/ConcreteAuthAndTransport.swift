// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Combine
@preconcurrency import Foundation
import os
import QuartzCore
import ScreenSharingKitShim

// MARK: - Authentication, Notifications, Capture & Media Transport Concretions

open class LocalAuthenticationManager: LocalAuthenticationPrimitives {
	private let autoSubject = CurrentValueSubject<Bool, Never>(false)

	public init() {}

	public var canAuthorize: Bool { true }
	public var isAutomaticAuthenticationEnabled: Bool { autoSubject.value }

	public var authAutomaticallyPublisher: AnyPublisher<Bool, Never> {
		autoSubject.eraseToAnyPublisher()
	}

	public func isLocalAuthenticationRequired() async -> Bool {
		!isAutomaticAuthenticationEnabled
	}

	public func authenticate() async throws -> Data {
		Data()
	}

	public func authByMacAuthenticate(onBehalfOf identifier: String) async throws -> Data {
		Data(identifier.utf8)
	}

	public func enableAutomaticAuthentication(_ enabled: Bool) async throws {
		autoSubject.send(enabled)
	}

	public func authenticationDidSuccceed(context: LAContext?) {
		_ = context
	}

	public func authAttemptFailed() {}
	public func authByMacCancelled() {}
	public func invalidateAuthenticationPayloads() {}
	public func invalidate() {}
}

open class DemoModeLocalAuthenticationPrimitives: LocalAuthenticationPrimitives {
	private let backing = LocalAuthenticationManager()

	public init() {}

	public var canAuthorize: Bool { true }
	public var isAutomaticAuthenticationEnabled: Bool { backing.isAutomaticAuthenticationEnabled }

	public var authAutomaticallyPublisher: AnyPublisher<Bool, Never> {
		backing.authAutomaticallyPublisher
	}

	public func isLocalAuthenticationRequired() async -> Bool { false }
	public func authenticate() async throws -> Data { try await backing.authenticate() }
	public func authByMacAuthenticate(onBehalfOf identifier: String) async throws -> Data {
		try await backing.authByMacAuthenticate(onBehalfOf: identifier)
	}
	public func enableAutomaticAuthentication(_ enabled: Bool) async throws {
		try await backing.enableAutomaticAuthentication(enabled)
	}
	public func authenticationDidSuccceed(context: LAContext?) {
		backing.authenticationDidSuccceed(context: context)
	}
	public func authAttemptFailed() { backing.authAttemptFailed() }
	public func authByMacCancelled() { backing.authByMacCancelled() }
	public func invalidateAuthenticationPayloads() { backing.invalidateAuthenticationPayloads() }
	public func invalidate() { backing.invalidate() }
}

open class DemoModeCheckingLocalAuthenticationPrimitivesVendor {
	private let demoModeChecker: any DemoCheckerPrimitives
	private let enabledPrimitives: any LocalAuthenticationPrimitives
	private let disabledPrimitives: any LocalAuthenticationPrimitives

	public init(
		demoModeChecker: any DemoCheckerPrimitives,
		demoModeIsEnabledPrimitives: any LocalAuthenticationPrimitives,
		demoModeIsDisabledPrimitives: any LocalAuthenticationPrimitives
	) {
		self.demoModeChecker = demoModeChecker
		self.enabledPrimitives = demoModeIsEnabledPrimitives
		self.disabledPrimitives = demoModeIsDisabledPrimitives
	}

	open func vend() -> any LocalAuthenticationPrimitives {
		demoModeChecker.isDemoModeEnabled ? enabledPrimitives : disabledPrimitives
	}
}

private final class DefaultRemoteAuthenticationPrimitives: RemoteAuthenticationPrimitives {
	let device: ContinuityDevice
	let demoMode: Bool
	private let paired = OSAllocatedUnfairLock<Bool>(initialState: false)

	init(device: ContinuityDevice, demoMode: Bool) {
		self.device = device
		self.demoMode = demoMode
	}

	var isMacUnlockiPhonePairingSupported: Bool { true }

	func isDeviceAvailableForPairing() async throws {
		if !demoMode && device.isBlocked {
			throw RemoteAuthenticationError.deviceUnavailable(reason: "Device is blocked")
		}
	}

	func isDevicePairedForMacUnlock() async throws -> Bool {
		paired.withLock { $0 }
	}

	func pairDeviceForMacUnlock() async throws {
		paired.withLock { $0 = true }
	}

	func disablePairedDevice() async throws {
		paired.withLock { $0 = false }
	}

	func unlockWithAuthenticationToken(_ token: Data) async throws {
		_ = token
	}

	func startListeningForAuthApprovalRequests(delegate: any AuthApprovalRequestDelegate) async {
		_ = delegate
	}

	func cancelOutstandingRequests() {}
}

open class DemoModeRemoteAuthenticationPrimitivesVendor: VendingWithInput {
	public typealias InputType = ContinuityDevice
	public typealias VendedType = any RemoteAuthenticationPrimitives

	public init() {}

	public func vend(with input: ContinuityDevice) -> any RemoteAuthenticationPrimitives {
		DefaultRemoteAuthenticationPrimitives(device: input, demoMode: true)
	}
}

open class ContinuityDeviceBackedRemoteAuthenticationPrimitivesVendor: VendingWithInput {
	public typealias InputType = ContinuityDevice
	public typealias VendedType = any RemoteAuthenticationPrimitives

	public init() {}

	public func vend(with input: ContinuityDevice) -> any RemoteAuthenticationPrimitives {
		DefaultRemoteAuthenticationPrimitives(device: input, demoMode: false)
	}
}

open class DemoModeCheckingRemoteAuthenticationPrimitivesVendor {
	private let demoModeChecker: any DemoCheckerPrimitives
	private let enabledVendor: any VendingWithInput<ContinuityDevice, any RemoteAuthenticationPrimitives>
	private let disabledVendor: any VendingWithInput<ContinuityDevice, any RemoteAuthenticationPrimitives>

	public init(
		demoModeChecker: any DemoCheckerPrimitives,
		demoModeIsEnabledVendor: any VendingWithInput<ContinuityDevice, any RemoteAuthenticationPrimitives>,
		demoModeIsDisabledVendor: any VendingWithInput<ContinuityDevice, any RemoteAuthenticationPrimitives>
	) {
		self.demoModeChecker = demoModeChecker
		self.enabledVendor = demoModeIsEnabledVendor
		self.disabledVendor = demoModeIsDisabledVendor
	}

	open func vend() -> any VendingWithInput<ContinuityDevice, any RemoteAuthenticationPrimitives> {
		demoModeChecker.isDemoModeEnabled ? enabledVendor : disabledVendor
	}
}

open class NotificationSettingsBackedRemoteNotificationsPrimitives: RemoteNotificationsPrimitives {
	private let allowed = OSAllocatedUnfairLock<Bool>(initialState: false)

	public init() {}

	public var allowNotificationsFromiPhone: Bool {
		get { allowed.withLock { $0 } }
		set { allowed.withLock { $0 = newValue } }
	}
}

open class SkyLightBackedLocalWindowCaptureMonitor: LocalWindowCaptureMonitor {
	private let lastCapture = OSAllocatedUnfairLock<LocalWindowCaptureType>(initialState: .none)

	public init() {}

	public func startMonitoring(for windowNumber: Int) async -> any AsyncSequence<LocalWindowCaptureType, Never> {
		_ = windowNumber
		let current = lastCapture.withLock { $0 }
		return AsyncStream<LocalWindowCaptureType> { continuation in
			continuation.yield(current)
			continuation.finish()
		}
	}

	public func stopMonitoring() async {
		lastCapture.withLock { $0 = .none }
	}

	public func replayCaptureStateIfLastKnown(is captureType: LocalWindowCaptureType) async {
		lastCapture.withLock { $0 = captureType }
	}
}

private final class DefaultControlMessageTransport: MediaControlMessageTransportProviding {
	let streamIdentifier: String
	private let invalidated = OSAllocatedUnfairLock<Bool>(initialState: false)

	init(streamIdentifier: String) {
		self.streamIdentifier = streamIdentifier
	}

	var isInvalidated: Bool { invalidated.withLock { $0 } }
	var availableDeliveryModes: Set<ControlMessageReliability> { [.reliable, .unreliable] }

	func activate() throws -> AsyncStream<ControlMessengerState> {
		AsyncStream { continuation in
			continuation.yield(.activated)
			continuation.finish()
		}
	}

	func invalidate() {
		invalidated.withLock { $0 = true }
	}

	func send(_ data: Data, reliability: ControlMessageReliability) async throws {
		_ = (data, reliability)
	}

	func receiveData() -> any AsyncSequence {
		AsyncStream<Data> { $0.finish() }
	}
}

private final class DefaultMediaTransportStream: MediaTransportStream {
	let streamType: MediaStreamType

	init(streamType: MediaStreamType) {
		self.streamType = streamType
	}

	func activate() async throws -> any AsyncSequence<MediaTransportStreamState, any Error> {
		AsyncThrowingStream<MediaTransportStreamState, any Error> { continuation in
			continuation.yield(.activated)
			continuation.finish()
		}
	}

	func invalidate() async {}
}

private actor DefaultMediaTransportClientSession: MediaTransportClientSessionProviding {
	let continuityDevice: ContinuityDevice
	private var videoLayer: CALayer?

	init(continuityDevice: ContinuityDevice) {
		self.continuityDevice = continuityDevice
	}

	func activate() async throws -> any AsyncSequence<MediaTransportSessionState, Never> {
		AsyncStream<MediaTransportSessionState> { continuation in
			continuation.yield(.activated)
			continuation.finish()
		}
	}

	func invalidate() async throws {}

	func setScreenSharingVideoLayer(layer: CALayer) async throws {
		self.videoLayer = layer
	}

	func createMediaStream(_ type: MediaStreamType) async throws -> any MediaTransportStream {
		DefaultMediaTransportStream(streamType: type)
	}

	nonisolated func createControlMessageStream(
		streamIdentifier: String,
		qos: MediaTransportQOS
	) throws -> any MediaControlMessageTransportProviding {
		_ = qos
		return DefaultControlMessageTransport(streamIdentifier: streamIdentifier)
	}

	func captureVideoScreenshot() async throws -> Data {
		Data()
	}
}

open class ContinuityDeviceBackedMediaTransportClientSessionVendor: MediaTransportClientSessionVendor {
	private let userDefaults: any UserDefaultsPrimitives
	private let timeoutPrimitives: TimeoutPrimitives

	public init(userDefaults: any UserDefaultsPrimitives, timeoutPrimitives: TimeoutPrimitives) {
		self.userDefaults = userDefaults
		self.timeoutPrimitives = timeoutPrimitives
	}

	public func createMediaTransportClientSession(
		continuityDevice: ContinuityDevice,
		sessionConfig: MediaSessionConfig,
		discoveryTimeout: Double,
		discoveryBluetoothRSSIThreshold: Int,
		telemetry: TelemetryProvider
	) -> any MediaTransportClientSessionProviding {
		_ = (sessionConfig, discoveryTimeout, discoveryBluetoothRSSIThreshold, telemetry)
		return DefaultMediaTransportClientSession(continuityDevice: continuityDevice)
	}
}
