// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppKit
import Combine
import CoreGraphics
import Dispatch
@preconcurrency import Foundation
import os
import QuartzCore
import ScreenContinuityServices
import ScreenSharingKitShim
import UniversalHID

// MARK: - Vending Protocols

public protocol Vending<VendedType> {
	associatedtype VendedType
	func vend() -> VendedType
}

public protocol VendingWithInput<InputType, VendedType> {
	associatedtype InputType
	associatedtype VendedType
	func vend(with input: InputType) -> VendedType
}

// MARK: - Monitoring & Environment Protocols

public protocol ActivityMonitoring {
	associatedtype PublishedType
	var occurringActivityPublisher: AnyPublisher<PublishedType, Never> { get }
}

public protocol AccountStorePrimitives {
	var isiCloudSignedIn: Bool { get }
}

public protocol FeatureFlagPrimitives {
	func isFeatureEnabled(_ flag: OnenessFeatureFlags) -> Bool
}

public protocol LocalWiFiPrimitives {
	var isWiFiPoweredOn: Bool { get }
	var wifiPoweredOnPublisher: AnyPublisher<Bool, Never> { get }
}

public protocol DemoCheckerPrimitives {
	var isDemoModeEnabled: Bool { get }
}

public protocol LocalBluetoothPrimitives {
	var isBluetoothPoweredOn: Bool { get }
	var bluetoothStatePublisher: AnyPublisher<BluetoothState, Never> { get }
}

public protocol NetworkStatusMonitor {
	var networkStatusPublisher: AnyPublisher<NetworkMonitorStatus, Never> { get }
	func startMonitoringNetwork()
	func stopMonitoringNetwork()
}

public protocol ScreenContinuityDeviceRestrictionPrimitives {
	var isDeviceRestricted: Bool { get }
}

public protocol LocalDeviceEligibilityPrimitives {
	var isLocalDeviceEligible: Bool { get }
}

public protocol LocalDeviceInformationPrimitives {
	var isDeviceSupported: Bool { get }
}

public protocol ContinuityDevicePrimitives {
	var continuityDeviceChangedPublisher: AnyPublisher<ContinuityDeviceInfo, Never> { get }
}

private struct ContinuityInfoWaitState: @unchecked Sendable {
	var continuation: CheckedContinuation<ContinuityDeviceInfo?, Never>?
	var cancellable: AnyCancellable?
	var resolved = false
}

public extension ContinuityDevicePrimitives {
	func currentContinuityDeviceInfo(timeout: DispatchQueue.SchedulerTimeType.Stride) async -> ContinuityDeviceInfo? {
		let box = OSAllocatedUnfairLock<ContinuityInfoWaitState>(initialState: ContinuityInfoWaitState())
		let finish: @Sendable (ContinuityDeviceInfo?) -> Void = { value in
			let (cont, canc) = box.withLock { s -> (CheckedContinuation<ContinuityDeviceInfo?, Never>?, AnyCancellable?) in
				guard !s.resolved else { return (nil, nil) }
				s.resolved = true
				let c = s.continuation
				let sub = s.cancellable
				s.continuation = nil
				s.cancellable = nil
				return (c, sub)
			}
			canc?.cancel()
			cont?.resume(returning: value)
		}
		return await withTaskCancellationHandler {
			await withCheckedContinuation { continuation in
				let alreadyResolved = box.withLock { s -> Bool in
					if s.resolved { return true }
					s.continuation = continuation
					return false
				}
				if alreadyResolved {
					continuation.resume(returning: nil)
					return
				}
				let sub = continuityDeviceChangedPublisher.first().sink(
					receiveCompletion: { _ in finish(nil) },
					receiveValue: { value in finish(value) }
				)
				let shouldCancel = box.withLock { s -> Bool in
					if s.resolved { return true }
					s.cancellable = sub
					return false
				}
				if shouldCancel {
					sub.cancel()
					return
				}
				DispatchQueue.global(qos: .utility).asyncAfter(deadline: .now() + timeout.timeInterval) {
					finish(nil)
				}
			}
		} onCancel: {
			finish(nil)
		}
	}
}

public protocol HIDServicePrimitives {
	var basicMouseServiceID: UInt64 { get }
	var basicKeyboardServiceID: UInt64 { get }
	var currentHIDServices: Set<SSKHIDServiceProperties> { get }
	var currentHIDServicesPublisher: AnyPublisher<Set<SSKHIDServiceProperties>, Never> { get }
	func lookUpServiceInfo(for report: HIDReport, senderID: UInt64) -> (serviceID: UInt64, properties: SSKHIDServiceProperties)?
}

public extension HIDServicePrimitives {
	func basicKeyboardAndMouseServiceProperties() -> Set<SSKHIDServiceProperties> {
		[
			SSKHIDServiceProperties(serviceID: basicKeyboardServiceID),
			SSKHIDServiceProperties(serviceID: basicMouseServiceID),
		]
	}
}

public protocol HIDEventObserverPrimitives: AnyObject {
	var coordinateTransform: CGAffineTransform { get set }
	func processEvent(_ event: NSEvent) -> [(report: HIDReport, senderID: UInt64)]
}

public protocol HIDEventObserverPrimitivesVendor {
	func createHIDEventObserverPrimitives(eventMask: HIDEventMask) -> any HIDEventObserverPrimitives
}

public protocol LaunchRequestAuthority {
	var currentLaunchRequest: ContinuityLaunchRequest? { get }
	var requests: AnyPublisher<ContinuityLaunchRequest, Never> { get }
	func checkForLaunchRequest()
	func haveProcessedCurrentLaunchRequest()
}

public protocol UserDefaultsPrimitives {
	func set(_ value: Any?, forKey key: String)
	func integer(forKey key: String) -> Int
	func bool(forKey key: String) -> Bool
}

public extension UserDefaultsPrimitives {
	func bool(forKey key: String, internalOnly: Bool) -> Bool {
		_ = internalOnly
		return bool(forKey: key)
	}
}

public protocol iCloudHealthPrimitives {
	func iCloudHealthNeedsRepair() async throws -> Bool
}

public protocol MicaAnimationPrimitives: AnyObject {
	var packageLayer: CALayer? { get }
	var currentState: CAState? { get }
	var allStates: [CAState] { get }
	func setCurrentState(to stateName: String)
	func setInitialStates(transitionSpeed: Float)
	func setCurrentStateToPackageLayer(transitionSpeed: Float)
}

public protocol RTIStateCoordinator {
	func setIsRTIEnabled(_ enabled: Bool) throws
}

public protocol TerminationPrimitives {
	func terminate()
}

public protocol TelemetryVendorProtocol {
	func createTelemetryProvider() -> TelemetryProvider
}

public protocol ApplicationLaunchPrimitives {
	func openApplication(at url: URL)
	func urlForApplication(for bundleIdentifier: String) -> URL?
}

public protocol AuthApprovalRequestDelegate: AnyObject {
	func didReceiveApprovalRequest(for deviceID: String) async throws -> Data
	func approvalRequestDidFail(_ error: any Error) async
}

public protocol AccessibilityStatePrimitives {
	var currentStateNeedsAccessibility: Bool { get }
	var accessibilityNotifications: AnyPublisher<Bool, Never> { get }
}

public protocol AccessibilityClientPrimitives {
	var outgoingAccessibilityMessagesStream: any AsyncSequence<AccessibilityMessage, Never> { get }
	func addAccessibilityOverlayView(to view: NSView)
	func startAccessibility(remoteDeviceID: String, deviceSize: CGSize)
	func stopAccessibility()
	func processAccessibilityDataFromClient(_ data: Data)
}

public protocol LocalAuthenticationPrimitives {
	var canAuthorize: Bool { get }
	var isAutomaticAuthenticationEnabled: Bool { get }
	var authAutomaticallyPublisher: AnyPublisher<Bool, Never> { get }
	func isLocalAuthenticationRequired() async -> Bool
	func authenticate() async throws -> Data
	func authByMacAuthenticate(onBehalfOf identifier: String) async throws -> Data
	func enableAutomaticAuthentication(_ enabled: Bool) async throws
	func authenticationDidSuccceed(context: LAContext?)
	func authAttemptFailed()
	func authByMacCancelled()
	func invalidateAuthenticationPayloads()
	func invalidate()
}

public protocol RemoteNotificationsPrimitives {
	var allowNotificationsFromiPhone: Bool { get set }
}

public protocol RemoteAuthenticationPrimitives {
	var isMacUnlockiPhonePairingSupported: Bool { get }
	func isDeviceAvailableForPairing() async throws
	func isDevicePairedForMacUnlock() async throws -> Bool
	func pairDeviceForMacUnlock() async throws
	func disablePairedDevice() async throws
	func unlockWithAuthenticationToken(_ token: Data) async throws
	func startListeningForAuthApprovalRequests(delegate: any AuthApprovalRequestDelegate) async
	func cancelOutstandingRequests()
}

public protocol LocalWindowCaptureMonitor {
	func startMonitoring(for windowNumber: Int) async -> any AsyncSequence<LocalWindowCaptureType, Never>
	func stopMonitoring() async
	func replayCaptureStateIfLastKnown(is captureType: LocalWindowCaptureType) async
}

// MARK: - Transport & Session Protocols

public protocol ControlTransport {
	var isInvalidated: Bool { get }
	var availableDeliveryModes: Set<ControlMessageReliability> { get }
	func activate() throws -> AsyncStream<ControlMessengerState>
	func invalidate()
	func send(_ data: Data, reliability: ControlMessageReliability) async throws
	func receiveData() -> any AsyncSequence
}

public protocol MediaControlMessageTransportProviding: ControlTransport {
	var streamIdentifier: String { get }
}

public protocol MediaTransportStream {
	var streamType: MediaStreamType { get }
	func activate() async throws -> any AsyncSequence<MediaTransportStreamState, any Error>
	func invalidate() async
}

public protocol MediaTransportSessionProviding: Actor {
	func activate() async throws -> any AsyncSequence<MediaTransportSessionState, Never>
	func invalidate() async throws
}

public protocol MediaTransportClientSessionProviding: MediaTransportSessionProviding {
	func setScreenSharingVideoLayer(layer: CALayer) async throws
	func createMediaStream(_ type: MediaStreamType) async throws -> any MediaTransportStream
	func createControlMessageStream(streamIdentifier: String, qos: MediaTransportQOS) throws -> any MediaControlMessageTransportProviding
	func captureVideoScreenshot() async throws -> Data
}

public protocol MediaTransportClientSessionVendor {
	func createMediaTransportClientSession(
		continuityDevice: ContinuityDevice,
		sessionConfig: MediaSessionConfig,
		discoveryTimeout: Double,
		discoveryBluetoothRSSIThreshold: Int,
		telemetry: TelemetryProvider
	) -> any MediaTransportClientSessionProviding
}
