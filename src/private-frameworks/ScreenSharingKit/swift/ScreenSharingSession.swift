// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Combine
@preconcurrency import Foundation
import QuartzCore
import UniversalHID

// MARK: - ScreenSharingSession Actor & Vendor

public actor ScreenSharingSession {
	public enum ScreenSharingSessionState {
		case initialized
		case performingInitialHandshake(String)
		case awaitingRemoteUnlock(String)
		case unlocked(String)
		case activatingControlStreams(String)
		case activatedControlStreams(String)
		case activatingMediaStreams(String)
		case activatedMediaStreams
		case sessionActive
		case blocked(Set<SceneInteractorBlockedReasons>)
		case deviceUnlockedDuringSession
		case interrupted(any Error)
		case activationFailed(any Error)
		case invalidated
	}

	private var videoLayer: CALayer?
	private var isInvalidated = false
	private var stateContinuation: AsyncStream<ScreenSharingSessionState>.Continuation?
	private var rtiStream: AsyncStream<RTIMessage>?
	private var rtiContinuation: AsyncStream<RTIMessage>.Continuation?
	private var supportedCapabilities: Capabilities = [.dragAndDrop, .accessibility, .remoteTextInput]
	private let dragAndDropSubject = PassthroughSubject<DragAndDropEvent, Never>()
	private let accessibilitySubject = PassthroughSubject<Data, Never>()
	private let orientationSubject = CurrentValueSubject<SceneInteractorOrientationStatus, Never>(SceneInteractorOrientationStatus())
	private let sensorsSubject = CurrentValueSubject<Set<DeviceSensorType>, Never>([])

	public init() {
		var cont: AsyncStream<RTIMessage>.Continuation?
		self.rtiStream = AsyncStream<RTIMessage> { c in
			cont = c
		}
		self.rtiContinuation = cont
	}

	deinit {
		stateContinuation?.finish()
		rtiContinuation?.finish()
	}

	public var rtiMessages: AsyncStream<RTIMessage>? {
		rtiStream
	}

	public var dragAndDropEventPublisher: AnyPublisher<DragAndDropEvent, Never> {
		dragAndDropSubject.eraseToAnyPublisher()
	}

	public var accessibilityDataPublisher: AnyPublisher<Data, Never> {
		accessibilitySubject.eraseToAnyPublisher()
	}

	public var orientationStatusPublisher: AnyPublisher<SceneInteractorOrientationStatus, Never> {
		orientationSubject.eraseToAnyPublisher()
	}

	public var deviceSensorsInUsePublisher: AnyPublisher<Set<DeviceSensorType>, Never> {
		sensorsSubject.eraseToAnyPublisher()
	}

	public func activate(for device: ContinuityDevice) throws -> AsyncStream<ScreenSharingSessionState> {
		if isInvalidated {
			return AsyncStream<ScreenSharingSessionState> { cont in
				cont.yield(.invalidated)
				cont.finish()
			}
		}
		if device.isBlocked {
			throw ServerError.deviceRestricted
		}
		stateContinuation?.finish()
		var cont: AsyncStream<ScreenSharingSessionState>.Continuation?
		let stream = AsyncStream<ScreenSharingSessionState> { c in
			cont = c
		}
		self.stateContinuation = cont
		cont?.yield(.initialized)
		cont?.yield(.performingInitialHandshake(device.identifier))
		return stream
	}

	public func invalidate(_ reason: TelemetrySessionEndedReason) async {
		_ = reason
		guard !isInvalidated else { return }
		isInvalidated = true
		stateContinuation?.yield(.invalidated)
		stateContinuation?.finish()
		stateContinuation = nil
		rtiContinuation?.finish()
		rtiContinuation = nil
	}

	public func setScreenSharingVideoLayer(_ layer: CALayer) {
		self.videoLayer = layer
	}

	public func serverSupportsCapabilities(_ capabilities: Capabilities) -> Bool {
		supportedCapabilities.isSuperset(of: capabilities)
	}

	public func sendHIDReport(sender: EventReportSenderID, reportData: Data, eventID: UInt64?) async {
		_ = (sender, reportData, eventID)
	}

	public func sendHIDInputDevices(deviceID: UUID, inputDevices: [SSKHIDServiceProperties]) async {
		_ = (deviceID, inputDevices)
	}

	public func sendHIDResetGestureStateMessage() async {}

	public func sendRTIMessage(_ message: RTIMessage) async {
		guard !isInvalidated else { return }
		rtiContinuation?.yield(message)
	}

	public func sendDragAndDropEvent(_ event: DragAndDropEvent) async throws {
		guard !isInvalidated else { return }
		dragAndDropSubject.send(event)
	}

	public func sendSystemGestureEvent(_ event: SystemGestureEvent) async {
		_ = event
	}

	public func notificationInteraction(_ identifier: String) {
		_ = identifier
	}

	public func sendAccessibilityMessage(_ message: AccessibilityMessage) async throws {
		guard !isInvalidated else { return }
		switch message {
		case .data(let payload):
			accessibilitySubject.send(payload)
		}
	}

	public func sendWindowRecordingEvent(_ event: LocalWindowCaptureType) async throws {
		_ = event
	}
}

open class MediaTransportBackedScreenSharingSessionVendor: VendingWithInput {
	public typealias InputType = ContinuityDevice
	public typealias VendedType = ScreenSharingSession

	private let thisDeviceIdentifier: UUID
	private let timeoutPrimitives: TimeoutPrimitives
	private let mediaTransportClientSessionVendor: any MediaTransportClientSessionVendor
	private let localDeviceInformationPrimitives: any LocalDeviceInformationPrimitives
	private let hidServicePrimitives: any HIDServicePrimitives
	private let launchRequestAuthority: any LaunchRequestAuthority
	private let telemetryVendor: any TelemetryVendorProtocol
	private let userDefaultsPrimitives: any UserDefaultsPrimitives
	private let rtiStateCoordinator: any RTIStateCoordinator
	private let featureFlagPrimitives: any FeatureFlagPrimitives

	public init(
		thisDeviceIdentifier: UUID,
		timeoutPrimitives: TimeoutPrimitives,
		mediaTransportClientSessionVendor: any MediaTransportClientSessionVendor,
		localDeviceInformationPrimitives: any LocalDeviceInformationPrimitives,
		hidServicePrimitives: any HIDServicePrimitives,
		launchRequestAuthority: any LaunchRequestAuthority,
		telemetryVendor: any TelemetryVendorProtocol,
		userDefaultsPrimitives: any UserDefaultsPrimitives,
		rtiStateCoordinator: any RTIStateCoordinator,
		featureFlagPrimitives: any FeatureFlagPrimitives
	) {
		self.thisDeviceIdentifier = thisDeviceIdentifier
		self.timeoutPrimitives = timeoutPrimitives
		self.mediaTransportClientSessionVendor = mediaTransportClientSessionVendor
		self.localDeviceInformationPrimitives = localDeviceInformationPrimitives
		self.hidServicePrimitives = hidServicePrimitives
		self.launchRequestAuthority = launchRequestAuthority
		self.telemetryVendor = telemetryVendor
		self.userDefaultsPrimitives = userDefaultsPrimitives
		self.rtiStateCoordinator = rtiStateCoordinator
		self.featureFlagPrimitives = featureFlagPrimitives
	}

	public func vend(with input: ContinuityDevice) -> ScreenSharingSession {
		_ = input
		return ScreenSharingSession()
	}
}
