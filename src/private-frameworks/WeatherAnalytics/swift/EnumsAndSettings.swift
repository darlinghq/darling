// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@preconcurrency import Foundation
import TeaSettings

// MARK: - TeaSettings Extensions

public extension TeaSettings.Settings {
	// GUESS: analytics settings keys and defaults.
	struct WeatherAnalytics {
		public enum SamplingRate: String, Settable, CaseIterable, Equatable, Hashable, Sendable {
			case `default`
			case all
			case none
		}

		public struct Geocode {
			public static let samplingRate = Setting<SamplingRate>(
				"weather.analytics.geocode.samplingRate",
				defaultValue: .default,
				domain: .standard,
				access: .public
			)
		}

		public struct Location {
			public static let samplingRate = Setting<SamplingRate>(
				"weather.analytics.location.samplingRate",
				defaultValue: .default,
				domain: .standard,
				access: .public
			)
		}

		public struct Telemetry {
			public static let bypassSampling = Setting<Bool>(
				"weather.analytics.telemetry.bypassSampling",
				defaultValue: false,
				domain: .standard,
				access: .public
			)
		}

		public struct Debugging {
			public final class Overrides {
				public static let dnuConsent = Setting<Bool>(
					"weather.analytics.debugging.overrides.dnuConsent",
					defaultValue: false,
					domain: .standard,
					access: .public
				)

				public init() {}
			}

			public static let disableWidgetAnalytics = Setting<Bool>(
				"weather.analytics.debugging.disableWidgetAnalytics",
				defaultValue: false,
				domain: .standard,
				access: .public
			)
			public static let batchDebugging = Setting<Bool>(
				"weather.analytics.debugging.batchDebugging",
				defaultValue: false,
				domain: .standard,
				access: .public
			)
			public static let disableAnalytics = Setting<Bool>(
				"weather.analytics.debugging.disableAnalytics",
				defaultValue: false,
				domain: .standard,
				access: .public
			)
			public static let sessionName = Setting<String>(
				"weather.analytics.debugging.sessionName",
				defaultValue: "",
				domain: .standard,
				access: .public
			)
			public static let forceSendCDNServer = Setting<Bool>(
				"weather.analytics.debugging.forceSendCDNServer",
				defaultValue: false,
				domain: .standard,
				access: .public
			)
			public static let maxUploadRetryCount = Setting<Int>(
				"weather.analytics.debugging.maxUploadRetryCount",
				defaultValue: 3,
				domain: .standard,
				access: .public
			)
			public static let sendAppSessionStartAndEventsForNonDnuUsers = Setting<Bool>(
				"weather.analytics.debugging.sendAppSessionStartAndEventsForNonDnuUsers",
				defaultValue: false,
				domain: .standard,
				access: .public
			)
			public static let batchSize = Setting<Int>(
				"weather.analytics.debugging.batchSize",
				defaultValue: 50,
				domain: .standard,
				access: .public
			)
			public static let overrides = Overrides()
		}
	}
}

// MARK: - Device Info & Configuration

// GUESS: runtime host metadata for analytics payloads.
public struct DeviceInfo: Equatable, Hashable, Sendable {
	public let buildVersion: String
	public let productVersion: String
	public let marketingProductName: String

	public init(buildVersion: String, productVersion: String, marketingProductName: String) {
		self.buildVersion = buildVersion
		self.productVersion = productVersion
		self.marketingProductName = marketingProductName
	}

	public static var current: DeviceInfo {
		let plist = NSDictionary(contentsOfFile: "/System/Library/CoreServices/SystemVersion.plist")
		let build = (plist?["ProductBuildVersion"] as? String)
			.flatMap { $0.isEmpty ? nil : $0 } ?? "0"
		let prod = (plist?["ProductVersion"] as? String)
			.flatMap { $0.isEmpty ? nil : $0 } ?? "0.0.0"
		let name = (plist?["ProductName"] as? String)
			.flatMap { $0.isEmpty ? nil : $0 } ?? "Mac"
		return DeviceInfo(buildVersion: build, productVersion: prod, marketingProductName: name)
	}
}

public struct Configuration: Equatable, Hashable, Sendable {
	public let isEnabled: Bool

	public init(isEnabled: Bool = false) {
		self.isEnabled = isEnabled
	}
}

// MARK: - Analytics Enums

public enum CloudCover: String, Codable, Equatable, Hashable, Sendable {
	case enabled
	case partly
	case mostly
	case overcast
}

public enum DetailType: String, Codable, Equatable, Hashable, Sendable {
	case airQuality
	case visibility
	case temperature
	case sunriseSunset
	case precipitationTotals
	case temperatureAverages
	case homeAndWorkRefinement
	case nextHourPrecipitation
	case precipitationAverages
	case wind
	case uvIndex
	case humidity
	case pressure
	case feelsLike
	case moonPhase
}

public enum EmbedState: String, Codable, Equatable, Hashable, Sendable {
	case fullScreen
	case pinned
}

public enum MapOverlay: String, Codable, Equatable, Hashable, Sendable {
	case airQuality
	case temperature
	case precipitation
	case wind
}

public enum ViewAction: String, Codable, Equatable, Hashable, Sendable {
	case unknown
	case appLaunch
	case locationTap
	case userNavigation
	case swipe
}

public enum AQIFeedback: String, Codable, Equatable, Hashable, Sendable {
	case asReported
	case better
	case worse
}

public enum StartMethod: String, Codable, Equatable, Hashable, Sendable {
	case unknown
	case homeScreenIconTap

	// GUESS: empty referring application indicates direct home-screen launch.
	public init(referringApplication: String) {
		if referringApplication.isEmpty {
			self = .homeScreenIconTap
		} else {
			self = .unknown
		}
	}
}

public enum WindFeedback: String, Codable, Equatable, Hashable, Sendable {
	case asReported
	case less
	case more
}

public enum ComponentType: String, Codable, Equatable, Hashable, Sendable {
	case airQuality
	case visibility
	case newsArticle
	case severeAlert
	case dailyForecast
	case sunriseSunset
	case hourlyForecast
	case precipitationTotals
	case nextHourPrecipitation
	case map
	case moon
	case wind
	case uvIndex
	case averages
	case humidity
	case pressure
	case feelsLike
}

public enum DevicePlatform: String, Codable, Equatable, Hashable, Sendable {
	case unknown
	case iOS
	case macOS
}

public enum DetailViewOrigin: String, Codable, Equatable, Hashable, Sendable {
	case unknown
	case selector
	case component
}

public enum OsInstallVariant: String, Codable, Equatable, Hashable, Sendable {
	case external
	case `internal`
}

public enum TemperatureScale: String, Codable, Equatable, Hashable, Sendable {
	case unknown
	case celsius
	case fahrenheit
	case kelvin
}

public enum DeviceOrientation: String, Codable, Equatable, Hashable, Sendable {
	case unknown
	case portrait
	case portraitUpsideDown
	case landscapeLeft
	case landscapeRight
	case faceUp
	case faceDown
}

public enum LocationAccessData: String, Codable, Equatable, Hashable, Sendable {
	case unknown
	case enabled
	case disabled
}

public enum TemperatureFeedback: String, Codable, Equatable, Hashable, Sendable {
	case asReported
	case colder
	case warmer
}

public enum CoarseLocationStatus: String, Codable, Equatable, Hashable, Sendable {
	case coarse
	case precise
}

public enum InterfaceOrientation: String, Codable, Equatable, Hashable, Sendable {
	case unknown
	case portrait
	case portraitUpsideDown
	case landscapeLeft
	case landscapeRight
}

public enum PrecipitationIntensity: String, Codable, Equatable, Hashable, Sendable {
	case enabled
	case light
	case moderate
	case heavy
}

public enum ProviderDataOrigination: String, Codable, Equatable, Hashable, Sendable {
	case unknown
	case modeled
	case station
}

public enum CellularRadioAccessTechnology: String, Codable, Equatable, Hashable, Sendable {
	case unknown
	case notReachable
	case wifi
	case wwan
}

public enum LinkType: String, Codable, Equatable, Hashable, Sendable {
	case provider
}

public enum ViewType: String, Codable, Equatable, Hashable, Sendable {
	case map
	case list
	case detail
	case location
}

public enum EndReason: String, Codable, Equatable, Hashable, Sendable {
	case appBackground
	case forceQuit
}

public enum Condition: String, Codable, Equatable, Hashable, Sendable {
	case notAvailable
	case clear
	case mostlyClear
	case partlyCloudy
	case mostlyCloudy
	case cloudy
	case fog
	case haze
	case dust
	case smoke
	case breezy
	case windy
	case drizzle
	case freezingDrizzle
	case rain
	case heavyRain
	case freezingRain
	case showers
	case sleet
	case mixedRainAndSnow
	case flurries
	case snow
	case heavySnow
	case snowShowers
	case blowingSnow
	case blizzard
	case hail
	case thunderstorm
	case isolatedThunderstorms
	case scatteredThunderstorms
	case severeThunderstorm
	case tropicalStorm
	case hurricane
	case hot
	case frigid
}
