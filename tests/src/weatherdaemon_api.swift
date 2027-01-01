// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreLocation
import Darwin
import Foundation
import TeaFoundation
import TeaSettings
import WeatherDaemon

@main
struct WeatherDaemonAPITest {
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

	static func main() {
		// 1. C/ObjC symbol WDWeatherLibraryDirectory via dlsym
		if let sym = dlsym(dlopen(nil, RTLD_NOW), "WDWeatherLibraryDirectory") {
			typealias Fn = @convention(c) () -> Unmanaged<NSString>?
			let fn = unsafeBitCast(sym, to: Fn.self)
			let dir = fn()?.takeUnretainedValue() as String?
			check(dir != nil && dir!.hasSuffix("/Weather"), "WDWeatherLibraryDirectory returns .../Weather path")
		} else {
			check(false, "WDWeatherLibraryDirectory symbol resolvable")
		}

		// 2. Date & Calendar extensions
		let utc = TimeZone(secondsFromGMT: 0)!
		let cal = Calendar.gregorianCalendar(with: utc)
		check(cal.timeZone == utc, "Calendar.gregorianCalendar(with:) sets timeZone")
		let curCal = Calendar.currentCalendar(with: utc)
		check(curCal.timeZone == utc, "Calendar.currentCalendar(with:) sets timeZone")

		let sampleDate = Date(timeIntervalSince1970: 1_700_002_345.789) // 2023-11-14 22:52:25.789 UTC
		let zeroed = sampleDate.zeroMinutes(timeZone: utc)
		let comps = cal.dateComponents([.hour, .minute, .second], from: zeroed)
		check(comps.minute == 0 && comps.second == 0 && comps.hour == 22, "Date.zeroMinutes zeroes minutes, seconds, and subseconds without underflow")

		// 3. TeaSettings.Settings.Daemon + AppGroup.weather
		let reader = SettingReader.shared
		check(reader.read(Settings.Daemon.fetchesWeatherData) == true, "Daemon.fetchesWeatherData default true")
		check(reader.read(Settings.Daemon.cacheWeatherDataWhenFetchingFromCloudKit) == true, "Daemon.cacheWeatherData default true")
		check(reader.read(Settings.Daemon.disableCaching) == false, "Daemon.disableCaching default false")
		check(reader.read(Settings.Daemon.treatmentIdentifierOverrides) == "", "Daemon.treatmentIdentifierOverrides default empty")
		check(reader.read(Settings.Daemon.Performance.enableWorkloop) == false, "Performance.enableWorkloop default false")
		check(reader.read(Settings.Daemon.Performance.deferXPCServiceLaunch) == false, "Performance.deferXPCServiceLaunch default false")
		check(reader.read(Settings.Daemon.Performance.clearCachesWithinXPCActivity) == false, "Performance.clearCachesWithinXPCActivity default false")
		check(AppGroup.weather.containerURL.lastPathComponent == "Weather", "AppGroup.weather containerURL ends in Weather")

		// 4. Double.clamped, Array<Double> bounds, CLLocationCoordinate2D Codable + BinaryCodable + id
		check((-5.0).clamped(to: 0.0...10.0) == 0.0, "Double.clamped below lowerBound")
		check(15.0.clamped(to: 0.0...10.0) == 10.0, "Double.clamped above upperBound")
		check(4.5.clamped(to: 0.0...10.0) == 4.5, "Double.clamped inside range")

		let bbox: [Double] = [37.0, -123.0, 38.0, -122.0]
		check(bbox.minLatitude == 37.0 && bbox.maxLatitude == 38.0, "Array<Double> min/max latitude")
		check(bbox.minLongitude == -123.0 && bbox.maxLongitude == -122.0, "Array<Double> min/max longitude")
		check(bbox.center.latitude == 37.5 && bbox.center.longitude == -122.5, "Array<Double> center")
		let emptyBox: [Double] = []
		check(emptyBox.minLatitude == 0.0 && emptyBox.center.latitude == 0.0, "Array<Double> empty safe")
		let dirtyBox: [Double] = [.nan, .infinity, 10.0, 20.0, .infinity, -.infinity, 30.0, 40.0]
		check(dirtyBox.minLatitude == 10.0 && dirtyBox.maxLatitude == 30.0, "Array<Double> filters NaN/Inf latitudes")
		check(dirtyBox.minLongitude == 20.0 && dirtyBox.maxLongitude == 40.0, "Array<Double> filters NaN/Inf longitudes")
		let hugeBox: [Double] = [1e308, 1e308, 1e308, 1e308]
		check(hugeBox.center.latitude.isFinite && hugeBox.center.longitude.isFinite, "Array<Double> center avoids overflow")

		let coord1 = CLLocationCoordinate2D(latitude: 37.7749, longitude: -122.4194)
		let coord2 = CLLocationCoordinate2D(latitude: 48.8566, longitude: 2.3522)
		check(coord1.id == "37.7749,-122.4194", "CLLocationCoordinate2D.id format")
		do {
			let encoded = try JSONEncoder().encode(coord1)
			let decoded = try JSONDecoder().decode(CLLocationCoordinate2D.self, from: encoded)
			check(decoded.latitude == coord1.latitude && decoded.longitude == coord1.longitude, "CLLocationCoordinate2D Codable round-trip")
		} catch {
			check(false, "CLLocationCoordinate2D Codable failed: \(error)")
		}

		do {
			var buf = Data()
			try coord1.write(to: &buf)
			try coord2.write(to: &buf)
			check(buf.count == 32, "CLLocationCoordinate2D binary write 32 bytes for 2 coords")
			var slice = buf
			let r1 = try CLLocationCoordinate2D.read(from: &slice)
			check(slice.startIndex == 16 && slice.count == 16, "CLLocationCoordinate2D binary read advances slice startIndex")
			let r2 = try CLLocationCoordinate2D.read(from: &slice)
			check(r1.latitude == coord1.latitude && r1.longitude == coord1.longitude, "First binary coord matches")
			check(r2.latitude == coord2.latitude && r2.longitude == coord2.longitude, "Second binary coord matches from non-zero startIndex")
			check(slice.isEmpty, "Binary buffer empty after 2 reads")

			var shortData = Data([1, 2, 3])
			var threw = false
			do {
				_ = try CLLocationCoordinate2D.read(from: &shortData)
			} catch {
				threw = true
			}
			check(threw, "CLLocationCoordinate2D binary read throws on truncated data")
		} catch {
			check(false, "CLLocationCoordinate2D BinaryCodable failed: \(error)")
		}

		// 5. Bundle & Error extensions
		check(Bundle.main.internalExtrasAssembly == nil, "Bundle.internalExtrasAssembly nil for non-extras bundle")
		let nsErr = NSError(domain: "TestDomain", code: 42, userInfo: nil) as Error
		check(nsErr.domainAndCode == "TestDomain:42", "Error.domainAndCode")
		check(nsErr.logSafeDescription.contains("TestDomain:42"), "Error.logSafeDescription contains domainAndCode")

		// 6. Models, Metadata, LocationInfo, Options, Errors, Factory, Assembly, Actor, DemoDataProvider
		let now = Date(timeIntervalSince1970: 1_700_000_000)
		let meta = Metadata(
			readTime: now,
			expireTime: now.addingTimeInterval(3600),
			reportedTime: now,
			version: 1,
			latitude: 37.7749,
			longitude: -122.4194,
			language: "en",
			providerName: "Provider",
			providerLogo: nil,
			temporarilyUnavailable: false,
			units: .metric,
			attributionUrl: "https://example.com",
			sourceType: .apple
		)
		let locInfo = LocationInfo(
			metadata: meta,
			primaryName: "San Francisco",
			secondaryName: "CA",
			preciseName: nil,
			countryCode: "US",
			timeZone: "America/Los_Angeles"
		)
		let locResult = LocationInfoResult(locationInfo: locInfo, isExact: true)
		check(locResult.locationInfo.primaryName == "San Francisco", "LocationInfoResult.locationInfo")

		let opts = WeatherDataRequestOptions(
			locationOptions: WeatherRequestLocationOptions(decimalPrecision: 2),
			treatmentIdentifiers: [101, 202],
			timeZone: utc
		)
		check(opts.locationOptions?.decimalPrecision == 2, "WeatherDataRequestOptions.locationOptions")
		check(opts.treatmentIdentifiers == [101, 202], "WeatherDataRequestOptions.treatmentIdentifiers")
		check(opts.timeZone == utc, "WeatherDataRequestOptions.timeZone")

		let missingErr = WeatherModel.MissingProductError(product: .forecastHourly)
		check(missingErr.product == .forecastHourly, "WeatherModel.MissingProductError.product")

		let nhf = NextHourForecast(metadata: meta)
		check((try? JSONEncoder().encode(nhf)) != nil, "NextHourForecast Encodable")

		struct DummyConfig: DaemonConfigurationProviderType {}
		let factory: WDSAuthenticatorFactoryType = WDSAuthenticatorFactory(clientConfigurationProvider: DummyConfig())
		let endpoint = WDSEndpoint(url: URL(string: "https://example.com")!, portOverrideProvider: { 8443 })
		check(endpoint.portOverrideProvider?() == 8443, "WDSEndpoint portOverrideProvider")
		let auth = factory.makeAuthenticator(for: endpoint)
		check(!String(describing: type(of: auth)).isEmpty, "WDSAuthenticatorFactory.makeAuthenticator returns authenticator")

		let assembly: BundleAssemblyType = Assembly()
		check(assembly is Assembly, "Assembly conforms to BundleAssemblyType")
		_ = NotificationsActor.shared
		_ = WeatherDataStore()
		_ = WeatherStatisticsDataStore()

		let demo = DemoDataProvider()
		check(demo.demoData(named: "nonexistent-fixture.bin", subdirectory: nil) == nil, "DemoDataProvider missing file returns nil")
		check(demo.demoData(named: "/etc/hosts", subdirectory: nil) == nil, "DemoDataProvider rejects absolute name")
		check(demo.demoData(named: "sub/file.json", subdirectory: nil) == nil, "DemoDataProvider rejects slash in name")
		check(demo.demoData(named: "file\0.json", subdirectory: nil) == nil, "DemoDataProvider rejects NUL in name")
		check(demo.demoData(named: "fixture.json", subdirectory: "../escape") == nil, "DemoDataProvider rejects .. in subdirectory")
		check(demo.demoData(named: "fixture.json", subdirectory: "/tmp") == nil, "DemoDataProvider rejects absolute subdirectory")
		check(demo.demoData(named: "a..b.json", subdirectory: nil) == nil, "DemoDataProvider handles valid double-dot name safely")

		// 7. MidpointInterpolator, WeatherInterpolator, ExtremaAccumulator edge cases
		let t0 = Date(timeIntervalSince1970: 1_700_000_000)
		let points = [
			InterpolationElement(value: 10.0, date: t0),
			InterpolationElement(value: 20.0, date: t0.addingTimeInterval(3600)),
			InterpolationElement(value: 20.0, date: t0.addingTimeInterval(7200)),
			InterpolationElement(value: 30.0, date: t0.addingTimeInterval(10800)),
		]
		let interp = MidpointInterpolator()
		do {
			// Single point
			let single = try interp.interpolationValue(data: [points[0]], date: t0.addingTimeInterval(500), interpolationMode: .cubic)
			check(single == 10.0, "MidpointInterpolator n==1 returns sole value")

			// Out-of-range clamping
			let beforeStart = try interp.interpolationValue(data: points, date: t0.addingTimeInterval(-3600), interpolationMode: .monotoneCubic)
			let afterEnd = try interp.interpolationValue(data: points, date: t0.addingTimeInterval(20000), interpolationMode: .monotoneCubic)
			check(beforeStart == 10.0 && afterEnd == 30.0, "MidpointInterpolator clamps out-of-range dates")

			// Unsorted + duplicate timestamps (latest overwrites)
			let unsortedDup = [
				InterpolationElement(value: 30.0, date: t0.addingTimeInterval(3600)),
				InterpolationElement(value: 5.0, date: t0),
				InterpolationElement(value: 10.0, date: t0),
			]
			let midDup = try interp.interpolationValue(data: unsortedDup, date: t0.addingTimeInterval(1800), interpolationMode: .cubic)
			check(abs(midDup - 20.0) < 1e-9, "MidpointInterpolator handles unsorted + duplicate timestamps")

			let flatMono = try interp.interpolationValue(data: points, date: t0.addingTimeInterval(5400), interpolationMode: .monotoneCubic)
			check(abs(flatMono - 20.0) < 1e-9, "MidpointInterpolator monotoneCubic preserves flat plateau")

			let riseMono = try interp.interpolationValue(data: points, date: t0.addingTimeInterval(1800), interpolationMode: .monotoneCubic)
			check(riseMono >= 10.0 && riseMono <= 20.0, "MidpointInterpolator monotoneCubic stays within [10, 20]")

			// Extreme Fritsch-Carlson slope ratios (must not overflow to NaN)
			let extremePts = [
				InterpolationElement(value: 0.0, date: t0),
				InterpolationElement(value: 1e100, date: t0.addingTimeInterval(1)),
				InterpolationElement(value: 1e100 + 1e-220, date: t0.addingTimeInterval(2)),
				InterpolationElement(value: 2e100, date: t0.addingTimeInterval(3)),
			]
			let extremeVal = try interp.interpolationValue(data: extremePts, date: t0.addingTimeInterval(1.5), interpolationMode: .monotoneCubic)
			check(extremeVal.isFinite, "MidpointInterpolator extreme Fritsch-Carlson slopes stay finite")
		} catch {
			check(false, "MidpointInterpolator unexpected throw: \(error)")
		}

		// Throwing error paths: empty, NaN value, NaN element date, NaN query date
		func expectsThrow(_ label: String, _ block: () throws -> Double) {
			var threw = false
			do { _ = try block() } catch { threw = true }
			check(threw, label)
		}
		expectsThrow("MidpointInterpolator throws on empty data") {
			try interp.interpolationValue(data: [], date: t0, interpolationMode: .cubic)
		}
		expectsThrow("MidpointInterpolator throws on NaN value") {
			try interp.interpolationValue(data: [InterpolationElement(value: .nan, date: t0)], date: t0, interpolationMode: .cubic)
		}
		expectsThrow("MidpointInterpolator throws on NaN element date") {
			try interp.interpolationValue(data: [InterpolationElement(value: 1.0, date: Date(timeIntervalSince1970: .nan))], date: t0, interpolationMode: .cubic)
		}
		expectsThrow("MidpointInterpolator throws on NaN query date") {
			try interp.interpolationValue(data: points, date: Date(timeIntervalSince1970: .nan), interpolationMode: .cubic)
		}

		// WeatherInterpolator.reduce edge cases
		let extReducer = WeatherInterpolator<Double, ExtremaResult>()
		if let ext = extReducer.reduce(points, from: t0, to: t0.addingTimeInterval(10800), clampRange: 12.0...25.0, useMonotone: true) {
			check(abs(ext.minValue - 12.0) < 1e-9 && abs(ext.maxValue - 25.0) < 1e-9, "WeatherInterpolator.reduce clamps extrema to range")
		} else {
			check(false, "WeatherInterpolator.reduce returned ExtremaResult")
		}
		if let sameDay = extReducer.reduce(points, from: t0, to: t0, clampRange: nil, useMonotone: true) {
			check(sameDay.minValue == 10.0 && sameDay.maxValue == 10.0, "WeatherInterpolator.reduce startDate == endDate")
		} else {
			check(false, "WeatherInterpolator.reduce startDate == endDate non-nil")
		}
		check(extReducer.reduce(points, from: t0.addingTimeInterval(100), to: t0, clampRange: nil, useMonotone: true) == nil, "WeatherInterpolator.reduce startDate > endDate returns nil")

		let dblReducer = WeatherInterpolator<Double, Double>()
		let linearPts = [
			InterpolationElement(value: 0.0, date: t0),
			InterpolationElement(value: 100.0, date: t0.addingTimeInterval(100)),
		]
		if let meanVal = dblReducer.reduce(linearPts, from: t0, to: t0.addingTimeInterval(100), clampRange: nil, useMonotone: false) {
			check(abs(meanVal - 50.0) < 1e-9, "WeatherInterpolator.reduce Double returns unbiased uniform mean")
		} else {
			check(false, "WeatherInterpolator.reduce Double non-nil")
		}
		let strReducer = WeatherInterpolator<Double, String>()
		check(strReducer.reduce(points, from: t0, to: t0.addingTimeInterval(100), clampRange: nil, useMonotone: false) == nil, "WeatherInterpolator.reduce unsupported B returns nil")

		let acc = ExtremaAccumulator()
		acc.accumulate(value: .nan, date: t0)
		check(acc.result == nil, "ExtremaAccumulator ignores NaN")
		acc.accumulate(value: 5.0, date: t0)
		acc.accumulate(value: 15.0, date: t0.addingTimeInterval(60))
		check(acc.result?.minValue == 5.0 && acc.result?.maxValue == 15.0, "ExtremaAccumulator tracks min/max")

		if failed == 0 {
			print("PASS \(passed) checks")
		} else {
			print("FAIL \(failed) of \(passed + failed) checks")
		}
		exit(failed == 0 ? 0 : 1)
	}
}
