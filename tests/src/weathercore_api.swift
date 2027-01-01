// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreLocation
import Darwin
import Dispatch
import Foundation
import os
import TeaFoundation
import TeaSettings
import WeatherCore

private final class CyclicDescribable: ShortDescribable {
	var shortDescription: ShortDescriptionType {
		ShortDescription<CyclicDescribable>(["self": self])
	}
}

@main
struct WeatherCoreWave1AAPITest {
	static var passed = 0
	static var failed = 0

	static func check(_ cond: Bool, _ msg: String) {
		if cond {
			passed += 1
		} else {
			failed += 1
			fputs("FAIL: \(msg)\n", stderr)
		}
	}

	static func roundTripJSON<T: Codable & Equatable>(_ value: T, _ label: String) {
		do {
			let data = try JSONEncoder().encode(value)
			let decoded = try JSONDecoder().decode(T.self, from: data)
			check(decoded == value, "\(label) JSON round-trip")
		} catch {
			check(false, "\(label) JSON failed: \(error)")
		}
	}

	static func roundTripBinary<T: BinaryEncodable & BinaryDecodable & Equatable>(_ value: T, _ label: String) {
		do {
			var buf = Data()
			try value.write(to: &buf)
			let decoded = try T.read(from: &buf)
			check(decoded == value && buf.isEmpty, "\(label) binary round-trip")
		} catch {
			check(false, "\(label) binary failed: \(error)")
		}
	}

	static func main() {
		// 0. dlopen/dlsym checks for key WeatherCore exports
		if let handle = dlopen("/System/Library/PrivateFrameworks/WeatherCore.framework/WeatherCore", RTLD_NOW) {
			let syms = [
				"$s11WeatherCore8LocationVMa",
				"$s11WeatherCore11UnitManagerCMa",
				"$s11WeatherCore16AppConfigurationVMa",
				"$s11WeatherCore13LocationModelOMa",
				"$s11WeatherCore8BeaufortV8maxLevelSivgZ",
			]
			for s in syms {
				check(dlsym(handle, s) != nil, "dlsym WeatherCore \(s)")
			}
			dlclose(handle)
		} else {
			check(false, "dlopen WeatherCore.framework failed")
		}

		// 1. Clock, Debouncer, Sequence, Date, Locale.Language, Logger, DispatchQueue, Coordinates
		let clock: Clock = SystemClock()
		check(clock.time.timeIntervalSince1970 > 1_000_000_000, "SystemClock returns valid date")

		let exp = DispatchSemaphore(value: 0)
		let debouncer = Debouncer(interval: 0.01, queue: DispatchQueue.geocode)
		var hits = 0
		debouncer.execute { hits += 1 }
		debouncer.execute { hits += 10; exp.signal() }
		let waited = exp.wait(timeout: .now() + 2.0)
		check(waited == .success && hits == 10, "Debouncer coalesces rapid calls (\(hits))")

		let firstEven: Int? = [1, 3, 4, 6].first { $0 % 2 == 0 ? $0 * 2 : nil }
		check(firstEven == 8, "Sequence.first(map:) returns first non-nil")

		let utc = TimeZone(secondsFromGMT: 0)!
		let cal = Calendar(identifier: .gregorian)
		let base = Date(timeIntervalSince1970: 1_700_000_000)
		check(base.wc_addSeconds(30, calendar: cal).timeIntervalSince(base) == 30, "Date.wc_addSeconds")
		check(base.wc_addMinutes(2, calendar: cal).timeIntervalSince(base) == 120, "Date.wc_addMinutes")
		check(base.wc_addHours(1, calendar: cal).timeIntervalSince(base) == 3600, "Date.wc_addHours")
		check(base.wc_addDays(1, calendar: cal).timeIntervalSince(base) == 86400, "Date.wc_addDays")
		check(base.isWithinHour(of: base.addingTimeInterval(3599)) && !base.isWithinHour(of: base.addingTimeInterval(3600)), "Date.isWithinHour boundary")
		let noon = base.noon(timeZone: utc)
		let mid = base.midnight(timeZone: utc)
		check(noon.timeIntervalSince(mid) == 43200, "Date.noon vs Date.midnight")
		check(noon.hour(timeZone: utc, formatStyle: .dateTime) == 12, "Date.hour")

		let zh = Locale.Language(identifier: "zh-Hans")
		let he = Locale.Language(identifier: "he")
		let ur = Locale.Language(identifier: "ur")
		let en = Locale.Language(identifier: "en")
		check(zh.isChinese && zh.prefersFullTemperatureScale && zh.prefersObjectiveTemperatureTerminology && zh.prefersBottomAlignedTemperatureScaleLabel, "Locale.Language Chinese")
		check(he.isHebrew && !en.isHebrew, "Locale.Language Hebrew")
		check(ur.isUrdu && ur.languageContainsLowCharacters && !en.languageContainsLowCharacters, "Locale.Language Urdu")
		check(CLLocationCoordinate2D.tokyo.latitude > 35 && CLLocationCoordinate2D.london.latitude > 51, "CLLocationCoordinate2D presets")
		_ = os.Logger.geocode
		_ = os.Logger.savedLocations

		// KeyValueStoreType on UserDefaults (incl. Optional.none removal & registerUnitsConfigurationChanges lifecycle)
		let suite = UserDefaults(suiteName: "org.darlinghq.weathercore.test.\(UUID().uuidString)")!
		suite.set("ok", for: "k1")
		suite.commit()
		let v: String? = suite.get(for: "k1")
		check(v == "ok", "UserDefaults KeyValueStoreType get/set/commit")
		let nilStr: String? = nil
		suite.set(nilStr, for: "k1")
		let afterNil: String? = suite.get(for: "k1")
		check(afterNil == nil, "UserDefaults KeyValueStoreType Optional.none removes key")

		var unitChangeNotifications = 0
		var obs = suite.registerUnitsConfigurationChanges {
			unitChangeNotifications += 1
		}
		check(obs != nil, "registerUnitsConfigurationChanges returns non-nil NSKeyValueObservation")
		NotificationCenter.default.post(name: Notification.Name("NSUserDefaultsDidChangeNotification"), object: suite)
		let countWhileActive = unitChangeNotifications
		obs?.invalidate()
		obs = nil
		NotificationCenter.default.post(name: Notification.Name("NSUserDefaultsDidChangeNotification"), object: suite)
		check(countWhileActive >= 1 && unitChangeNotifications == countWhileActive, "registerUnitsConfigurationChanges fires and detaches on invalidate")

		// 2. Beaufort (+Inf, NaN, standard vs extended) & Units & UnitManager reentrancy
		check(Beaufort.maxLevel == 12 && Beaufort.maxExtendedLevel == 17 && Beaufort.symbol(level: 5) == "Bft 5", "Beaufort constants/symbol")
		let calm = Measurement(value: 0.1, unit: UnitSpeed.metersPerSecond).beaufortCategory(useExtendedScale: false)
		let nanWind = Measurement(value: Double.nan, unit: UnitSpeed.metersPerSecond).beaufortCategory(useExtendedScale: false)
		let infWindStd = Measurement(value: Double.infinity, unit: UnitSpeed.metersPerSecond).beaufortCategory(useExtendedScale: false)
		let infWindExt = Measurement(value: Double.infinity, unit: UnitSpeed.metersPerSecond).beaufortCategory(useExtendedScale: true)
		let ext14 = Measurement(value: 45.0, unit: UnitSpeed.metersPerSecond).beaufortCategory(useExtendedScale: true)
		check(calm.level == 0 && nanWind.level == 0 && infWindStd.level == 12 && infWindExt.level == 17 && ext14.level == 14, "Beaufort edge cases (calm/NaN/+Inf/extended)")
		if case .closed(let r) = calm.range(in: .metersPerSecond) {
			check(r.lowerBound == 0.0 && r.upperBound > 0.2, "Beaufort.Category.range closed")
		} else {
			check(false, "Beaufort calm range should be closed")
		}
		check(UnitSpeed.beaufort.isBeaufort && !UnitSpeed.knots.isBeaufort, "UnitSpeed.beaufort")
		check(UnitLength.kilometers.isMetricVisibility && !UnitLength.miles.isMetricVisibility, "UnitLength.isMetricVisibility")
		check(UnitLength.millimeters.isMetricPrecipitation && !UnitLength.inches.isMetricPrecipitation, "UnitLength.isMetricPrecipitation")
		check(UnitPressure.hectopascals.isMetric && !UnitPressure.inchesOfMercury.isMetric, "UnitPressure.isMetric")
		check(UnitTemperature.fahrenheit.feelsLikeVarianceThreshold == 3.0 && UnitTemperature.celsius.feelsLikeVarianceThreshold == 2.0, "UnitTemperature.feelsLikeVarianceThreshold")
		check(UnitConfiguration.WindSpeed(UnitSpeed.beaufort) == .beaufort && UnitConfiguration.WindSpeed(.milesPerHour)?.asUnit == .milesPerHour, "UnitConfiguration.WindSpeed")
		check(UnitConfiguration.Pressure(.millibars) == .millibars && UnitConfiguration.Distance(.miles) == .miles && UnitConfiguration.Precipitation(.inches) == .inches, "UnitConfiguration init from Foundation units")
		check(ConfiguredUnit.temperature(.celsius) == .temperature(.celsius), "ConfiguredUnit Equatable/Hashable")

		let metricDefaults = UnitDefaults(locale: Locale(identifier: "de_DE"))
		let usDefaults = UnitDefaults(locale: Locale(identifier: "en_US"))
		check(metricDefaults.temperature == .celsius && usDefaults.temperature == .fahrenheit, "UnitDefaults locale")

		let um = UnitManager(defaults: suite)
		um.resetPreferredUnits()
		// Reentrancy probe: didUpdateUnits observer reads preferredTemperatureUnit & refreshes from storage
		var observerReadTemp: UnitConfiguration.Temperature?
		let reentrantToken = NotificationCenter.default.addObserver(
			forName: UnitManager.Notification.didUpdateUnits,
			object: um,
			queue: nil
		) { _ in
			observerReadTemp = um.preferredTemperatureUnit
			um.refreshUnitsFromStorage()
		}
		um.setPreferredTemperatureUnit(.celsius)
		um.setPreferredWindSpeedUnit(.knots)
		um.setPreferredPressureUnit(.millibars)
		um.setPreferredDistanceUnit(.kilometers)
		um.setPreferredPrecipitationUnit(.millimeters)
		NotificationCenter.default.removeObserver(reentrantToken)
		check(observerReadTemp == .celsius && um.hasPreferredUnits && um.temperature == .celsius && um.windSpeed == .knots && um.pressure == .millibars && um.visibility == .kilometers && um.precipitationRainfall == .millimeters, "UnitManager setters + reentrant didUpdateUnits observer")
		um.resetPreferredUnits()
		check(!um.hasPreferredUnits, "UnitManager resetPreferredUnits")

		// 3. Configuration & TeaSettings & ShortDescription depth cap
		let tempScale = TemperatureScaleConfiguration()
		let cRange = tempScale.gradientValueRange(for: .celsius)
		let fRange = tempScale.gradientValueRange(for: .fahrenheit)
		check(cRange.lowerBound == -20.0 && cRange.upperBound == 45.0 && fRange.lowerBound < 0 && fRange.upperBound > 110, "TemperatureScaleConfiguration gradientValueRange")
		roundTripJSON(tempScale, "TemperatureScaleConfiguration")
		roundTripBinary(tempScale, "TemperatureScaleConfiguration")

		let appCfg = AppConfiguration(treatmentIDs: [101], segmentSetIDs: [7], locationDecimalPrecision: 4)
		check(appCfg.endpointConfig(for: .staging).weatherDataURL.host?.contains("staging") == true, "AppConfiguration endpointConfig")
		roundTripJSON(appCfg, "AppConfiguration")
		roundTripBinary(appCfg, "AppConfiguration")

		check(SettingReader.shared.read(Settings.WeatherEnvironment.contentEnvironment) == .production, "TeaSettings WeatherEnvironment")
		check(SettingReader.shared.read(Settings.Location.mockedCurrentLocation) == .none, "TeaSettings MockLocation")
		check(SettingReader.shared.read(Settings.Notifications.Precipitation.Overrides.currentCondition) == .none, "TeaSettings Precipitation.Overrides")
		check(SettingReader.shared.read(Settings.Geocoding.clientServerSideRevGeo) == .default, "TeaSettings Geocoding")
		check(Settings.HomeAndWork.homeAndWorkLabelEnabled == true, "TeaSettings HomeAndWork")

		let hugeIndent = ShortDescription<Location>(["a": 1]).describe(withIndentation: Int.max)
		check(hugeIndent.contains("Location(...)"), "ShortDescription caps Int.max indentation")
		let cyclic = CyclicDescribable()
		check(cyclic.description.contains("CyclicDescribable(...)"), "ShortDescription caps cyclic ShortDescribable graph")

		// 4. Locations, ShortDescribable, -0.0 normalization, BinaryWireCodec error handling, LocationModels
		let cc = CountryCode.code("US")
		check(cc.value == "US" && cc.description.contains("US"), "CountryCode ShortDescribable")
		let nanCoord: CLLocationCoordinate2D? = CLLocationCoordinate2D(latitude: .nan, longitude: 0)
		let badLatCoord: CLLocationCoordinate2D? = CLLocationCoordinate2D(latitude: 95, longitude: 0)
		let nilCoord: CLLocationCoordinate2D? = nil
		check(LocationCoordinate(nanCoord) == nil && LocationCoordinate(badLatCoord) == nil && LocationCoordinate(nilCoord) == nil, "LocationCoordinate rejects NaN/invalid/nil")

		let negZeroID = Location.Identifier(id: "", name: "Zero", coordinate: CLLocationCoordinate2D(latitude: -0.0, longitude: -0.0))
		let posZeroID = Location.Identifier(id: "", name: "Zero", coordinate: CLLocationCoordinate2D(latitude: 0.0, longitude: 0.0))
		check(negZeroID.uniqueID == posZeroID.uniqueID && CLLocation(negZeroID).storeKey == CLLocation(posZeroID).storeKey, "Signed -0.0 normalized in uniqueID and storeKey")

		let loc = Location.cupertino.with(secondaryName: "California")
		check(loc.inlineName == "Cupertino, California" && loc.sanitizedSecondaryName == "California", "Location inlineName/sanitizedSecondaryName")
		check(Location.sanitizedSecondaryName("Cupertino", name: "Cupertino") == nil, "Location sanitizedSecondaryName deduplicates")
		check(loc.preservingName("Apple Park").name == "Apple Park" && loc.preservingName("").name == "Cupertino", "Location preservingName")
		check(loc.description.contains("Cupertino") && loc.identifier.description.contains("cupertino"), "Location ShortDescribable")
		roundTripJSON(loc, "Location")
		roundTripBinary(loc, "Location")

		let loi = LocationOfInterest(type: .home, location: loc, fullAddress: "1 Main St", shortAddress: "Main St")
		check(loi.type.title == "Home" && loi.searchDisplayAddress == "Main St" && loi.imageName == "house.fill", "LocationOfInterest")
		roundTripJSON(loi, "LocationOfInterest")
		roundTripBinary(loi, "LocationOfInterest")

		roundTripJSON(LocationDisplayContext(canActAsLocationOfInterest: true), "LocationDisplayContext")
		roundTripBinary(LocationDisplayContext(canActAsLocationOfInterest: true), "LocationDisplayContext")

		let cur = CurrentLocation.location(.current)
		check(cur.id == Location.currentLocationID && cur.identifier.intentIdentifier == Location.currentLocationIntentID, "CurrentLocation & intentIdentifier")
		roundTripBinary(cur, "CurrentLocation")

		let saved1 = SavedLocation.location(.london)
		let placeholder = SavedLocation.placeholder(.init(identifier: Location.newYork.identifier, searchTitle: "NYC", searchSubtitle: "NY"))
		check(placeholder.name == "NYC" && SavedLocation.areListsEqual([saved1], [saved1]) && !SavedLocation.areListsEqual([saved1], [placeholder]), "SavedLocation & areListsEqual")
		roundTripBinary(saved1, "SavedLocation")

		let model = LocationModel(location: loc, locationOfInterest: loi, isPredictedLocation: false)
		check(model.coalesceLocationID == loc.id && model.timeZone == loc.timeZone && model.kind == .saved, "LocationModel")
		roundTripJSON(model, "LocationModel")
		roundTripBinary(model, "LocationModel")

		// BinaryWireCodec negative tests: truncated, oversized, corrupt JSON leaves data unconsumed
		var truncated = Data([1, 2])
		do { _ = try Location.read(from: &truncated); check(false, "BinaryDecodable truncated") } catch { check(truncated.count == 2, "BinaryDecodable truncated leaves buffer intact") }
		var oversized = Data([0xFF, 0xFF, 0xFF, 0x7F])
		do { _ = try Location.read(from: &oversized); check(false, "BinaryDecodable oversized") } catch { check(oversized.count == 4, "BinaryDecodable oversized rejected") }
		var corrupt = Data([4, 0, 0, 0]) + Data("xxxx".utf8)
		do { _ = try Location.read(from: &corrupt); check(false, "BinaryDecodable corrupt") } catch { check(corrupt.count == 8, "BinaryDecodable corrupt JSON leaves buffer unconsumed") }

		let mapping = LocationIndexMapper.makeMapping(
			from: [Location.london.identifier, Location.cupertino.identifier, Location.jerusalem.identifier],
			savedLocations: [Location.cupertino.identifier, Location.newYork.identifier, Location.london.identifier]
		)
		check(mapping == [0: 2, 1: 0], "LocationIndexMapper.makeMapping")

		if failed == 0 {
			print("PASS \(passed) checks")
		} else {
			print("FAIL \(failed) of \(passed + failed) checks")
		}
		exit(failed == 0 ? 0 : 1)
	}
}
