// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import FeatureFlags
@preconcurrency import Foundation
import ScreenContinuityServices
import ScreenSharingKitShim
import UniformTypeIdentifiers

// MARK: - Feature Flags, Preferences & Telemetry Constants

public enum OnenessFeatureFlags: String, FeatureFlagsKey, CaseIterable, Equatable, Hashable, Sendable {
	case RemoteTextInput
	case AppLaunch

	public var domain: StaticString { "ScreenSharingKit" }

	public var feature: StaticString {
		switch self {
		case .RemoteTextInput: return "RemoteTextInput"
		case .AppLaunch: return "AppLaunch"
		}
	}
}

// GUESS: default preference keys for timeout and UI settings.
public let TaskTimeoutsDisabledKey: String = "ScreenSharingKit.TaskTimeoutsDisabled"

public enum AppPreferenceKeys {
	public static let isAuthFrequencySet: String = "ScreenSharingKit.isAuthFrequencySet"
	public static let windowScalingPresetDefaultsKey: String = "ScreenSharingKit.windowScalingPreset"

	public enum Debug {
		public static let showDebugProgressMessages: String = "ScreenSharingKit.Debug.showDebugProgressMessages"
		public static let showDebugMenu: String = "ScreenSharingKit.Debug.showDebugMenu"
		public static let slowAVStreamActivation: String = "ScreenSharingKit.Debug.slowAVStreamActivation"
	}
}

public func telemetryPayload(_ message: String?, _ error: (any Error)?) -> [String: Any] {
	var payload: [String: Any] = [:]
	if let message {
		payload["message"] = message
	}
	if let error {
		payload["error"] = String(describing: error)
		let nsErr = error as NSError
		payload["errorDomain"] = nsErr.domain
		payload["errorCode"] = nsErr.code
	}
	return payload
}

// MARK: - Enums & Errors

public enum SignpostCode: UInt64, Equatable, Hashable, Sendable {
	case SSKAppStart
	case SSKSessionStartup
	case SSKSessionRunning
	case SSKHIDEventReceived
}

public enum TelemetryEvent: Equatable, Hashable, Sendable {
	case onboardingShown
	case onboardingRetry
	case onboardingCompleted
	case onboardingAutomaticAuthenticationEnabled
	case applicationTerminated
}

public enum TelemetrySessionEndedReason: Equatable, Hashable, Sendable {
	case unknown
	case userQuit
}

public enum BluetoothState: Equatable, Hashable, Sendable {
	case unknown
	case poweredOff
	case poweredOn
}

public enum NetworkMonitorStatus: Equatable, Hashable, Sendable {
	case unsatisfied
	case satisfied
}

public enum ControlMessageReliability: Equatable, Hashable, Sendable {
	case unreliable
	case reliable
}

public enum ControlMessengerState: Equatable, Hashable, Sendable {
	case unactivated
	case activated
	case invalidated
}

public enum LocalScreenActivityType: Equatable, Hashable, Sendable {
	case screenLocked
	case screenSaverStarted
	case willSleep
}

public enum LocalWindowCaptureType: Equatable, Hashable, Sendable {
	case none
	case screenShot
	case screenRecordingDidStart
	case screenRecordingDidEnd
}

public enum DeviceSensorType: Equatable, Hashable, Sendable {
	case camera
	case microphone
}

public enum DragControllerDataDestination: Equatable, Hashable, Sendable {
	case surrogateSession
	case forwardingSession
}

public enum DragAndDropEvent: Equatable, Hashable, Sendable {
	case dragControllerData(Data, String, DragControllerDataDestination, Bool)
}

public enum AccessibilityMessage: Equatable, Hashable, Sendable {
	case data(Data)
}

public enum MediaStreamType: Equatable, Hashable, Sendable {
	case video
	case audio
}

public enum MediaTransportStreamState: Equatable, Hashable, Sendable {
	case unactivated
	case activated
	case invalidated
}

public enum MediaTransportSessionState: Equatable, Hashable, Sendable {
	case unactivated
	case activated
	case invalidated
}

public enum MediaSessionConfig: Equatable, Hashable, Sendable {
	case `default`
}

public enum MediaTransportQOS: Equatable, Hashable, Sendable {
	case `default`
	case realtime
}

public enum MediaTransportControlError: Error, Equatable, Hashable, Sendable {
	public enum StreamError: Error, Equatable, Hashable, Sendable {
		case awdlDegraded
	}
	case streamError(StreamError)
}

public enum MediaTransportSessionError: Error, Equatable, Hashable, Sendable {
	case deviceNotFound
}

public enum ServerError: Error, Equatable, Hashable, Sendable {
	case deviceIneligible
	case deviceRestricted
	case inactivityTimeout
}

public enum TaskTimeoutError: Error, Equatable, Hashable, Sendable {
	case timedOut
	case cancelled
}

public enum RemoteAuthenticationError: Error, LocalizedError, Equatable, Hashable, Sendable {
	case notEnabled(reason: String)
	case timeoutReached(reason: String)
	case unlockRequired(reason: String)
	case deviceIneligible
	case deviceRestricted
	case deviceUnavailable(reason: String)
	case noEligibleDevices
	case networkNotConnected
	case deviceAlreadyUnlocked(reason: String)
	case localBluetoothDisabled
	case macLocked

	public var errorDescription: String? {
		switch self {
		case .notEnabled(let r): return "Remote authentication not enabled: \(r)"
		case .timeoutReached(let r): return "Remote authentication timed out: \(r)"
		case .unlockRequired(let r): return "Device unlock required: \(r)"
		case .deviceIneligible: return "Device is ineligible"
		case .deviceRestricted: return "Device is restricted"
		case .deviceUnavailable(let r): return "Device unavailable: \(r)"
		case .noEligibleDevices: return "No eligible devices"
		case .networkNotConnected: return "Network not connected"
		case .deviceAlreadyUnlocked(let r): return "Device already unlocked: \(r)"
		case .localBluetoothDisabled: return "Local Bluetooth is disabled"
		case .macLocked: return "Host is locked"
		}
	}

	public var failureReason: String? {
		switch self {
		case .notEnabled(let r),
		     .timeoutReached(let r),
		     .unlockRequired(let r),
		     .deviceUnavailable(let r),
		     .deviceAlreadyUnlocked(let r):
			return r
		default:
			return errorDescription
		}
	}
}

public enum SceneInteractorBlockedReasons: String, Equatable, Hashable, Sendable {
	case cameraInUse
	case deviceInUse
	case microphoneInUse
}

public enum SceneInteractorInterfaceOrientation: Equatable, Hashable, Sendable {
	case portrait
	case landscapeLeft
	case landscapeRight
}

public struct SceneInteractorOrientationStatus: Equatable, Hashable, Sendable {
	public let currentOrientation: SceneInteractorInterfaceOrientation

	public init(currentOrientation: SceneInteractorInterfaceOrientation = .portrait) {
		self.currentOrientation = currentOrientation
	}
}

public struct Capabilities: OptionSet, Equatable, Hashable, Sendable {
	public let rawValue: UInt64

	public init(rawValue: UInt64) {
		self.rawValue = rawValue
	}

	public static let dragAndDrop = Capabilities(rawValue: 1 << 0)
	public static let accessibility = Capabilities(rawValue: 1 << 1)
	public static let remoteTextInput = Capabilities(rawValue: 1 << 2)
}

public enum SystemGestureEvent: Equatable, Hashable, Sendable {
	case homeButton
	case appSwitcher
	case spotlight

	public init(_ request: ContinuityLaunchRequest) {
		switch request.type {
		case "appSwitcher": self = .appSwitcher
		case "spotlight": self = .spotlight
		default: self = .homeButton
		}
	}
}

// MARK: - Device, HID, Timeout & RTI Value Models

public struct DeviceScreenInfo: Equatable, Hashable, Sendable {
	public let size: CGSize
	public let scale: CGFloat?
	public let cornerRadius: CGFloat?

	public init(size: CGSize, scale: CGFloat? = nil, cornerRadius: CGFloat? = nil) {
		self.size = size
		self.scale = scale
		self.cornerRadius = cornerRadius
	}
}

public struct ContinuityDevice: Equatable, @unchecked Sendable {
	public let identifier: String
	public let name: String
	public let remoteScreenSupported: Bool
	public let remoteScreenPaired: Bool
	public let modelTypeIdentifier: UTType?
	public let marketingName: String?
	public let isBlocked: Bool
	public let screenInfo: DeviceScreenInfo?

	public init(
		identifier: String,
		name: String,
		remoteScreenSupported: Bool,
		remoteScreenPaired: Bool,
		modelTypeIdentifier: UTType?,
		marketingName: String?,
		isBlocked: Bool,
		size: CGSize?,
		scale: CGFloat?,
		cornerRadius: CGFloat?
	) {
		self.identifier = identifier
		self.name = name
		self.remoteScreenSupported = remoteScreenSupported
		self.remoteScreenPaired = remoteScreenPaired
		self.modelTypeIdentifier = modelTypeIdentifier
		self.marketingName = marketingName
		self.isBlocked = isBlocked
		self.screenInfo = size.map { DeviceScreenInfo(size: $0, scale: scale, cornerRadius: cornerRadius) }
	}
}

public struct ContinuityDeviceInfo: Equatable, Sendable {
	public let continuityDevice: ContinuityDevice?
	public let configuredDevices: [ContinuityDevice]
	public let isContinuityEnabled: Bool?

	public init(
		continuityDevice: ContinuityDevice?,
		configuredDevices: [ContinuityDevice],
		isContinuityEnabled: Bool?
	) {
		self.continuityDevice = continuityDevice
		self.configuredDevices = configuredDevices
		self.isContinuityEnabled = isContinuityEnabled
	}
}

public struct SSKHIDServiceProperties: Equatable, Hashable, Sendable {
	public let serviceID: UInt64

	public init(serviceID: UInt64) {
		self.serviceID = serviceID
	}
}

public struct TimeoutPrimitives: @unchecked Sendable {
	public let shortDurationInSeconds: any BinaryInteger
	public let longDurationInSeconds: any BinaryInteger
	public let veryLongDurationInSeconds: any BinaryInteger

	public init(
		shortDurationInSeconds: any BinaryInteger = 5,
		longDurationInSeconds: any BinaryInteger = 30,
		veryLongDurationInSeconds: any BinaryInteger = 120
	) {
		self.shortDurationInSeconds = shortDurationInSeconds
		self.longDurationInSeconds = longDurationInSeconds
		self.veryLongDurationInSeconds = veryLongDurationInSeconds
	}

	public static func defaultForBuildConfiguration() -> TimeoutPrimitives {
		TimeoutPrimitives()
	}
}

public struct RTIPayload: Equatable, Hashable, @unchecked Sendable {
	public let data: Data
	public let version: UInt

	public init(data: Data, version: UInt = 1) {
		self.data = data
		self.version = version
	}

	public init(from payload: RTIDataPayload) {
		self.data = payload.data ?? Data()
		self.version = UInt(max(0, payload.version))
	}
}

public enum RTISessionState: Equatable, Hashable, Sendable {
	case sessionDidBegin(RTIPayload)
	case sessionDidEnd
	case sessionDidDie
	case sessionDidPause(reason: String)
	case sessionDidUnpause(reason: String)
	case sessionDocumentDidChange(RTIPayload)
	case textAction(RTIPayload)
}

public struct RTIMessage: Equatable, Hashable, @unchecked Sendable {
	public let sessionID: UUID
	public let sessionState: RTISessionState

	public init(sessionID: UUID, sessionState: RTISessionState) {
		self.sessionID = sessionID
		self.sessionState = sessionState
	}
}
