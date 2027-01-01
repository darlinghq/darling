// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// WeatherDaemon extensions on Foundation, CoreLocation, TeaSettings, and Swift.Error.
// GUESS throughout where not governed by public Foundation/CoreLocation documentation.

import CoreLocation
import Foundation
import TeaFoundation
import TeaSettings

// MARK: - Date & Calendar

extension Date {
	/// Returns a date in the same hour as `self` with minutes, seconds, and nanoseconds zeroed
	/// in the given time zone.
	// GUESS: hour-truncation behavior inferred from method name; preserves DST fold.
	public func zeroMinutes(timeZone: TimeZone) -> Date {
		guard timeIntervalSince1970.isFinite else { return self }
		let calendar = Calendar.gregorianCalendar(with: timeZone)
		let components = calendar.dateComponents([.minute, .second], from: self)
		let offset = Double((components.minute ?? 0) * 60 + (components.second ?? 0))
		return Date(timeIntervalSince1970: floor(timeIntervalSince1970) - offset)
	}
}

extension Calendar {
	// GUESS: returns Calendar.current configured with the given time zone.
	public static func currentCalendar(with timeZone: TimeZone) -> Calendar {
		var calendar = Calendar.current
		calendar.timeZone = timeZone
		return calendar
	}

	// GUESS: returns a Gregorian calendar configured with the given time zone.
	public static func gregorianCalendar(with timeZone: TimeZone) -> Calendar {
		var calendar = Calendar(identifier: .gregorian)
		calendar.timeZone = timeZone
		return calendar
	}
}

// MARK: - TeaSettings Extensions

extension Settings {
	// GUESS: daemon feature flags and cache-reset settings; defaults favor normal operation.
	public struct Daemon {
		public final class Performance {
			public static let enableWorkloop = Setting<Bool>(
				"weather.daemon.performance.enableWorkloop", defaultValue: false, domain: .standard, access: .public)
			public static let deferXPCServiceLaunch = Setting<Bool>(
				"weather.daemon.performance.deferXPCServiceLaunch", defaultValue: false, domain: .standard, access: .public)
			public static let clearCachesWithinXPCActivity = Setting<Bool>(
				"weather.daemon.performance.clearCachesWithinXPCActivity", defaultValue: false, domain: .standard, access: .public)
		}

		public static let cacheWeatherDataWhenFetchingFromCloudKit = Setting<Bool>(
			"weather.daemon.cacheWeatherDataWhenFetchingFromCloudKit", defaultValue: true, domain: .standard, access: .public)
		public static let clearWeatherDataCacheOnNextLaunch = Setting<Bool>(
			"weather.daemon.clearWeatherDataCacheOnNextLaunch", defaultValue: false, domain: .standard, access: .public)
		public static let clearWeatherAvailableDataSetsCacheOnNextLaunch = Setting<Bool>(
			"weather.daemon.clearWeatherAvailableDataSetsCacheOnNextLaunch", defaultValue: false, domain: .standard, access: .public)
		public static let enableWeatherClockOverrides = Setting<Bool>(
			"weather.daemon.enableWeatherClockOverrides", defaultValue: false, domain: .standard, access: .public)
		public static let fetchesWeatherData = Setting<Bool>(
			"weather.daemon.fetchesWeatherData", defaultValue: true, domain: .standard, access: .public)
		public static let useDemoWeatherData = Setting<Bool>(
			"weather.daemon.useDemoWeatherData", defaultValue: false, domain: .standard, access: .public)
		public static let disableCaching = Setting<Bool>(
			"weather.daemon.disableCaching", defaultValue: false, domain: .standard, access: .public)
		public static let enableFlatbuffers = Setting<Bool>(
			"weather.daemon.enableFlatbuffers", defaultValue: false, domain: .standard, access: .public)
		public static let enableGranularStorage = Setting<Bool>(
			"weather.daemon.enableGranularStorage", defaultValue: false, domain: .standard, access: .public)
		public static let disableStatisticsCaching = Setting<Bool>(
			"weather.daemon.disableStatisticsCaching", defaultValue: false, domain: .standard, access: .public)
		public static let enableDynamicCacheQueries = Setting<Bool>(
			"weather.daemon.enableDynamicCacheQueries", defaultValue: false, domain: .standard, access: .public)
		public static let forceFetchFromServerToFail = Setting<Bool>(
			"weather.daemon.forceFetchFromServerToFail", defaultValue: false, domain: .standard, access: .public)
		public static let forceQAAndNoAuthOnSimulator = Setting<Bool>(
			"weather.daemon.forceQAAndNoAuthOnSimulator", defaultValue: false, domain: .standard, access: .public)
		public static let treatmentIdentifierOverrides = Setting<String>(
			"weather.daemon.treatmentIdentifierOverrides", defaultValue: "", domain: .standard, access: .public)
		public static let enablePushLocationViewLoadData = Setting<Bool>(
			"weather.daemon.enablePushLocationViewLoadData", defaultValue: false, domain: .standard, access: .public)
		public static let clearAQIScalesCacheOnNextLaunch = Setting<Bool>(
			"weather.daemon.clearAQIScalesCacheOnNextLaunch", defaultValue: false, domain: .standard, access: .public)
		public static let clearCachedJWTTokenOnNextLaunch = Setting<Bool>(
			"weather.daemon.clearCachedJWTTokenOnNextLaunch", defaultValue: false, domain: .standard, access: .public)
		public static let disableAvailableDataSetsCaching = Setting<Bool>(
			"weather.daemon.disableAvailableDataSetsCaching", defaultValue: false, domain: .standard, access: .public)
		public static let fetchFromCloudKitWhenServerFails = Setting<Bool>(
			"weather.daemon.fetchFromCloudKitWhenServerFails", defaultValue: false, domain: .standard, access: .public)
		public static let mangleCachedJWTTokenOnNextLaunch = Setting<Bool>(
			"weather.daemon.mangleCachedJWTTokenOnNextLaunch", defaultValue: false, domain: .standard, access: .public)
		public static let enableSendFlatbufferSchemaVersion = Setting<Bool>(
			"weather.daemon.enableSendFlatbufferSchemaVersion", defaultValue: false, domain: .standard, access: .public)
		public static let clearDailySummaryCacheOnNextLaunch = Setting<Bool>(
			"weather.daemon.clearDailySummaryCacheOnNextLaunch", defaultValue: false, domain: .standard, access: .public)
		public static let clearDailyStatisticsCacheOnNextLaunch = Setting<Bool>(
			"weather.daemon.clearDailyStatisticsCacheOnNextLaunch", defaultValue: false, domain: .standard, access: .public)
		public static let clearHourlyStatisticsCacheOnNextLaunch = Setting<Bool>(
			"weather.daemon.clearHourlyStatisticsCacheOnNextLaunch", defaultValue: false, domain: .standard, access: .public)
		public static let clearMonthlyStatisticsCacheOnNextLaunch = Setting<Bool>(
			"weather.daemon.clearMonthlyStatisticsCacheOnNextLaunch", defaultValue: false, domain: .standard, access: .public)
		public static let useSandboxEnvironmentWhenFetchingFromCloudKit = Setting<Bool>(
			"weather.daemon.useSandboxEnvironmentWhenFetchingFromCloudKit", defaultValue: false, domain: .standard, access: .public)
	}
}

extension AppGroup {
	// GUESS: resolves the shared weather container under the user's Library/Weather directory.
	public static var weather: AppGroup {
		let base = FileManager.default.urls(for: .libraryDirectory, in: .userDomainMask).first
			?? URL(fileURLWithPath: NSHomeDirectory(), isDirectory: true).appendingPathComponent("Library", isDirectory: true)
		return AppGroup(containerURL: base.appendingPathComponent("Weather", isDirectory: true))
	}
}

// MARK: - Numeric & Coordinate Extensions

extension Double {
	public func clamped(to range: ClosedRange<Double>) -> Double {
		if self < range.lowerBound {
			return range.lowerBound
		}
		if self > range.upperBound {
			return range.upperBound
		}
		return self
	}
}

extension Array where Element == Double {
	// GUESS: treats flat coordinate arrays as interleaved [lat0, lon0, lat1, lon1, ...].
	private var latitudes: [Double] {
		enumerated().compactMap { index, value in
			(index % 2 == 0 && value.isFinite) ? value : nil
		}
	}

	private var longitudes: [Double] {
		enumerated().compactMap { index, value in
			(index % 2 == 1 && value.isFinite) ? value : nil
		}
	}

	public var maxLatitude: Double {
		latitudes.max() ?? 0.0
	}

	public var minLatitude: Double {
		latitudes.min() ?? 0.0
	}

	public var maxLongitude: Double {
		longitudes.max() ?? 0.0
	}

	public var minLongitude: Double {
		longitudes.min() ?? 0.0
	}

	public var center: CLLocationCoordinate2D {
		let lats = latitudes
		let lons = longitudes
		guard let minLat = lats.min(), let maxLat = lats.max(),
		      let minLon = lons.min(), let maxLon = lons.max() else {
			return CLLocationCoordinate2D(latitude: 0.0, longitude: 0.0)
		}
		return CLLocationCoordinate2D(
			latitude: minLat * 0.5 + maxLat * 0.5,
			longitude: minLon * 0.5 + maxLon * 0.5
		)
	}
}

private enum CoordinateBinaryCodingError: Error {
	case truncatedData
}

extension CLLocationCoordinate2D {
	// GUESS: deterministic string identifier derived from latitude and longitude.
	public var id: String {
		"\(latitude),\(longitude)"
	}
}

extension CLLocationCoordinate2D: @retroactive Codable {
	private enum CodingKeys: String, CodingKey {
		case latitude
		case longitude
	}

	public init(from decoder: Decoder) throws {
		let container = try decoder.container(keyedBy: CodingKeys.self)
		let latitude = try container.decode(Double.self, forKey: .latitude)
		let longitude = try container.decode(Double.self, forKey: .longitude)
		self.init(latitude: latitude, longitude: longitude)
	}

	public func encode(to encoder: Encoder) throws {
		var container = encoder.container(keyedBy: CodingKeys.self)
		try container.encode(latitude, forKey: .latitude)
		try container.encode(longitude, forKey: .longitude)
	}
}

extension CLLocationCoordinate2D: @retroactive BinaryDecodable, @retroactive BinaryEncodable {
	// GUESS: 16-byte little-endian IEEE 754 binary encoding (latitude, then longitude).
	public static func read(from data: inout Data) throws -> CLLocationCoordinate2D {
		guard data.count >= 16 else {
			throw CoordinateBinaryCodingError.truncatedData
		}
		var latBits: UInt64 = 0
		var lonBits: UInt64 = 0
		let start = data.startIndex
		let mid = data.index(start, offsetBy: 8)
		let end = data.index(mid, offsetBy: 8)
		_ = withUnsafeMutableBytes(of: &latBits) { dst in
			data[start..<mid].copyBytes(to: dst)
		}
		_ = withUnsafeMutableBytes(of: &lonBits) { dst in
			data[mid..<end].copyBytes(to: dst)
		}
		data = data[end...]
		return CLLocationCoordinate2D(
			latitude: Double(bitPattern: UInt64(littleEndian: latBits)),
			longitude: Double(bitPattern: UInt64(littleEndian: lonBits))
		)
	}

	public func write(to data: inout Data) throws {
		var latBits = latitude.bitPattern.littleEndian
		var lonBits = longitude.bitPattern.littleEndian
		withUnsafeBytes(of: &latBits) { data.append(contentsOf: $0) }
		withUnsafeBytes(of: &lonBits) { data.append(contentsOf: $0) }
	}
}

// MARK: - Bundle & Error Extensions

extension Bundle {
	// GUESS: optional internal extras bundle; absent on standard macOS installations.
	public static var weatherInternalExtras: Bundle? {
		Bundle(identifier: "com.apple.WeatherInternalExtras")
			?? Bundle(path: "/AppleInternal/Library/PrivateFrameworks/WeatherInternalExtras.framework")
	}

	// GUESS: returns nil when the bundle does not expose an AssemblyType principal class.
	public var internalExtrasAssembly: AssemblyType? {
		nil
	}
}

extension Error {
	// GUESS: compact "<domain>:<code>" representation suitable for diagnostics.
	public var domainAndCode: String {
		let nsError = self as NSError
		return "\(nsError.domain):\(nsError.code)"
	}

	// GUESS: redacts free-form userInfo/localizedDescription in favor of type + domain/code.
	public var logSafeDescription: String {
		"\(type(of: self))(\(domainAndCode))"
	}
}
