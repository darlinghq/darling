// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

public import FeatureFlags
public import Foundation
// Exposed via shim until HomeKit ships its own Clang/Swift module headers.
public import HomeDataModelShims
public import os

// GUESS: the names of the domain and of both features. Only the case that Home imports is known of each type.
public enum HomeAppFeatures: FeatureFlagsKey {
	case adaptiveNavigation

	public var domain: StaticString { "Home" }
	public var feature: StaticString { "AdaptiveNavigation" }
}

public enum UIKitFeatures: FeatureFlagsKey {
	case floatingTabBar

	public var domain: StaticString { "UIKit" }
	public var feature: StaticString { "FloatingTabBar" }
}

extension FeatureFlagsKey {
	public var isEnabled: Bool { isFeatureEnabled(self) }
}

/// Darling has no homes, so there is no data in the model.
public final class DataModel: NSObject {
	public static let shared = DataModel()
	// GUESS: both texts.
	public static let modelLogger = Logger(subsystem: "com.apple.Home", category: "DataModel")

	override init() {
		super.init()
		NSLog("STUB: HomeDataModel.DataModel has no data")
	}
}

// GUESS: no requirement is known.
public protocol ThermostatSPIAdapter {}

public struct DefaultThermostatSPIAdapter: ThermostatSPIAdapter {
	public init() {}
}

/// The state of a home at one time. Only the cases that Home imports are known.
public struct StateSnapshot: Hashable {
	public enum UpdateType: Hashable {
		case all(HMHome?)
	}

	public enum Coverage: Hashable {
		case everythingElse
	}

	let updateType: UpdateType
	let home: HMHome
	let coverages: Set<Coverage>

	public init(updateType: UpdateType, homeManager: HMHomeManager, home: HMHome, previousStateSnapshot: StateSnapshot?,
		coverages: Set<Coverage>, thermostatSupport: any ThermostatSPIAdapter) {
		self.updateType = updateType
		self.home = home
		self.coverages = coverages
	}
}

nonisolated(unsafe) private var sidebarRoomsSortOrderKey: UInt8 = 0

extension HMHome {
	/// GUESS: only kept as long as the object. macOS probably stores it with the home.
	public var sidebarRoomsSortOrder: [UUID] {
		get { objc_getAssociatedObject(self, &sidebarRoomsSortOrderKey) as? [UUID] ?? [] }
		set { objc_setAssociatedObject(self, &sidebarRoomsSortOrderKey, newValue, .OBJC_ASSOCIATION_RETAIN) }
	}
}

/// GUESS: logs a condition that does not hold and returns the condition.
public func debug_assert(_ condition: @autoclosure () -> Bool, _ message: @autoclosure () -> String, file: StaticString = #file, line: UInt = #line) -> Bool {
	guard !condition() else { return true }
	NSLog("HomeDataModel: %@ (%@:%lu)", message(), String(describing: file), line)
	return false
}
