// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import CoreLocation
import Darwin
import Foundation
import os
import SwiftUI
import TeaFoundation
import TeaSettings
import UIKit
import WeatherCore
import WeatherKit
@_spi(Testing) import WeatherMaps

private var passed = 0
private var failed = 0

private func check(_ condition: Bool, _ label: String) {
	if condition {
		passed += 1
	} else {
		failed += 1
		print("FAIL: \(label)")
	}
}

private struct ProbeDelegate: WeatherMapDelegate {
	let id: Int
	func handleEvent(_ event: WeatherMap.Event) {}
}

private struct TestUpdater: Updatable {}

// The key and the default: the default answers without a stored value, and a value stored under the key wins.
private func checkSetting<A: Settable>(_ setting: Setting<A>, _ key: String, _ value: A, _ other: A) {
	UserDefaults.standard.removeObject(forKey: key)
	check(SettingReader.shared.read(setting) == value, "default of \(key)")
	UserDefaults.standard.set(other.toData(), forKey: key)
	check(SettingReader.shared.read(setting) == other, "key \(key)")
	UserDefaults.standard.removeObject(forKey: key)
}

private func checkSettings() {
	typealias Maps = TeaSettings.Settings.Maps
	checkSetting(Maps.showBanners, "weather.maps.showBanners", true, false)
	checkSetting(Maps.disableBlending, "weather.maps.disableBlending", false, true)
	checkSetting(Maps.showDebugConsole, "weather.maps.showDebugConsole", false, true)
	checkSetting(Maps.disableMetadataCaching, "weather.maps.disableMetadataCaching", false, true)
	checkSetting(Maps.useClientHashRendering, "weather.maps.useClientHashRendering", false, true)
	checkSetting(Maps.useMergedPrecipitation, "weather.maps.useMergedPrecipitation", true, false)
	checkSetting(Maps.forceSeparateRadarEndpoints, "weather.maps.forceSeparateRadarEndpoints", false, true)
	checkSetting(Maps.disableMapOverlaySonification, "weather.maps.disableMapOverlaySonification", false, true)
	checkSetting(Maps.interactiveMapRefreshIntervalMinutes, "weather.maps.interactiveMapRefreshIntervalMinutes", 15, 7)
	checkSetting(Maps.disableMapLocationAccessibilityModels, "weather.maps.disableMapLocationAccessibilityModels", false, true)
	checkSetting(Maps.source, "weather.maps.source", .production, .staging)
	checkSetting(Maps.Requests.implicationTimerMs, "weather.maps.requests.implicationTimerMs", 250, 7)
	checkSetting(Maps.Requests.maxRequestConcurrency, "weather.maps.requests.maxRequestConcurrency", 6, 7)
	checkSetting(Maps.Overrides.defaultOverlayKind, "weather.maps.overrides.defaultOverlayKind", .precipitation, .wind)
	checkSetting(Maps.Overrides.disableWindOverlay, "weather.maps.overrides.disableWindOverlay", .default, .disabled)
	checkSetting(Maps.Overrides.forceRadarPrecipOverlayKind, "weather.maps.overrides.forceRadarPrecipOverlayKind", false, true)

	let zoomLevels: [(Setting<Double>, String)] = [
		(Maps.Overrides.windZoomLevel, "windZoomLevel"),
		(Maps.Overrides.airQualityZoomLevel, "airQualityZoomLevel"),
		(Maps.Overrides.temperatureZoomLevel, "temperatureZoomLevel"),
		(Maps.Overrides.radarZoomLevelThreshold, "radarZoomLevelThreshold"),
		(Maps.Overrides.precipitationRadarZoomLevel, "precipitationRadarZoomLevel"),
		(Maps.Overrides.precipitationForecastZoomLevel, "precipitationForecastZoomLevel"),
		(Maps.Overrides.precipitationRadarIsRainingZoomLevel, "precipitationRadarIsRainingZoomLevel"),
		(Maps.Overrides.precipitationForecastRainsInNextHourZoomLevel, "precipitationForecastRainsInNextHourZoomLevel"),
	]
	for (setting, name) in zoomLevels {
		let key = "weather.maps.overrides." + name
		checkSetting(setting, key, 0, 7)
		UserDefaults.standard.set(7.0, forKey: key)
	}
	UserDefaults.standard.set(false, forKey: "weather.maps.showBanners")
	TestUpdater().apply(preset: Maps.resetZoomLevelsPreset)
	for (setting, name) in zoomLevels {
		check(SettingReader.shared.read(setting) == 0, "resetZoomLevelsPreset resets \(name)")
		UserDefaults.standard.removeObject(forKey: "weather.maps.overrides." + name)
	}
	check(!SettingReader.shared.read(Maps.showBanners), "resetZoomLevelsPreset leaves other settings")
	UserDefaults.standard.removeObject(forKey: "weather.maps.showBanners")
}

@main
struct WeatherMapsAPITest {
	static func main() {
		// 1. Assembly & Logger: only that they compile and link
		let _: BundleAssemblyType = Assembly()
		_ = Logger.map
		_ = Logger.mapNetwork

		// 2. MapsConfiguration.windOverlayEnabled + OverlayKind: Settable + TeaSettings.Settings.Maps
		let cfg = MapsConfiguration()
		check(cfg.windOverlayEnabled == true, "MapsConfiguration.windOverlayEnabled")
		let convertedKind = MapsConfiguration.OverlayKind.convert(from: MapsConfiguration.OverlayKind.wind.rawValue)
		check(convertedKind == .wind, "MapsConfiguration.OverlayKind Settable convert(from:)")
		_ = TeaSettings.Settings.Maps.requests
		_ = TeaSettings.Settings.Maps.overrides
		checkSettings()

		// 3. Forecast<HourWeather>.numberOfHoursWithPrecipitation
		// Whole seconds, so that a fixture can lie exactly on the end of a window.
		let now = Date(timeIntervalSinceReferenceDate: Date().timeIntervalSinceReferenceDate.rounded(.down))
		let meta = WeatherMetadata(date: now, expirationDate: now.addingTimeInterval(3600), latitude: 37.3, longitude: -122.0)
		let makeHour: (TimeInterval, Double) -> HourWeather? = { offset, chance in
			let t = now.addingTimeInterval(offset).timeIntervalSinceReferenceDate
			let json = """
			{
				"date": \(t),
				"cloudCover": 0.5,
				"condition": "rain",
				"symbolName": "cloud.rain",
				"dewPoint": {"value": 10.0, "unit": {"symbol": "°C", "converter": {"coefficient": 1.0, "constant": 273.15}}},
				"humidity": 0.8,
				"isDaylight": true,
				"precipitation": "rain",
				"precipitationChance": \(chance),
				"precipitationAmount": {"value": 1.0, "unit": {"symbol": "mm", "converter": {"coefficient": 0.001, "constant": 0.0}}},
				"pressure": {"value": 1013.0, "unit": {"symbol": "hPa", "converter": {"coefficient": 100.0, "constant": 0.0}}},
				"pressureTrend": "steady",
				"temperature": {"value": 15.0, "unit": {"symbol": "°C", "converter": {"coefficient": 1.0, "constant": 273.15}}},
				"apparentTemperature": {"value": 15.0, "unit": {"symbol": "°C", "converter": {"coefficient": 1.0, "constant": 273.15}}},
				"uvIndex": {"value": 1, "category": "low"},
				"visibility": {"value": 10.0, "unit": {"symbol": "km", "converter": {"coefficient": 1000.0, "constant": 0.0}}},
				"wind": {
					"compassDirection": "north",
					"direction": {"value": 0.0, "unit": {"symbol": "°", "converter": {"coefficient": 1.0, "constant": 0.0}}},
					"speed": {"value": 0.0, "unit": {"symbol": "m/s", "converter": {"coefficient": 1.0, "constant": 0.0}}}
				}
			}
			"""
			return try? JSONDecoder().decode(HourWeather.self, from: Data(json.utf8))
		}
		let hours = [makeHour(-7200, 0.9), makeHour(-1800, 0.9), makeHour(600, 0.8), makeHour(3600, 0.2), makeHour(5400, 0.6), makeHour(14400, 0.9)].compactMap { $0 }
		check(hours.count == 6, "Decoded 6 HourWeather fixtures")
		let forecast = Forecast<HourWeather>(hours, metadata: meta)
		check(forecast.numberOfHoursWithPrecipitation(withinHoursFromNow: 2, minimumChance: 0.5) == 3, "numberOfHoursWithPrecipitation counts the hour in progress, not ended or later ones")
		check(forecast.numberOfHoursWithPrecipitation(withinHoursFromNow: 0, minimumChance: 0.0) == 0 && forecast.numberOfHoursWithPrecipitation(withinHoursFromNow: -1, minimumChance: 0.0) == 0, "numberOfHoursWithPrecipitation non-positive window == 0")

		let onTheHour = Forecast<HourWeather>([0, 3600, 7200].compactMap { makeHour($0, 0.9) }, metadata: meta)
		check(onTheHour.numberOfHoursWithPrecipitation(withinHoursFromNow: 2, minimumChance: 0.5, now: now) == 2,
			"numberOfHoursWithPrecipitation excludes the hour that starts as the window ends")

		// 4. WeatherMapOverlayKind binary read/write, Codable, Equatable, Hashable, description, backgroundColor
		let kinds: [WeatherMapOverlayKind] = [
			.precipitation(.auto),
			.precipitation(.radar),
			.precipitation(.forecast),
			.temperature,
			.airQuality,
			.wind,
		]
		var encoded = Data()
		for k in kinds {
			do {
				try k.write(to: &encoded)
			} catch {
				check(false, "WeatherMapOverlayKind.write threw for \(k)")
			}
			let bg = WeatherMapBackground.backgroundColor(for: k)
			var alpha: CGFloat = -1
			_ = bg.getRed(nil, green: nil, blue: nil, alpha: &alpha)
			check(alpha == 1.0, "WeatherMapBackground.backgroundColor opaque for \(k)")
		}
		check(kinds.map(\.description) == ["precipitation.auto", "precipitation.radar", "precipitation.forecast",
			"temperature", "airQuality", "wind"], "WeatherMapOverlayKind.description")
		check(Array(encoded) == [0, 0, 0, 1, 0, 2, 1, 2, 3], "WeatherMapOverlayKind wire format")
		var cursor = encoded
		var decoded: [WeatherMapOverlayKind] = []
		while !cursor.isEmpty {
			if let k = try? WeatherMapOverlayKind.read(from: &cursor) {
				decoded.append(k)
			} else {
				break
			}
		}
		check(decoded == kinds, "WeatherMapOverlayKind binary read/write round-trip")
		for badBytes in [[UInt8](), [0], [0, 99], [99, 1]] {
			var buf = Data(badBytes)
			var threw = false
			do { _ = try WeatherMapOverlayKind.read(from: &buf) } catch { threw = true }
			check(threw && buf == Data(badBytes), "WeatherMapOverlayKind.read rejects \(badBytes) without consuming")
		}
		check(Set(kinds).count == 6, "WeatherMapOverlayKind Hashable distinctness")
		check(WeatherMapPrecipitationOverlayKind.radar != .forecast, "WeatherMapPrecipitationOverlayKind ==")
		if let json = try? JSONEncoder().encode(kinds),
		   let roundTripped = try? JSONDecoder().decode([WeatherMapOverlayKind].self, from: json) {
			check(roundTripped == kinds, "WeatherMapOverlayKind Codable round-trip")
		} else {
			check(false, "WeatherMapOverlayKind Codable round-trip")
		}

		// 5. DisplayMode, Purpose, Statistics, RainExpectation, PerformanceTestConditions
		let interactive = WeatherMapDisplayMode.interactive(transition: .animated(duration: 0.25))
		let snapshot = WeatherMapDisplayMode.snapshot(.autoSizing, 2.0)
		check(interactive != snapshot, "WeatherMapDisplayMode cases distinct")
		let purpose = WeatherMapPurpose.interactive(identifier: "main")
		check(purpose != .none && purpose != .snapshot(identifier: "main"), "WeatherMapPurpose cases distinct")

		let stall = WeatherMapStallStatistics(tasksStalled: 2, activeTasksCount: 5, avgStalledTimeMs: 40)
		check(stall.tasksStalled == 2 && stall.activeTasksCount == 5 && stall.avgStalledTimeMs == 40, "StallStatistics fields")
		check(stall.description().contains("tasksStalled: 2"), "StallStatistics description()")

		let session = WeatherMapSessionStatistics(
			requestCounters: .init(requests: 10),
			responseCounters: .init(error: 1, success: 8, cancelled: 1),
			timing: .init(avgResponseTimeMs: 120)
		)
		check(session.requestCounters.requests == 10, "SessionStatistics.requestCounters")
		check(session.responseCounters.success == 8 && session.responseCounters.error == 1 && session.responseCounters.cancelled == 1, "SessionStatistics.responseCounters")
		check(session.timing.avgResponseTimeMs == 120, "SessionStatistics.timing")
		check(session.description().contains("requests: 10"), "SessionStatistics description()")

		check(RainExpectation.now == .now && RainExpectation.now != .nextHour, "RainExpectation Equatable")

		let loc = WeatherCore.Location(
			identifier: .init(id: "loc-1", name: "Cupertino", coordinate: CLLocationCoordinate2D(latitude: 37.33, longitude: -122.03)),
			timeZone: TimeZone(secondsFromGMT: 0) ?? .current,
			lastRefreshDate: nil,
			searchTitle: nil,
			searchSubtitle: nil,
			preciseName: nil
		)
		let cond1 = WeatherMapPerformanceTestConditions(location: loc, zoomLevel: 5.0)
		let cond2 = cond1.with(location: nil, zoomLevel: 8.0)
		check(cond2.location == loc && cond2.zoomLevel == 8.0 && cond1 != cond2, "PerformanceTestConditions init & with")

		// 6. Delegate defaults and events
		let mapDelegate = ProbeDelegate(id: 1)
		check(mapDelegate.canAddLocation(loc) == false, "WeatherMapDelegate default canAddLocation == false")
		check(mapDelegate.canViewLocation(loc) == false, "WeatherMapDelegate default canViewLocation == false")
		check(mapDelegate.provideZoomController() == nil, "WeatherMapDelegate default provideZoomController == nil")
		check(mapDelegate.providePreviewViewController() == nil, "WeatherMapDelegate default providePreviewViewController == nil")
		let removeEvent = WeatherMap.Event.overlay(.remove(.wind, session, stall))
		check(removeEvent == .overlay(.remove(.wind, session, stall)) && removeEvent != .overlay(.remove(.temperature, session, stall)),
			"WeatherMap.Event Equatable")
		check(WeatherMap.Event.willStartLoading != .didFinishLoading(success: true), "WeatherMap.Event cases distinct")
		check(WeatherMap.Event.overlay(.willStartLoadingTiles) != .overlay(.didFinishLoadingTiles(success: false)), "WeatherMap.Event.Overlay cases distinct")

		// 7. ButtonGroup, ButtonsBuilder, ButtonGroupsBuilder
		var actionHits: [String] = []
		let includeExtra = true
		let skipExtra = false
		let single = ButtonGroup.singleRoundButton(alignment: .leading) {
			ButtonGroup.Button.dismiss(.image(name: "xmark"), identifier: "close") {
				actionHits.append("dismiss")
			}.accessibilityLabel("Close")
		}
		check(single.alignment == .leading && single.buttons.count == 1, "ButtonGroup.singleRoundButton")
		check(single.buttons.first?.accessibilityLabelText == "Close", "Button.accessibilityLabel")

		let multi = ButtonGroup(alignment: .trailing) {
			ButtonGroup.Button.overlayMenu
			ButtonGroup.Button.locationPicker
			if includeExtra {
				ButtonGroup.Button.currentLocation(isPermissionGranted: true) { actionHits.append("settings") }
			}
			if skipExtra { ButtonGroup.Button.overlayMenu }
			ButtonGroup.Button.zoomIn(action: { actionHits.append("zi") }, endAction: { actionHits.append("zie") })
			ButtonGroup.Button.zoomOut(action: { actionHits.append("zo") }, endAction: { actionHits.append("zoe") })
		}
		check(multi.alignment == .trailing && multi.buttons.count == 5, "ButtonGroup with ButtonsBuilder incl. nil optional")

		// 8. Options array init, EnvironmentValues.preferredMapSize, View modifiers + ButtonGroupsBuilder branches
		let opts = [WeatherMap.Options](hideScale: true, controlsLoadDelay: 0.5, controlsFadeOnResize: false, controlsHidden: true, forceOverlayPaused: false, isUserInteractionEnabled: true)
		check(opts.count == 6, "Array<WeatherMap.Options>.init populates all 6 options")

		var env = EnvironmentValues()
		check(env.preferredMapSize == nil, "EnvironmentValues.preferredMapSize default nil")
		env.preferredMapSize = CGSize(width: 320, height: 240)
		check(env.preferredMapSize == CGSize(width: 320, height: 240), "EnvironmentValues.preferredMapSize round-trip")

		// What the modifiers store, read from the modifier they return: nothing public reads these values.
		func stored(_ view: Any) -> Any? { Mirror(reflecting: view).descendant("modifier", "value") }
		check(stored(EmptyView().performanceTestConditions(cond2)) as? WeatherMapPerformanceTestConditions == cond2,
			"performanceTestConditions stores the conditions")
		check(stored(EmptyView().weatherMapShouldSuspendSnapshotUpdates(true)) as? Bool == true,
			"weatherMapShouldSuspendSnapshotUpdates stores the flag")
		check((stored(EmptyView().delegate(mapDelegate)) as? ProbeDelegate)?.id == 1, "delegate stores the delegate")
		let buttonsView = EmptyView().buttons(interactive) {
			if includeExtra { single } else { multi }
			if skipExtra { single } else { multi }
			if skipExtra { single }
		}
		let transform = Mirror(reflecting: buttonsView).descendant("modifier", "transform")
			as? (inout [WeatherMapDisplayMode: [ButtonGroup]]) -> Void
		var buttons: [WeatherMapDisplayMode: [ButtonGroup]] = [:]
		transform?(&buttons)
		check(buttons[interactive]?.map(\.alignment) == [.leading, .trailing], "buttons stores the groups of its display mode")

		if failed == 0 {
			print("PASS: weathermaps_api (\(passed) checks)")
			exit(0)
		} else {
			print("FAILED: \(failed) of \(passed + failed) checks")
			exit(1)
		}
	}
}
