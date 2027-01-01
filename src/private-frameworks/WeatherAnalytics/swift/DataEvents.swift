// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppAnalytics
@preconcurrency import Foundation

// MARK: - AppAnalytics DataEventType Payloads

public struct WeatherJSONData: DataEventType, Equatable, Sendable {
	public let json: String
	public init(json: String) { self.json = json }
}

public struct DeviceData: DataEventType, Equatable, Sendable {
	public let deviceModel: String
	public let devicePlatform: DevicePlatform
	public let osInstallVariant: OsInstallVariant
	public let osVersion: String
	public let osBundleVersion: String

	public init(
		deviceModel: String,
		devicePlatform: DevicePlatform,
		osInstallVariant: OsInstallVariant,
		osVersion: String,
		osBundleVersion: String
	) {
		self.deviceModel = deviceModel
		self.devicePlatform = devicePlatform
		self.osInstallVariant = osInstallVariant
		self.osVersion = osVersion
		self.osBundleVersion = osBundleVersion
	}
}

public struct SessionData: DataEventType, Equatable, Sendable {
	public let utcOffset: Int32
	public let languageCode: String
	public let countryCode: String
	public let startMethod: StartMethod?
	public let productType: String
	public let locationAccess: LocationAccessData?
	public let cellularRadioAccessTechnology: CellularRadioAccessTechnology?
	public let userSegmentationTreatmentIDs: [Int64]?
	public let userSegmentationSegmentSetIDs: [Int32]?

	public init(
		utcOffset: Int32,
		languageCode: String,
		countryCode: String,
		startMethod: StartMethod?,
		productType: String,
		locationAccess: LocationAccessData?,
		cellularRadioAccessTechnology: CellularRadioAccessTechnology?,
		userSegmentationTreatmentIDs: [Int64]?,
		userSegmentationSegmentSetIDs: [Int32]?
	) {
		self.utcOffset = utcOffset
		self.languageCode = languageCode
		self.countryCode = countryCode
		self.startMethod = startMethod
		self.productType = productType
		self.locationAccess = locationAccess
		self.cellularRadioAccessTechnology = cellularRadioAccessTechnology
		self.userSegmentationTreatmentIDs = userSegmentationTreatmentIDs
		self.userSegmentationSegmentSetIDs = userSegmentationSegmentSetIDs
	}
}

public struct LocationData: DataEventType, Equatable, Sendable {
	public let latitudeDouble: Double
	public let longitudeDouble: Double

	public init(latitudeDouble: Double, longitudeDouble: Double) {
		self.latitudeDouble = latitudeDouble
		self.longitudeDouble = longitudeDouble
	}
}

public struct ReferralData: DataEventType, Equatable, Sendable {
	public let referringApplication: String
	public let referringUrl: String

	public init(referringApplication: String, referringUrl: String) {
		self.referringApplication = referringApplication
		self.referringUrl = referringUrl
	}
}

public struct ComponentData: DataEventType, Equatable, Sendable {
	public let type: ComponentType
	public init(type: ComponentType) { self.type = type }
}

public struct DetailViewData: DataEventType, Equatable, Sendable {
	public let type: DetailType
	public init(type: DetailType) { self.type = type }
}

public struct MapOverlayData: DataEventType, Equatable, Sendable {
	public let overlay: MapOverlay
	public init(overlay: MapOverlay) { self.overlay = overlay }
}

public struct SessionEndData: DataEventType, Equatable, Sendable {
	public let endReason: EndReason
	public init(endReason: EndReason) { self.endReason = endReason }
}

public struct AQIData: DataEventType, Equatable, Sendable {
	public let index: Int32
	public let category: Int32
	public let scale: String
	public let providerDataOrigination: ProviderDataOrigination

	public init(
		index: Int32,
		category: Int32,
		scale: String,
		providerDataOrigination: ProviderDataOrigination
	) {
		self.index = index
		self.category = category
		self.scale = scale
		self.providerDataOrigination = providerDataOrigination
	}
}

public struct AQIFeedbackData: DataEventType, Equatable, Sendable {
	public let reportedAQI: AQIFeedback
	public let currentAQI: AQIData

	public init(reportedAQI: AQIFeedback, currentAQI: AQIData) {
		self.reportedAQI = reportedAQI
		self.currentAQI = currentAQI
	}
}

public struct ForecastAgeData: DataEventType, Equatable, Sendable {
	public let fetchDate: Int32
	public init(fetchDate: Int32) { self.fetchDate = fetchDate }
}

public struct OrientationData: DataEventType, Equatable, Sendable {
	public let deviceOrientation: DeviceOrientation
	public let interfaceOrientation: InterfaceOrientation

	public init(deviceOrientation: DeviceOrientation, interfaceOrientation: InterfaceOrientation) {
		self.deviceOrientation = deviceOrientation
		self.interfaceOrientation = interfaceOrientation
	}
}

public struct PrivateUserData: DataEventType, Equatable, Sendable {
	public let privateUserID: String
	public let privateUserHashMod: Int32?

	public init(privateUserID: String, privateUserHashMod: Int32?) {
		self.privateUserID = privateUserID
		self.privateUserHashMod = privateUserHashMod
	}
}

public struct WindFeedbackData: DataEventType, Equatable, Sendable {
	public let reportedWind: WindFeedback
	public let currrentWind: Int32
	public let currrentWindGust: Int32?

	public init(reportedWind: WindFeedback, currrentWind: Int32, currrentWindGust: Int32?) {
		self.reportedWind = reportedWind
		self.currrentWind = currrentWind
		self.currrentWindGust = currrentWindGust
	}
}

public struct MapEmbedStateData: DataEventType, Equatable, Sendable {
	public let embedState: EmbedState
	public init(embedState: EmbedState) { self.embedState = embedState }
}

public struct CoarseLocationData: DataEventType, Equatable, Sendable {
	public let status: CoarseLocationStatus
	public init(status: CoarseLocationStatus) { self.status = status }
}

public struct AQIAvailabilityData: DataEventType, Equatable, Sendable {
	public let isAQIAvailable: Bool
	public init(isAQIAvailable: Bool) { self.isAQIAvailable = isAQIAvailable }
}

public struct FirstLaunchEventData: DataEventType, Equatable, Sendable {
	public let eventID: String
	public let date: Int64
	public let isFirstLaunchOfMonth: Bool
	public let isDnu: Bool
	public let utcOffset: Int32
	public let languageCode: String
	public let countryCode: String
	public let osVersion: String
	public let osBuild: String?

	public init(
		eventID: String,
		date: Int64,
		isFirstLaunchOfMonth: Bool,
		isDnu: Bool,
		utcOffset: Int32,
		languageCode: String,
		countryCode: String,
		osVersion: String,
		osBuild: String?
	) {
		self.eventID = eventID
		self.date = date
		self.isFirstLaunchOfMonth = isFirstLaunchOfMonth
		self.isDnu = isDnu
		self.utcOffset = utcOffset
		self.languageCode = languageCode
		self.countryCode = countryCode
		self.osVersion = osVersion
		self.osBuild = osBuild
	}
}

public struct TemperatureScaleData: DataEventType, Equatable, Sendable {
	public let temperatureScale: TemperatureScale

	public init(temperatureScale: TemperatureScale) {
		self.temperatureScale = temperatureScale
	}

	public init(_ unit: UnitTemperature?) {
		guard let unit else {
			self.temperatureScale = .unknown
			return
		}
		if unit == .celsius {
			self.temperatureScale = .celsius
		} else if unit == .fahrenheit {
			self.temperatureScale = .fahrenheit
		} else if unit == .kelvin {
			self.temperatureScale = .kelvin
		} else {
			self.temperatureScale = .unknown
		}
	}
}

public struct ComponentPositionData: DataEventType, Equatable, Sendable {
	public let row: Int32
	public let column: Int32
	public init(row: Int32, column: Int32) {
		self.row = row
		self.column = column
	}
}

public struct LocationConditionData: DataEventType, Equatable, Sendable {
	public let locationCondition: Condition
	public let temperature: Int32
	public let temperatureHigh: Int32
	public let temperatureLow: Int32

	public init(
		locationCondition: Condition,
		temperature: Int32,
		temperatureHigh: Int32,
		temperatureLow: Int32
	) {
		self.locationCondition = locationCondition
		self.temperature = temperature
		self.temperatureHigh = temperatureHigh
		self.temperatureLow = temperatureLow
	}
}

public struct ConditionsFeedbackData: DataEventType, Equatable, Sendable {
	public let sunnyReport: Bool
	public let cloudCoverReport: CloudCover?
	public let rainReport: PrecipitationIntensity?
	public let sleetReport: PrecipitationIntensity?
	public let snowReport: PrecipitationIntensity?

	public init(
		sunnyReport: Bool,
		cloudCoverReport: CloudCover?,
		rainReport: PrecipitationIntensity?,
		sleetReport: PrecipitationIntensity?,
		snowReport: PrecipitationIntensity?
	) {
		self.sunnyReport = sunnyReport
		self.cloudCoverReport = cloudCoverReport
		self.rainReport = rainReport
		self.sleetReport = sleetReport
		self.snowReport = snowReport
	}
}

public struct MapStallStatisticsData: DataEventType, Equatable, Sendable {
	public let activeTaskCount: Int64?
	public let tasksStalled: Int64
	public let avgTimeTaskStalled: Int64

	public init(activeTaskCount: Int64?, tasksStalled: Int64, avgTimeTaskStalled: Int64) {
		self.activeTaskCount = activeTaskCount
		self.tasksStalled = tasksStalled
		self.avgTimeTaskStalled = avgTimeTaskStalled
	}
}

public struct DescriptionFeedbackData: DataEventType, Equatable, Sendable {
	public let pleasantReport: Bool
	public let unpleasantReport: Bool
	public let hotReport: Bool
	public let chillyReport: Bool
	public let muggyReport: Bool
	public let dryReport: Bool
	public let windyReport: Bool
	public let calmReport: Bool

	public init(
		pleasantReport: Bool,
		unpleasantReport: Bool,
		hotReport: Bool,
		chillyReport: Bool,
		muggyReport: Bool,
		dryReport: Bool,
		windyReport: Bool,
		calmReport: Bool
	) {
		self.pleasantReport = pleasantReport
		self.unpleasantReport = unpleasantReport
		self.hotReport = hotReport
		self.chillyReport = chillyReport
		self.muggyReport = muggyReport
		self.dryReport = dryReport
		self.windyReport = windyReport
		self.calmReport = calmReport
	}
}

public struct TemperatureFeedbackData: DataEventType, Equatable, Sendable {
	public let reportedTemperature: TemperatureFeedback
	public let currrentDewPoint: Int32

	public init(reportedTemperature: TemperatureFeedback, currrentDewPoint: Int32) {
		self.reportedTemperature = reportedTemperature
		self.currrentDewPoint = currrentDewPoint
	}
}

public struct LocationListPositionData: DataEventType, Equatable, Sendable {
	public let position: Int32
	public init(position: Int32) { self.position = position }
}

public struct MapSessionStatisticsData: DataEventType, Equatable, Sendable {
	public let totalCalls: Int64
	public let successfulCalls: Int64
	public let cancelledCalls: Int64
	public let errorCalls: Int64
	public let avgTime: Int64

	public init(
		totalCalls: Int64,
		successfulCalls: Int64,
		cancelledCalls: Int64,
		errorCalls: Int64,
		avgTime: Int64
	) {
		self.totalCalls = totalCalls
		self.successfulCalls = successfulCalls
		self.cancelledCalls = cancelledCalls
		self.errorCalls = errorCalls
		self.avgTime = avgTime
	}
}
