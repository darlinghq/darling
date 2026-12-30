// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Combine
import FeatureFlags
@preconcurrency import Foundation
import Network
import os

// MARK: - Activity, Account, FeatureFlag, Connectivity & Device Primitives

open class MergingLocalScreenActivityPrimitives: ActivityMonitoring {
	public typealias PublishedType = LocalScreenActivityType
	private let subject = PassthroughSubject<LocalScreenActivityType, Never>()

	public init() {}

	public var occurringActivityPublisher: AnyPublisher<LocalScreenActivityType, Never> {
		subject.eraseToAnyPublisher()
	}
}

open class AppleAccountBackedAccountStorePrimitives: AccountStorePrimitives {
	public init() {}
	public var isiCloudSignedIn: Bool { false }
}

public struct FeatureFlagsBackedFeatureFlagPrimitives: FeatureFlagPrimitives {
	public init() {}

	public func isFeatureEnabled(_ flag: OnenessFeatureFlags) -> Bool {
		FeatureFlags.isFeatureEnabled(flag)
	}
}

open class CoreWiFiBackedLocalWiFiPrimitives: LocalWiFiPrimitives {
	private let subject = CurrentValueSubject<Bool, Never>(true)

	public init() {}

	public var isWiFiPoweredOn: Bool { subject.value }

	public var wifiPoweredOnPublisher: AnyPublisher<Bool, Never> {
		subject.eraseToAnyPublisher()
	}
}

open class MobileStoreDemoBackedDemoCheckerPrimitives: DemoCheckerPrimitives {
	public init() {}
	public var isDemoModeEnabled: Bool { false }
}

open class CoreBluetoothBackedLocalBluetoothPrimitives: LocalBluetoothPrimitives {
	private let subject = CurrentValueSubject<BluetoothState, Never>(.poweredOff)

	public init() {}

	public var isBluetoothPoweredOn: Bool { subject.value == .poweredOn }

	public var bluetoothStatePublisher: AnyPublisher<BluetoothState, Never> {
		subject.eraseToAnyPublisher()
	}
}

open class NWPathMonitorBackedNetworkStatusMonitor: NetworkStatusMonitor {
	private enum MonitorState {
		case idle
		case running
		case stopped
	}

	private let monitor: NWPathMonitor
	private let monitorState = OSAllocatedUnfairLock<MonitorState>(initialState: .idle)
	private let subject = CurrentValueSubject<NetworkMonitorStatus, Never>(.satisfied)

	public init(monitor: NWPathMonitor) {
		self.monitor = monitor
	}

	deinit {
		let shouldCancel = monitorState.withLock { s -> Bool in
			let active = (s == .running)
			s = .stopped
			return active
		}
		if shouldCancel {
			monitor.pathUpdateHandler = nil
			monitor.cancel()
		}
	}

	public var networkStatusPublisher: AnyPublisher<NetworkMonitorStatus, Never> {
		subject.eraseToAnyPublisher()
	}

	public func startMonitoringNetwork() {
		let shouldStart = monitorState.withLock { s -> Bool in
			guard s == .idle else { return false }
			s = .running
			return true
		}
		guard shouldStart else { return }
		monitor.pathUpdateHandler = { [weak self] path in
			self?.subject.send(path.status == .satisfied ? .satisfied : .unsatisfied)
		}
		monitor.start(queue: DispatchQueue.global(qos: .utility))
	}

	public func stopMonitoringNetwork() {
		let shouldCancel = monitorState.withLock { s -> Bool in
			let active = (s == .running)
			s = .stopped
			return active
		}
		if shouldCancel {
			monitor.pathUpdateHandler = nil
			monitor.cancel()
		}
	}
}

public struct ScreenContinuityServicesBackedLocalDeviceEligibilityPrimitives: LocalDeviceEligibilityPrimitives {
	public init() {}
	public var isLocalDeviceEligible: Bool { true }
}

open class ScreenContinuityServicesBackedContinuityDevicePrimitives: ContinuityDevicePrimitives {
	private let fetchUnlockabilityStatus: Bool
	private let subject = CurrentValueSubject<ContinuityDeviceInfo, Never>(
		ContinuityDeviceInfo(continuityDevice: nil, configuredDevices: [], isContinuityEnabled: false)
	)

	public init(fetchUnlockabilityStatus: Bool) {
		self.fetchUnlockabilityStatus = fetchUnlockabilityStatus
	}

	public var continuityDeviceChangedPublisher: AnyPublisher<ContinuityDeviceInfo, Never> {
		subject.eraseToAnyPublisher()
	}
}

public struct CFPreferencesBackedDeviceRestrictionPrimitives: ScreenContinuityDeviceRestrictionPrimitives {
	public init() {}
	public var isDeviceRestricted: Bool { false }
}

public struct MobileGestaltBackedLocalDeviceInformationPrimitives: LocalDeviceInformationPrimitives {
	public init() {}
	public var isDeviceSupported: Bool { true }
}

public struct CDPStateControllerBackediCloudHealthPrimitives: iCloudHealthPrimitives {
	public init() {}

	public func iCloudHealthNeedsRepair() async throws -> Bool {
		false
	}
}

// MARK: - Telemetry, RTI, UserDefaults, HID, Accessibility, Animation & System Primitives

open class AppTelemetryVendor: TelemetryVendorProtocol {
	public init() {}

	open func createTelemetryProvider() -> TelemetryProvider {
		TelemetryProvider()
	}
}

open class AppSessionTelemetryVendor: TelemetryVendorProtocol {
	public init() {}

	open func createTelemetryProvider() -> TelemetryProvider {
		TelemetryProvider()
	}
}

open class MockRTIStateCoordinator: RTIStateCoordinator {
	private let enabled = OSAllocatedUnfairLock<Bool>(initialState: false)

	public init() {}

	public func setIsRTIEnabled(_ enabled: Bool) throws {
		self.enabled.withLock { $0 = enabled }
	}
}

public struct NotifyBackedRTIStateCoordinator: RTIStateCoordinator {
	public init() {}

	public func setIsRTIEnabled(_ enabled: Bool) throws {
		_ = enabled
	}
}

open class MockUserDefaultsPrimitives: UserDefaultsPrimitives {
	private let store = OSAllocatedUnfairLock<[String: Any]>(initialState: [:])

	public init() {}

	public func set(_ value: Any?, forKey key: String) {
		store.withLock { dict in
			if let value {
				dict[key] = value
			} else {
				_ = dict.removeValue(forKey: key)
			}
		}
	}

	public func integer(forKey key: String) -> Int {
		store.withLock { dict in
			guard let val = dict[key] else { return 0 }
			if let i = val as? Int { return i }
			if let b = val as? Bool { return b ? 1 : 0 }
			if let n = val as? NSNumber { return n.integerValue }
			if let bi = val as? any BinaryInteger { return Int(clamping: bi) }
			if let s = val as? String { return Int(s) ?? 0 }
			return 0
		}
	}

	public func bool(forKey key: String) -> Bool {
		store.withLock { dict in
			guard let val = dict[key] else { return false }
			if let b = val as? Bool { return b }
			if let n = val as? NSNumber { return n.boolValue }
			if let bi = val as? any BinaryInteger { return Int(clamping: bi) != 0 }
			if let s = val as? String {
				switch s.trimmingCharacters(in: .whitespacesAndNewlines).lowercased() {
				case "true", "yes", "1": return true
				case "false", "no", "0": return false
				default: return (Int(s) ?? 0) != 0
				}
			}
			return false
		}
	}
}

open class DemoModeUserDefaultsPrimitives: UserDefaultsPrimitives {
	private let backing = MockUserDefaultsPrimitives()

	public init() {}

	public func set(_ value: Any?, forKey key: String) {
		backing.set(value, forKey: key)
	}

	public func integer(forKey key: String) -> Int {
		backing.integer(forKey: key)
	}

	public func bool(forKey key: String) -> Bool {
		backing.bool(forKey: key)
	}
}

open class FoundationBackedUserDefaultsPrimitives: UserDefaultsPrimitives {
	private let defaults: UserDefaults

	public init(defaults: UserDefaults) {
		self.defaults = defaults
	}

	public func set(_ value: Any?, forKey key: String) {
		if let value {
			defaults.set(value, forKey: key)
		} else {
			defaults.removeObject(forKey: key)
		}
	}

	public func integer(forKey key: String) -> Int {
		defaults.integer(forKey: key)
	}

	public func bool(forKey key: String) -> Bool {
		defaults.bool(forKey: key)
	}
}

open class DemoModeCheckingUserDefaultsPrimitivesVendor {
	private let demoModeChecker: any DemoCheckerPrimitives
	private let enabledPrimitives: any UserDefaultsPrimitives
	private let disabledPrimitives: any UserDefaultsPrimitives

	public init(
		demoModeChecker: any DemoCheckerPrimitives,
		demoModeIsEnabledPrimitives: any UserDefaultsPrimitives,
		demoModeIsDisabledPrimitives: any UserDefaultsPrimitives
	) {
		self.demoModeChecker = demoModeChecker
		self.enabledPrimitives = demoModeIsEnabledPrimitives
		self.disabledPrimitives = demoModeIsDisabledPrimitives
	}

	open func vend() -> any UserDefaultsPrimitives {
		demoModeChecker.isDemoModeEnabled ? enabledPrimitives : disabledPrimitives
	}
}
