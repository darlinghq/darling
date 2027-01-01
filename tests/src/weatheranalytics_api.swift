// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Regression test for WeatherAnalytics.framework Wave 1 (411/411 Swift exports).
// Prints PASS when all checks succeed; exit code is the number of failed checks.

import AppAnalytics
import CoreLocation
import Darwin
import Foundation
import TeaFoundation
import TeaSettings
import WeatherAnalytics

private final class StubLoadingBackend: WeatherDataVisibleLocationLoadingTelemetryBackend {
	var failedCount = 0
	var finishedCount = 0

	func record(event: VisibleLocationFailedLoadingEvent) {
		failedCount += 1
	}

	func record(event: VisibleLocationFinishedLoadingEvent) {
		finishedCount += 1
	}
}

private final class StubRadioProvider: CellularRadioAccessTechnologyProviderType {
	var cellularRadioAccessTechnology: CellularRadioAccessTechnology { .wifi }
}

@main
struct WeatherAnalyticsAPITest {
	static func main() {
		var failures: Int32 = 0
		var passed: Int32 = 0
		func check(_ condition: Bool, _ label: String, _ line: Int = #line) {
			if !condition {
				print("FAIL line \(line): \(label)")
				failures += 1
			} else {
				passed += 1
			}
		}

		// 1. TeaSettings extensions
		_ = TeaSettings.Settings.WeatherAnalytics.Geocode.samplingRate
		_ = TeaSettings.Settings.WeatherAnalytics.Location.samplingRate
		_ = TeaSettings.Settings.WeatherAnalytics.Telemetry.bypassSampling
		_ = TeaSettings.Settings.WeatherAnalytics.Debugging.disableAnalytics
		_ = TeaSettings.Settings.WeatherAnalytics.Debugging.disableWidgetAnalytics
		_ = TeaSettings.Settings.WeatherAnalytics.Debugging.batchDebugging
		_ = TeaSettings.Settings.WeatherAnalytics.Debugging.sessionName
		_ = TeaSettings.Settings.WeatherAnalytics.Debugging.forceSendCDNServer
		_ = TeaSettings.Settings.WeatherAnalytics.Debugging.maxUploadRetryCount
		_ = TeaSettings.Settings.WeatherAnalytics.Debugging.sendAppSessionStartAndEventsForNonDnuUsers
		_ = TeaSettings.Settings.WeatherAnalytics.Debugging.batchSize
		_ = TeaSettings.Settings.WeatherAnalytics.Debugging.overrides
		_ = TeaSettings.Settings.WeatherAnalytics.Debugging.Overrides.dnuConsent
		check(TeaSettings.Settings.WeatherAnalytics.SamplingRate(rawValue: "all") == .all, "SamplingRate RawRepresentable")

		// 2. DeviceInfo, Configuration & core enums
		let devInfo = DeviceInfo.current
		check(!devInfo.productVersion.isEmpty && !devInfo.buildVersion.isEmpty && !devInfo.marketingProductName.isEmpty, "DeviceInfo.current")
		check(Configuration(isEnabled: true).isEnabled && !Configuration(isEnabled: false).isEnabled, "Configuration")
		check(DevicePlatform(rawValue: "macOS") == .macOS && DevicePlatform(rawValue: "bad") == nil, "DevicePlatform rawValue")
		check(DetailType.temperature != .airQuality && DetailViewOrigin.selector != .component, "DetailType & DetailViewOrigin")
		check(StartMethod(referringApplication: "") == .homeScreenIconTap && StartMethod(referringApplication: "other") == .unknown, "StartMethod(referringApplication:)")
		check(Condition.clear != .blizzard && CloudCover.overcast != .partly, "Condition & CloudCover")

		// 3. TemperatureScaleData & AppAnalytics.DataEventType payloads
		check(TemperatureScaleData(UnitTemperature.celsius) == TemperatureScaleData(temperatureScale: .celsius), "TemperatureScaleData celsius")
		check(TemperatureScaleData(UnitTemperature.fahrenheit) == TemperatureScaleData(temperatureScale: .fahrenheit), "TemperatureScaleData fahrenheit")
		check(TemperatureScaleData(UnitTemperature.kelvin) == TemperatureScaleData(temperatureScale: .kelvin), "TemperatureScaleData kelvin")
		check(TemperatureScaleData(nil) == TemperatureScaleData(temperatureScale: .unknown), "TemperatureScaleData nil")

		let jsonData = WeatherJSONData(json: "{\"ok\":true}")
		let jsonDict = try? jsonData.toDict(timestampGranularity: .hour)
		check((jsonDict?["json"] as? String) == "{\"ok\":true}", "WeatherJSONData.toDict")

		let loc = LocationData(latitudeDouble: 37.33, longitudeDouble: -122.01)
		let locDict = try? loc.toDict(timestampGranularity: .hour)
		check(locDict?["latitudeDouble"] != nil && locDict?["longitudeDouble"] != nil, "LocationData.toDict")

		let aqi = AQIData(index: 42, category: 1, scale: "EPA", providerDataOrigination: .station)
		let aqiFb = AQIFeedbackData(reportedAQI: .asReported, currentAQI: aqi)
		check((try? aqiFb.toDict(timestampGranularity: .hour))?["reportedAQI"] != nil, "AQIFeedbackData.toDict")

		let windFb = WindFeedbackData(reportedWind: .more, currrentWind: 12, currrentWindGust: 20)
		check((try? windFb.toDict(timestampGranularity: .hour))?["currrentWind"] != nil, "WindFeedbackData.toDict")

		let tempFb = TemperatureFeedbackData(reportedTemperature: .warmer, currrentDewPoint: 55)
		check((try? tempFb.toDict(timestampGranularity: .hour))?["currrentDewPoint"] != nil, "TemperatureFeedbackData.toDict")

		let sess = SessionData(
			utcOffset: 0,
			languageCode: "en",
			countryCode: "US",
			startMethod: .homeScreenIconTap,
			productType: "Mac",
			locationAccess: .enabled,
			cellularRadioAccessTechnology: .wifi,
			userSegmentationTreatmentIDs: [1],
			userSegmentationSegmentSetIDs: [2]
		)
		check((try? sess.toDict(timestampGranularity: .hour))?["languageCode"] as? String == "en", "SessionData.toDict")

		let devData = DeviceData(deviceModel: "Mac", devicePlatform: .macOS, osInstallVariant: .external, osVersion: "26.0", osBundleVersion: "1")
		check((try? devData.toDict(timestampGranularity: .hour))?["deviceModel"] as? String == "Mac", "DeviceData.toDict")

		let loadErr = LocationViewLoadErrorData(
			errorDescriptions: "timeout",
			missingCurrent: true, missingDaily: false, missingHourly: false,
			insufficientDays: false, insufficientHours: false, unexpectedDateFormat: false,
			missingResponse: false, failedToCreateResponseModel: false, invalidAuthorization: false,
			responseFailed: false, invalidJWTResponse: false, invalidBundleIdentifier: false,
			failedToGenerateSigningRequestData: false, invalidServerResponseForJWTToken: false
		)
		check((try? loadErr.toDict(timestampGranularity: .hour))?["errorDescriptions"] as? String == "timeout", "LocationViewLoadErrorData.toDict")

		let following = FollowingLocationListData(locations: [loc], locationCount: 1)
		check((try? following.toDict(timestampGranularity: .hour))?["locationCount"] != nil, "FollowingLocationListData.toDict")

		// 4. AppAnalytics.EventType & Telemetry
		let events: [any EventType] = [
			AppSessionStartEvent(), AppSessionEndEvent(), FirstLaunchEvent(),
			LocationViewEvent(), ListViewEvent(), DetailViewEvent(),
			MapViewEvent(), MapExitOverlayEvent(), LinkTapEvent(),
			ComponentExposureEvent(), FollowingLocationListEvent(),
			ReportWeatherEvent(), ReportWeatherExposureEvent(), ReportWeatherDNUEvent(),
		]
		check(events.count == 14, "14 AppAnalytics.EventType structs instantiate")

		let coord = CLLocationCoordinate2D(latitude: 37.33, longitude: -122.01)
		let now = Date()
		let backend: any WeatherDataVisibleLocationLoadingTelemetryBackend = StubLoadingBackend()
		backend.record(event: VisibleLocationFailedLoadingEvent(location: coord, startTime: now, endTime: now, errorDescription: "err"))
		backend.record(event: VisibleLocationFinishedLoadingEvent(location: coord, startTime: now, endTime: now, endReason: .loadCompleted, loadingBeganDuringObservation: true))
		let stub = backend as? StubLoadingBackend
		check(stub?.failedCount == 1 && stub?.finishedCount == 1, "WeatherDataVisibleLocationLoadingTelemetryBackend")

		let accessProvider: any LocationAccessDataProviderType = LocationAccessDataProvider()
		check(accessProvider.locationAccessData == .unknown, "LocationAccessDataProvider")
		let radioProvider: any CellularRadioAccessTechnologyProviderType = StubRadioProvider()
		check(radioProvider.cellularRadioAccessTechnology == .wifi, "CellularRadioAccessTechnologyProviderType")
		let asm: any BundleAssemblyType = Assembly()
		check(asm is Assembly, "Assembly : BundleAssemblyType")

		// 5. Verify dlsym of core WeatherAnalytics ABI exports
		let handle = dlopen("/System/Library/PrivateFrameworks/WeatherAnalytics.framework/WeatherAnalytics", RTLD_NOW)
		check(handle != nil, "dlopen WeatherAnalytics")
		if let handle {
			let required = [
				"$s11TeaSettings0B0C16WeatherAnalyticsEADV9DebuggingV9batchSizeAA7SettingCySiGvgZ",
				"$s16WeatherAnalytics11SessionDataV03AppB00D9EventTypeAAMc",
				"$s16WeatherAnalytics20AppSessionStartEventV0cB00F4TypeAAMc",
				"$s16WeatherAnalytics9ConditionO5clearyA2CmFWC",
				"$s16WeatherAnalytics8AssemblyC13TeaFoundation06BundleC4TypeAAMc",
				"$s16WeatherAnalytics10DeviceInfoV7currentACvgZ",
			]
			for sym in required {
				check(dlsym(handle, sym) != nil, "dlsym \(sym)")
			}
			dlclose(handle)
		}

		check(passed >= 30 && failures == 0, "sanity check count")
		if failures == 0 {
			print("PASS \(passed) checks")
		}
		exit(failures)
	}
}
