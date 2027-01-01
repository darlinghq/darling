// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppAnalytics
import CoreLocation
@preconcurrency import Foundation
import TeaFoundation

// MARK: - Additional AppAnalytics DataEventType Payloads

public struct NotificationSettingsData: DataEventType, Equatable, Sendable {
	public let isNotificationsEnabled: Bool
	public let isCurrentLocationPrecipitationNotificationEnabled: Bool?
	public let isOtherLocationsPrecipitationNotificationEnabled: Bool?
	public let isCurrentLocationSevereNotificationEnabled: Bool?
	public let isOtherLocationsSevereNotificationEnabled: Bool?

	public init(
		isNotificationsEnabled: Bool,
		isCurrentLocationPrecipitationNotificationEnabled: Bool?,
		isOtherLocationsPrecipitationNotificationEnabled: Bool?,
		isCurrentLocationSevereNotificationEnabled: Bool?,
		isOtherLocationsSevereNotificationEnabled: Bool?
	) {
		self.isNotificationsEnabled = isNotificationsEnabled
		self.isCurrentLocationPrecipitationNotificationEnabled = isCurrentLocationPrecipitationNotificationEnabled
		self.isOtherLocationsPrecipitationNotificationEnabled = isOtherLocationsPrecipitationNotificationEnabled
		self.isCurrentLocationSevereNotificationEnabled = isCurrentLocationSevereNotificationEnabled
		self.isOtherLocationsSevereNotificationEnabled = isOtherLocationsSevereNotificationEnabled
	}
}

public struct DetailViewOriginationData: DataEventType, Equatable, Sendable {
	public let origin: DetailViewOrigin
	public let componentData: ComponentData?

	public init(origin: DetailViewOrigin, componentData: ComponentData?) {
		self.origin = origin
		self.componentData = componentData
	}
}

public struct FollowingLocationListData: DataEventType, Equatable, Sendable {
	public let locations: [LocationData]
	public let locationCount: Int32

	public init(locations: [LocationData], locationCount: Int32) {
		self.locations = locations
		self.locationCount = locationCount
	}
}

public struct LocationViewLoadErrorData: DataEventType, Equatable, Sendable {
	public let errorDescriptions: String
	public let missingCurrent: Bool
	public let missingDaily: Bool
	public let missingHourly: Bool
	public let insufficientDays: Bool
	public let insufficientHours: Bool
	public let unexpectedDateFormat: Bool
	public let missingResponse: Bool
	public let failedToCreateResponseModel: Bool
	public let invalidAuthorization: Bool
	public let responseFailed: Bool
	public let invalidJWTResponse: Bool
	public let invalidBundleIdentifier: Bool
	public let failedToGenerateSigningRequestData: Bool
	public let invalidServerResponseForJWTToken: Bool

	public init(
		errorDescriptions: String,
		missingCurrent: Bool,
		missingDaily: Bool,
		missingHourly: Bool,
		insufficientDays: Bool,
		insufficientHours: Bool,
		unexpectedDateFormat: Bool,
		missingResponse: Bool,
		failedToCreateResponseModel: Bool,
		invalidAuthorization: Bool,
		responseFailed: Bool,
		invalidJWTResponse: Bool,
		invalidBundleIdentifier: Bool,
		failedToGenerateSigningRequestData: Bool,
		invalidServerResponseForJWTToken: Bool
	) {
		self.errorDescriptions = errorDescriptions
		self.missingCurrent = missingCurrent
		self.missingDaily = missingDaily
		self.missingHourly = missingHourly
		self.insufficientDays = insufficientDays
		self.insufficientHours = insufficientHours
		self.unexpectedDateFormat = unexpectedDateFormat
		self.missingResponse = missingResponse
		self.failedToCreateResponseModel = failedToCreateResponseModel
		self.invalidAuthorization = invalidAuthorization
		self.responseFailed = responseFailed
		self.invalidJWTResponse = invalidJWTResponse
		self.invalidBundleIdentifier = invalidBundleIdentifier
		self.failedToGenerateSigningRequestData = failedToGenerateSigningRequestData
		self.invalidServerResponseForJWTToken = invalidServerResponseForJWTToken
	}
}

public struct LocationViewLoadPerfLogData: DataEventType, Equatable, Sendable {
	public let offlineDuration: Int64
	public let emptyDuration: Int64
	public let populatedDuration: Int64
	public let dataFirstAppearedDate: Int64?
	public let firstWeatherDataAge: Int64?

	public init(
		offlineDuration: Int64,
		emptyDuration: Int64,
		populatedDuration: Int64,
		dataFirstAppearedDate: Int64?,
		firstWeatherDataAge: Int64?
	) {
		self.offlineDuration = offlineDuration
		self.emptyDuration = emptyDuration
		self.populatedDuration = populatedDuration
		self.dataFirstAppearedDate = dataFirstAppearedDate
		self.firstWeatherDataAge = firstWeatherDataAge
	}
}

public struct OtherConditionsFeedbackData: DataEventType, Equatable, Sendable {
	public let rainbowsReport: Bool
	public let lightningReport: Bool
	public let fogReport: Bool
	public let hailReport: Bool
	public let smokeReport: Bool
	public let hazeReport: Bool

	public init(
		rainbowsReport: Bool,
		lightningReport: Bool,
		fogReport: Bool,
		hailReport: Bool,
		smokeReport: Bool,
		hazeReport: Bool
	) {
		self.rainbowsReport = rainbowsReport
		self.lightningReport = lightningReport
		self.fogReport = fogReport
		self.hailReport = hailReport
		self.smokeReport = smokeReport
		self.hazeReport = hazeReport
	}
}

public struct AppData: DataEventType, Equatable, Sendable {
	public let appVersion: String
	public let appBuildNumber: String

	public init(appVersion: String, appBuildNumber: String) {
		self.appVersion = appVersion
		self.appBuildNumber = appBuildNumber
	}
}

public struct URLData: DataEventType, Equatable, Sendable {
	public let url: String
	public let linkType: LinkType

	public init(url: String, linkType: LinkType) {
		self.url = url
		self.linkType = linkType
	}
}

public struct UserData: DataEventType, Equatable, Sendable {
	public let userID: String
	public let userStartDate: Int64

	public init(userID: String, userStartDate: Int64) {
		self.userID = userID
		self.userStartDate = userStartDate
	}
}

public struct ViewData: DataEventType, Equatable, Sendable {
	public let viewSessionID: String
	public let viewType: ViewType
	public let viewAction: ViewAction

	public init(viewSessionID: String, viewType: ViewType, viewAction: ViewAction) {
		self.viewSessionID = viewSessionID
		self.viewType = viewType
		self.viewAction = viewAction
	}
}

public struct ZoomData: DataEventType, Equatable, Sendable {
	public let level: Float
	public init(level: Float) { self.level = level }
}

public struct DebugData: DataEventType, Equatable, Sendable {
	public let name: String
	public init(name: String) { self.name = name }
}

// MARK: - AppAnalytics EventType Definitions

internal protocol WeatherAnalyticsEvent: EventType {}

// GUESS: default AppAnalytics.EventType metadata for Wave 1 event structs.
extension WeatherAnalyticsEvent {
	public static var sessionGroup: SessionGroup { .default }
	public static var samplingThreshold: Int? { nil }
	public static var timestampGranularity: TimestampGranularity { .hour }
	public static var timeDurationGranularity: TimeDurationGranularity { .seconds }
	public static var requiresDiagnosticsConsent: Bool { false }
}

public struct ReportWeatherExposureEvent: WeatherAnalyticsEvent, Sendable {
	public init() {}
}

public struct ReportWeatherEvent: WeatherAnalyticsEvent, Sendable {
	public init() {}
}

public struct ReportWeatherDNUEvent: WeatherAnalyticsEvent, Sendable {
	public init() {}
}

public struct LinkTapEvent: WeatherAnalyticsEvent, Sendable {
	public init() {}
}

public struct MapViewEvent: WeatherAnalyticsEvent, Sendable {
	public init() {}
}

public struct ListViewEvent: WeatherAnalyticsEvent, Sendable {
	public init() {}
}

public struct DetailViewEvent: WeatherAnalyticsEvent, Sendable {
	public init() {}
}

public struct FirstLaunchEvent: WeatherAnalyticsEvent, Sendable {
	public init() {}
}

public struct LocationViewEvent: WeatherAnalyticsEvent, Sendable {
	public init() {}
}

public struct AppSessionEndEvent: WeatherAnalyticsEvent, Sendable {
	public init() {}
}

public struct MapExitOverlayEvent: WeatherAnalyticsEvent, Sendable {
	public init() {}
}

public struct AppSessionStartEvent: WeatherAnalyticsEvent, Sendable {
	public init() {}
}

public struct ComponentExposureEvent: WeatherAnalyticsEvent, Sendable {
	public init() {}
}

public struct FollowingLocationListEvent: WeatherAnalyticsEvent, Sendable {
	public init() {}
}

// MARK: - Telemetry, Providers & Assembly

public protocol GeocodeTelemetryAnalyticsBackend {}

public final class GeocodeTelemetry {
	public init() {}
}

public protocol GeocodingSamplerType {}
public protocol LocationPrivacySamplerType {}

public protocol LocationAccessDataProviderType {
	var locationAccessData: LocationAccessData { get }
}

open class LocationAccessDataProvider: LocationAccessDataProviderType {
	public init() {}
	// GUESS: default location access state when no authorization callback is active.
	public var locationAccessData: LocationAccessData { .unknown }
}

public protocol CellularRadioAccessTechnologyProviderType {
	var cellularRadioAccessTechnology: CellularRadioAccessTechnology { get }
}

public struct VisibleLocationFailedLoadingEvent: @unchecked Sendable {
	public let location: CLLocationCoordinate2D
	public let startTime: Date
	public let endTime: Date
	public let errorDescription: String

	public init(
		location: CLLocationCoordinate2D,
		startTime: Date,
		endTime: Date,
		errorDescription: String
	) {
		self.location = location
		self.startTime = startTime
		self.endTime = endTime
		self.errorDescription = errorDescription
	}
}

public struct VisibleLocationFinishedLoadingEvent: @unchecked Sendable {
	public enum EndReason: Equatable, Hashable, Sendable {
		case loadCompleted
		case loadFailed
		case locationNoLongerVisible
	}

	public let location: CLLocationCoordinate2D
	public let startTime: Date
	public let endTime: Date
	public let endReason: EndReason
	public let loadingBeganDuringObservation: Bool

	public init(
		location: CLLocationCoordinate2D,
		startTime: Date,
		endTime: Date,
		endReason: EndReason,
		loadingBeganDuringObservation: Bool
	) {
		self.location = location
		self.startTime = startTime
		self.endTime = endTime
		self.endReason = endReason
		self.loadingBeganDuringObservation = loadingBeganDuringObservation
	}
}

public protocol WeatherDataVisibleLocationLoadingTelemetryBackend {
	func record(event: VisibleLocationFailedLoadingEvent)
	func record(event: VisibleLocationFinishedLoadingEvent)
}

open class Assembly: BundleAssemblyType {
	public init() {}
}
