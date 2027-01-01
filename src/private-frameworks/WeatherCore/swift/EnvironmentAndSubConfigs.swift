// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Environment enums and sub-configuration value types for WeatherCore (Wave 1A).
// GUESS throughout where inferred from dynamic imports.

@preconcurrency import Foundation
import TeaSettings

// MARK: - Environment & Mock Enums

public enum APSEnvironment: String, CaseIterable, Codable, Equatable, Hashable, Settable, Sendable {
	case production
	case development
}

public enum ContentEnvironment: String, CaseIterable, Codable, CustomStringConvertible, Equatable, Hashable, Settable, Sendable {
	case production
	case staging
	case qa
	case development

	public var description: String { rawValue }
}

public enum WeatherMapOverlayServiceSource: String, CaseIterable, Codable, Equatable, Hashable, Settable, Sendable {
	case production
	case staging
	case qa
}

public enum MockLocation: String, CaseIterable, Codable, Equatable, Hashable, Settable, Sendable {
	case none
	case cupertino
	case sunnyvale
	case mumbai
	case mumbaiOffset
}

public enum MockHomeAndWorkLocation: String, CaseIterable, Codable, Equatable, Hashable, Settable, Sendable {
	case none
	case cupertino
	case sanFrancisco
}

// MARK: - Sub-Configurations

public struct EndpointConfiguration: Codable, Equatable, Hashable, Sendable {
	public let weatherDataURL: URL
	public let useDynamicPortForWeatherData: Bool

	public init(
		weatherDataURL: URL = URL(string: "https://weather-data.apple.com")!,
		useDynamicPortForWeatherData: Bool = false
	) {
		self.weatherDataURL = weatherDataURL
		self.useDynamicPortForWeatherData = useDynamicPortForWeatherData
	}
}

public struct WeatherDataConfiguration: Codable, Equatable, Hashable, Sendable {
	public let offlineDataFreshnessInterval: Double
	public let intervalBetweenUpdates: Double
	public let extendedRefreshHintInterval: Double
	public let currentLocationCertaintyRadius: Double

	public init(
		offlineDataFreshnessInterval: Double = 3600,
		intervalBetweenUpdates: Double = 900,
		extendedRefreshHintInterval: Double = 1800,
		currentLocationCertaintyRadius: Double = 500
	) {
		self.offlineDataFreshnessInterval = offlineDataFreshnessInterval
		self.intervalBetweenUpdates = intervalBetweenUpdates
		self.extendedRefreshHintInterval = extendedRefreshHintInterval
		self.currentLocationCertaintyRadius = currentLocationCertaintyRadius
	}
}

public struct ReportWeatherConfiguration: Codable, Equatable, Hashable, Sendable {
	public let onlineFeedbackURL: String

	public init(onlineFeedbackURL: String = "https://www.apple.com/feedback/weather/") {
		self.onlineFeedbackURL = onlineFeedbackURL
	}
}

public struct PrivacyConfiguration: Codable, Equatable, Hashable, Sendable {
	public let reportWeatherEventSubmissionDrivenIdentifierResetCount: Int
	public let allowAppSessionEventForNonDNUUsers: Bool

	public init(
		reportWeatherEventSubmissionDrivenIdentifierResetCount: Int = 10,
		allowAppSessionEventForNonDNUUsers: Bool = false
	) {
		self.reportWeatherEventSubmissionDrivenIdentifierResetCount = reportWeatherEventSubmissionDrivenIdentifierResetCount
		self.allowAppSessionEventForNonDNUUsers = allowAppSessionEventForNonDNUUsers
	}
}

public struct WidgetConfiguration: Codable, Equatable, Hashable, Sendable {
	public let timelineReloadDebouncingInterval: Double

	public init(timelineReloadDebouncingInterval: Double = 5.0) {
		self.timelineReloadDebouncingInterval = timelineReloadDebouncingInterval
	}
}

public struct NotificationsConfiguration: Codable, Equatable, Hashable, Sendable {
	public let learnMoreURL: String?

	public init(learnMoreURL: String? = nil) {
		self.learnMoreURL = learnMoreURL
	}
}

public struct LocationsConfiguration: Codable, Equatable, Hashable, Sendable {
	public let locationsOfInterestSupportURLmacOS: URL
	public let shouldTrackComponentExposureEvents: Bool

	public init(
		locationsOfInterestSupportURLmacOS: URL = URL(string: "https://support.apple.com")!,
		shouldTrackComponentExposureEvents: Bool = false
	) {
		self.locationsOfInterestSupportURLmacOS = locationsOfInterestSupportURLmacOS
		self.shouldTrackComponentExposureEvents = shouldTrackComponentExposureEvents
	}
}

public struct CloudKitFallbackConfiguration: Codable, Equatable, Hashable, Sendable {
	public let cloudKitFallbackEnabled: Bool
	public let maximumDistance: Double
	public let locationsUpdateInterval: Double

	public init(
		cloudKitFallbackEnabled: Bool = false,
		maximumDistance: Double = 25_000,
		locationsUpdateInterval: Double = 3600
	) {
		self.cloudKitFallbackEnabled = cloudKitFallbackEnabled
		self.maximumDistance = maximumDistance
		self.locationsUpdateInterval = locationsUpdateInterval
	}
}

public struct ProviderAttributionConfiguration: Codable, Equatable, Hashable, Sendable {
	public let hideLocationViewDataProviderLogos: Bool
	public let mapDataLearnMoreURL: String
	public let featureAvailabilityURL: String

	public init(
		hideLocationViewDataProviderLogos: Bool = false,
		mapDataLearnMoreURL: String = "https://weather-data.apple.com/legal-attribution.html",
		featureAvailabilityURL: String = "https://www.apple.com/macos/feature-availability/"
	) {
		self.hideLocationViewDataProviderLogos = hideLocationViewDataProviderLogos
		self.mapDataLearnMoreURL = mapDataLearnMoreURL
		self.featureAvailabilityURL = featureAvailabilityURL
	}
}

public struct MapsConfiguration: Codable, Equatable, Hashable, Sendable {
	public enum OverlayKind: String, CaseIterable, Codable, Equatable, Hashable, Settable, Sendable {
		case precipitation
		case temperature
		case airQuality
		case wind
	}

	public let enableExitOvlInfo: Bool?
	public let defaultOverlayKind: OverlayKind

	public init(enableExitOvlInfo: Bool? = nil, defaultOverlayKind: OverlayKind = .precipitation) {
		self.enableExitOvlInfo = enableExitOvlInfo
		self.defaultOverlayKind = defaultOverlayKind
	}
}

public struct NewsConfiguration: Codable, Equatable, Hashable, Sendable {
	public enum SeverePlacement: String, CaseIterable, Codable, Equatable, Hashable, Sendable {
		case belowSevereAlert
		case aboveDailyForecast
	}

	public enum TrendingPlacement: String, CaseIterable, Codable, Equatable, Hashable, Sendable {
		case belowMap
		case aboveAirQuality
		case belowVisibilityAndPressure
	}

	public let enabled: Bool
	public let severePlacement: SeverePlacement
	public let trendingPlacement: TrendingPlacement

	public init(
		enabled: Bool = false,
		severePlacement: SeverePlacement = .belowSevereAlert,
		trendingPlacement: TrendingPlacement = .belowMap
	) {
		self.enabled = enabled
		self.severePlacement = severePlacement
		self.trendingPlacement = trendingPlacement
	}
}
