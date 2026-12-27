// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Clean-room StocksAnalytics.framework. There is no public documentation: the types and signatures come from
// the names that applications import. Nothing is recorded or sent. Behavior and values that the names do not
// give are marked GUESS.

import AppAnalytics
import Foundation
import UIKit
import _AppIntents_UIKit

// GUESS: the case, as no name of one is imported. NewsAds, which would give a banner's state, is missing.
public enum AdState: String, Codable {
	case unknown
}

public enum EndReason: String, Codable {
	case forceQuit
}

public enum AppIntentType: String, Codable {
	case openSymbol
	case openArticle
	case openWatchlist
	case openBusinessNews
	case unknown
}

public struct AdStateData: DataEventType {
	public let state: AdState

	public init(state: AdState) {
		self.state = state
	}
}

public struct ViewEndData: DataEventType {
	public let endReason: EndReason

	public init(endReason: EndReason) {
		self.endReason = endReason
	}
}

public struct AdSizeData: DataEventType {
	public let width: Int32
	public let height: Int32

	public init(width: Int32, height: Int32) {
		self.width = width
		self.height = height
	}
}

public struct AdPlacementData: DataEventType {
	public let placementID: String

	public init(placementID: String) {
		self.placementID = placementID
	}
}

// Its initializer takes NewsAds.BannerAdTraits, which Darling lacks.
public struct BannerAdData: DataEventType {}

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

public protocol TrackerConfigurationType {
	var adInstrumentationEnabled: Bool { get }
}

public protocol HeartbeatEventServiceType {}

public protocol AgreedToTermsAndConditionsProvider {
	func agreedToTermsAndConditions() -> Bool
}

public protocol AppIntentExecutionTypeProviderType {
	func appIntentType(for execution: _AppIntentExecution) -> AppIntentType
}

// It observes nothing: there is no session to record.
public final class SessionObserver {
	public weak var window: UIWindow?
}

// Its conformance to TeaFoundation.BundleAssemblyType is missing with that protocol.
public final class Assembly {
	public init() {}
}

// There is no background time to ask for, so the work runs at once and ending it does nothing.
public func backgroundTask(withName name: String, timeout: Double, work: (@escaping () -> ()) -> ()) {
	work({})
}
