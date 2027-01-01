// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Clean-room StocksAnalytics.framework. There is no public documentation: the types and signatures come from
// the names that applications import. Nothing is recorded or sent. Behavior and values that the names do not
// give are marked GUESS.

import AppAnalytics
import Foundation
import NewsAds
import UIKit
import _AppIntents_UIKit

// GUESS: the cases, as no name of one is imported. Two follow the states of NewsAds' banners.
public enum AdState: String, Codable {
	case unknown
	case unloaded
	case loaded

	public init(bannerState: BannerAdState) {
		switch bannerState {
		case .unloaded: self = .unloaded
		case .loaded: self = .loaded
		@unknown default: self = .unknown
		}
	}
}

public enum EndReason: String, Codable {
	case forceQuit
}

public enum AppIntentType {
	case openSymbol
	case openArticle
	case openWatchlist
	case openBusinessNews
	case unknown
}

public struct AdStateData: DataEventType {
	let state: AdState

	public init(state: AdState) {
		self.state = state
	}
}

public struct ViewEndData: DataEventType {
	let endReason: EndReason

	public init(endReason: EndReason) {
		self.endReason = endReason
	}
}

public struct AdSizeData: DataEventType {
	let width: Int32
	let height: Int32

	public init(width: Int32, height: Int32) {
		self.width = width
		self.height = height
	}
}

public struct AdPlacementData: DataEventType {
	let placementID: String

	public init(placementID: String) {
		self.placementID = placementID
	}
}

// GUESS: the traits are kept as their number.
public struct BannerAdData: DataEventType {
	let traits: Int?

	public init(traits: BannerAdTraits?) {
		self.traits = traits?.rawValue
	}
}

// GUESS: the events carry no values and use the coarsest times.
public struct AppSessionResignEvent: EventType {
	public static var sessionGroup: SessionGroup { .default }
	public static var samplingThreshold: Int? { nil }
	public static var timestampGranularity: TimestampGranularity { .hour }
	public static var timeDurationGranularity: TimeDurationGranularity { .seconds }
	public static var requiresDiagnosticsConsent: Bool { false }

	public init() {}
}

public struct AppSessionResumeEvent: EventType {
	public static var sessionGroup: SessionGroup { .default }
	public static var samplingThreshold: Int? { nil }
	public static var timestampGranularity: TimestampGranularity { .hour }
	public static var timeDurationGranularity: TimeDurationGranularity { .seconds }
	public static var requiresDiagnosticsConsent: Bool { false }

	public init() {}
}

public struct BannerAdImpressionEvent: EventType {
	public static var sessionGroup: SessionGroup { .default }
	public static var samplingThreshold: Int? { nil }
	public static var timestampGranularity: TimestampGranularity { .hour }
	public static var timeDurationGranularity: TimeDurationGranularity { .seconds }
	public static var requiresDiagnosticsConsent: Bool { false }

	public init() {}
}

// GUESS: not class-bound. If wrong, a client that stores such a value uses the layout from our descriptor
// (2 words against 5) and would corrupt memory or crash.
public protocol TrackerConfigurationType {
	var adInstrumentationEnabled: Bool { get }
}

// GUESS: not class-bound. If wrong, a client that stores such a value uses the layout from our descriptor
// (2 words against 5) and would corrupt memory or crash.
public protocol HeartbeatEventServiceType {}

// GUESS: not class-bound. If wrong, a client that stores such a value uses the layout from our descriptor
// (2 words against 5) and would corrupt memory or crash.
public protocol AgreedToTermsAndConditionsProvider {
	func agreedToTermsAndConditions() -> Bool
}

// GUESS: not class-bound. If wrong, a client that stores such a value uses the layout from our descriptor
// (2 words against 5) and would corrupt memory or crash.
public protocol AppIntentExecutionTypeProviderType {
	func appIntentType(for execution: _AppIntentExecution) -> AppIntentType
}

// It observes nothing: there is no session to record.
public final class SessionObserver {
	// GUESS: weak.
	public weak var window: UIWindow?
}

// Its conformance to TeaFoundation.BundleAssemblyType is not here yet.
public final class Assembly {
	public init() {}
}

// There is no background time to ask for, so the work runs at once and ending it does nothing.
public func backgroundTask(withName name: String, timeout: Double, work: (@escaping () -> ()) -> ()) {
	work({})
}
