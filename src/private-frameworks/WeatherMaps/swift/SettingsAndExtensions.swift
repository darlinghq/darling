// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import os
import TeaFoundation
import TeaSettings
import WeatherCore
import WeatherKit

private let resetLocalStorageStub: Void = os_log("resetLocalStoragePreset is a stub and does nothing", log: Logger.map.logObject)
private let resetOverlaysStub: Void = os_log("resetTransparentOverlaysPreset is a stub and does nothing", log: Logger.map.logObject)

public final class Assembly: BundleAssemblyType {
	public init() {}
}

// GUESS: the subsystem and the categories.
extension os.Logger {
	public static let map = Logger(subsystem: "com.apple.weather.maps", category: "Map")
	public static let mapNetwork = Logger(subsystem: "com.apple.weather.maps", category: "MapNetwork")
}

extension WeatherCore.MapsConfiguration {
	// GUESS: always enabled.
	public var windOverlayEnabled: Bool {
		true
	}
}

extension WeatherKit.Forecast where Element == WeatherKit.HourWeather {
	// GUESS: the window. An hour counts until it ends, taken as 3600 s after its date.
	public func numberOfHoursWithPrecipitation(
		withinHoursFromNow hours: Int,
		minimumChance: Double
	) -> Int {
		numberOfHoursWithPrecipitation(withinHoursFromNow: hours, minimumChance: minimumChance, now: Date())
	}

	// Ours: the clock is an argument so that the test can stand exactly on an hour.
	@_spi(Testing) public func numberOfHoursWithPrecipitation(
		withinHoursFromNow hours: Int,
		minimumChance: Double,
		now: Date
	) -> Int {
		guard hours > 0 else { return 0 }
		let cutoff = now.addingTimeInterval(TimeInterval(hours) * 3600)
		var count = 0
		for hour in self {
			if hour.date.addingTimeInterval(3600) > now && hour.date < cutoff && hour.precipitationChance >= minimumChance {
				count += 1
			}
		}
		return count
	}
}

// GUESS: every key, default value, domain and access level of these settings. The init()s are ours.
extension TeaSettings.Settings {
	public struct Maps {
		public final class Requests {
			public static let implicationTimerMs = Setting<Int>(
				"weather.maps.requests.implicationTimerMs",
				defaultValue: 250,
				domain: .standard,
				access: .public
			)
			public static let maxRequestConcurrency = Setting<Int>(
				"weather.maps.requests.maxRequestConcurrency",
				defaultValue: 6,
				domain: .standard,
				access: .public
			)

			public init() {}
		}

		public final class Overrides {
			public static let windZoomLevel = Setting<Double>(
				"weather.maps.overrides.windZoomLevel",
				defaultValue: 0,
				domain: .standard,
				access: .public
			)
			public static let defaultOverlayKind = Setting<WeatherCore.MapsConfiguration.OverlayKind>(
				"weather.maps.overrides.defaultOverlayKind",
				defaultValue: .precipitation,
				domain: .standard,
				access: .public
			)
			public static let disableWindOverlay = Setting<TeaSettings.FeatureState>(
				"weather.maps.overrides.disableWindOverlay",
				defaultValue: .default,
				domain: .standard,
				access: .public
			)
			public static let airQualityZoomLevel = Setting<Double>(
				"weather.maps.overrides.airQualityZoomLevel",
				defaultValue: 0,
				domain: .standard,
				access: .public
			)
			public static let temperatureZoomLevel = Setting<Double>(
				"weather.maps.overrides.temperatureZoomLevel",
				defaultValue: 0,
				domain: .standard,
				access: .public
			)
			public static let radarZoomLevelThreshold = Setting<Double>(
				"weather.maps.overrides.radarZoomLevelThreshold",
				defaultValue: 0,
				domain: .standard,
				access: .public
			)
			public static let forceRadarPrecipOverlayKind = Setting<Bool>(
				"weather.maps.overrides.forceRadarPrecipOverlayKind",
				defaultValue: false,
				domain: .standard,
				access: .public
			)
			public static let precipitationRadarZoomLevel = Setting<Double>(
				"weather.maps.overrides.precipitationRadarZoomLevel",
				defaultValue: 0,
				domain: .standard,
				access: .public
			)
			public static let precipitationForecastZoomLevel = Setting<Double>(
				"weather.maps.overrides.precipitationForecastZoomLevel",
				defaultValue: 0,
				domain: .standard,
				access: .public
			)
			public static let precipitationRadarIsRainingZoomLevel = Setting<Double>(
				"weather.maps.overrides.precipitationRadarIsRainingZoomLevel",
				defaultValue: 0,
				domain: .standard,
				access: .public
			)
			public static let precipitationForecastRainsInNextHourZoomLevel = Setting<Double>(
				"weather.maps.overrides.precipitationForecastRainsInNextHourZoomLevel",
				defaultValue: 0,
				domain: .standard,
				access: .public
			)

			public init() {}
		}

		public static let showBanners = Setting<Bool>(
			"weather.maps.showBanners",
			defaultValue: true,
			domain: .standard,
			access: .public
		)
		public static let disableBlending = Setting<Bool>(
			"weather.maps.disableBlending",
			defaultValue: false,
			domain: .standard,
			access: .public
		)
		public static let showDebugConsole = Setting<Bool>(
			"weather.maps.showDebugConsole",
			defaultValue: false,
			domain: .standard,
			access: .public
		)
		// GUESS: sets the zoom overrides above back to their default, 0.
		public static let resetZoomLevelsPreset = Preset(extends: []) { applicator in
			for level in [
				Overrides.windZoomLevel,
				Overrides.airQualityZoomLevel,
				Overrides.temperatureZoomLevel,
				Overrides.radarZoomLevelThreshold,
				Overrides.precipitationRadarZoomLevel,
				Overrides.precipitationForecastZoomLevel,
				Overrides.precipitationRadarIsRainingZoomLevel,
				Overrides.precipitationForecastRainsInNextHourZoomLevel,
			] {
				applicator.set(level, to: 0)
			}
		}
		public static let disableMetadataCaching = Setting<Bool>(
			"weather.maps.disableMetadataCaching",
			defaultValue: false,
			domain: .standard,
			access: .public
		)
		public static let useClientHashRendering = Setting<Bool>(
			"weather.maps.useClientHashRendering",
			defaultValue: false,
			domain: .standard,
			access: .public
		)
		public static let useMergedPrecipitation = Setting<Bool>(
			"weather.maps.useMergedPrecipitation",
			defaultValue: true,
			domain: .standard,
			access: .public
		)
		public static let resetLocalStoragePreset = Preset(extends: []) { _ in _ = resetLocalStorageStub }
		public static let forceSeparateRadarEndpoints = Setting<Bool>(
			"weather.maps.forceSeparateRadarEndpoints",
			defaultValue: false,
			domain: .standard,
			access: .public
		)
		public static let disableMapOverlaySonification = Setting<Bool>(
			"weather.maps.disableMapOverlaySonification",
			defaultValue: false,
			domain: .standard,
			access: .public
		)
		public static let resetTransparentOverlaysPreset = Preset(extends: []) { _ in _ = resetOverlaysStub }
		public static let interactiveMapRefreshIntervalMinutes = Setting<Int>(
			"weather.maps.interactiveMapRefreshIntervalMinutes",
			defaultValue: 15,
			domain: .standard,
			access: .public
		)
		public static let disableMapLocationAccessibilityModels = Setting<Bool>(
			"weather.maps.disableMapLocationAccessibilityModels",
			defaultValue: false,
			domain: .standard,
			access: .public
		)
		public static let source = Setting<WeatherCore.WeatherMapOverlayServiceSource>(
			"weather.maps.source",
			defaultValue: .production,
			domain: .standard,
			access: .public
		)
		public static let requests = Requests()
		public static let overrides = Overrides()

		public init() {}
	}
}
