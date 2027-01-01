// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// TemperatureScaleConfiguration, AppConfiguration, manager protocols, and
// BinaryWireCodec for WeatherCore (Wave 1A). GUESS throughout where inferred.

@preconcurrency import Foundation
import TeaFoundation

// MARK: - TemperatureScaleConfiguration

public struct TemperatureScaleConfiguration: Codable, Equatable, Hashable, BinaryEncodable, BinaryDecodable, Sendable {
	public struct ColorStop: Codable, Equatable, Hashable, Sendable {
		public let color: String
		public let location: Double

		public init(color: String, location: Double) {
			self.color = color
			self.location = location
		}
	}

	public struct Gradient: Codable, Equatable, Hashable, Sendable {
		public let stops: [ColorStop]

		public init(stops: [ColorStop]) {
			self.stops = stops
		}

		// GUESS: standard blue-to-red temperature scale in Celsius (-20C to 45C).
		public static let `default` = Gradient(stops: [
			ColorStop(color: "#1B66FF", location: -20.0),
			ColorStop(color: "#4CD4FF", location: 0.0),
			ColorStop(color: "#6BE06B", location: 15.0),
			ColorStop(color: "#FFD43B", location: 28.0),
			ColorStop(color: "#FF3B30", location: 45.0),
		])
	}

	public let gradient: Gradient

	public init(gradient: Gradient = .default) {
		self.gradient = gradient
	}

	public func gradientValueRange(for unit: UnitTemperature) -> ClosedRange<Double> {
		let locations = gradient.stops.map(\.location).filter(\.isFinite)
		let minC = locations.min() ?? -20.0
		let maxC = locations.max() ?? 45.0
		let rawLo = Measurement(value: minC, unit: UnitTemperature.celsius).converted(to: unit).value
		let rawHi = Measurement(value: maxC, unit: UnitTemperature.celsius).converted(to: unit).value
		let lo = rawLo.isFinite ? rawLo : minC
		let hi = rawHi.isFinite ? rawHi : maxC
		return min(lo, hi)...max(lo, hi)
	}

	public static func read(from data: inout Data) throws -> TemperatureScaleConfiguration {
		try BinaryWireCodec.readJSON(TemperatureScaleConfiguration.self, from: &data)
	}

	public func write(to data: inout Data) throws {
		try BinaryWireCodec.writeJSON(self, to: &data)
	}
}

// MARK: - AppConfiguration & Manager Protocols

public struct AppConfiguration: Codable, Equatable, Hashable, BinaryEncodable, BinaryDecodable, Sendable {
	public let cloudKitFallbackConfiguration: CloudKitFallbackConfiguration
	public let reportWeather: ReportWeatherConfiguration
	public let locationsConfiguration: LocationsConfiguration
	public let weatherData: WeatherDataConfiguration
	public let treatmentIDs: [Int64]
	public let notifications: NotificationsConfiguration
	public let segmentSetIDs: [Int32]
	public let temperatureScale: TemperatureScaleConfiguration
	public let providerAttribution: ProviderAttributionConfiguration
	public let locationDecimalPrecision: Int
	public let weatherDynamicCacheQueryDistance: Double
	public let reverseGeocodingRefreshTimeInterval: Double
	public let weatherDynamicCacheQueryTimeInterval: Double
	public let reverseGeocodingDynamicCacheQueryDistance: Double
	public let maps: MapsConfiguration
	public let news: NewsConfiguration
	public let widget: WidgetConfiguration
	public let privacy: PrivacyConfiguration
	private let endpointsByEnvironment: [ContentEnvironment: EndpointConfiguration]

	public init(
		cloudKitFallbackConfiguration: CloudKitFallbackConfiguration = .init(),
		reportWeather: ReportWeatherConfiguration = .init(),
		locationsConfiguration: LocationsConfiguration = .init(),
		weatherData: WeatherDataConfiguration = .init(),
		treatmentIDs: [Int64] = [],
		notifications: NotificationsConfiguration = .init(),
		segmentSetIDs: [Int32] = [],
		temperatureScale: TemperatureScaleConfiguration = .init(),
		providerAttribution: ProviderAttributionConfiguration = .init(),
		locationDecimalPrecision: Int = 3,
		weatherDynamicCacheQueryDistance: Double = 5_000,
		reverseGeocodingRefreshTimeInterval: Double = 86_400,
		weatherDynamicCacheQueryTimeInterval: Double = 900,
		reverseGeocodingDynamicCacheQueryDistance: Double = 500,
		maps: MapsConfiguration = .init(),
		news: NewsConfiguration = .init(),
		widget: WidgetConfiguration = .init(),
		privacy: PrivacyConfiguration = .init(),
		endpointsByEnvironment: [ContentEnvironment: EndpointConfiguration] = [:]
	) {
		self.cloudKitFallbackConfiguration = cloudKitFallbackConfiguration
		self.reportWeather = reportWeather
		self.locationsConfiguration = locationsConfiguration
		self.weatherData = weatherData
		self.treatmentIDs = treatmentIDs
		self.notifications = notifications
		self.segmentSetIDs = segmentSetIDs
		self.temperatureScale = temperatureScale
		self.providerAttribution = providerAttribution
		self.locationDecimalPrecision = locationDecimalPrecision
		self.weatherDynamicCacheQueryDistance = weatherDynamicCacheQueryDistance
		self.reverseGeocodingRefreshTimeInterval = reverseGeocodingRefreshTimeInterval
		self.weatherDynamicCacheQueryTimeInterval = weatherDynamicCacheQueryTimeInterval
		self.reverseGeocodingDynamicCacheQueryDistance = reverseGeocodingDynamicCacheQueryDistance
		self.maps = maps
		self.news = news
		self.widget = widget
		self.privacy = privacy
		self.endpointsByEnvironment = endpointsByEnvironment
	}

	public func endpointConfig(for environment: ContentEnvironment) -> EndpointConfiguration {
		if let configured = endpointsByEnvironment[environment] {
			return configured
		}
		switch environment {
		case .production:
			return EndpointConfiguration(weatherDataURL: URL(string: "https://weather-data.apple.com")!)
		case .staging:
			return EndpointConfiguration(weatherDataURL: URL(string: "https://weather-data-staging.apple.com")!)
		case .qa:
			return EndpointConfiguration(weatherDataURL: URL(string: "https://weather-data-qa.apple.com")!)
		case .development:
			return EndpointConfiguration(weatherDataURL: URL(string: "https://weather-data-dev.apple.com")!)
		}
	}

	public static func read(from data: inout Data) throws -> AppConfiguration {
		try BinaryWireCodec.readJSON(AppConfiguration.self, from: &data)
	}

	public func write(to data: inout Data) throws {
		try BinaryWireCodec.writeJSON(self, to: &data)
	}
}

public protocol AppConfigurationManagerObserver: AnyObject {
	func appConfigurationDidRefresh(_ configuration: AppConfiguration)
}

public protocol AppConfigurationManagerType: AnyObject {
	var appConfiguration: AppConfiguration { get }
	func addObserver(_ observer: AppConfigurationManagerObserver)
	func removeObserver(_ observer: AppConfigurationManagerObserver)
}

public extension AppConfigurationManagerType {
	func fetchAppConfig() -> Promise<AppConfiguration> {
		Promise(value: appConfiguration)
	}
}

// MARK: - Internal Length-Prefixed JSON Wire Codec for BinaryEncodable/BinaryDecodable

internal enum BinaryWireCodec {
	static let maxFrameSize = 16 * 1024 * 1024

	static func writeJSON<T: Encodable>(_ value: T, to data: inout Data) throws {
		let encoder = JSONEncoder()
		encoder.outputFormatting = .sortedKeys
		let payload = try encoder.encode(value)
		guard payload.count <= maxFrameSize, let length = UInt32(exactly: payload.count) else {
			throw NSError(
				domain: "WeatherCore.BinaryWireCodec",
				code: 3,
				userInfo: [NSLocalizedDescriptionKey: "Binary frame exceeds maximum allowed size"]
			)
		}
		var lenLE = length.littleEndian
		withUnsafeBytes(of: &lenLE) { data.append(contentsOf: $0) }
		data.append(payload)
	}

	static func readJSON<T: Decodable>(_ type: T.Type, from data: inout Data) throws -> T {
		guard data.count >= 4 else {
			throw NSError(
				domain: "WeatherCore.BinaryWireCodec",
				code: 1,
				userInfo: [NSLocalizedDescriptionKey: "Truncated binary frame header"]
			)
		}
		let start = data.startIndex
		let rawLen = UInt32(data[start])
			| (UInt32(data[start + 1]) << 8)
			| (UInt32(data[start + 2]) << 16)
			| (UInt32(data[start + 3]) << 24)
		let count = Int(rawLen)
		guard count >= 0, count <= maxFrameSize else {
			throw NSError(
				domain: "WeatherCore.BinaryWireCodec",
				code: 3,
				userInfo: [NSLocalizedDescriptionKey: "Binary frame length exceeds maximum allowed size"]
			)
		}
		guard data.count - 4 >= count else {
			throw NSError(
				domain: "WeatherCore.BinaryWireCodec",
				code: 2,
				userInfo: [NSLocalizedDescriptionKey: "Truncated binary frame payload"]
			)
		}
		let payloadStart = data.index(start, offsetBy: 4)
		let payloadEnd = data.index(payloadStart, offsetBy: count)
		let payload = Data(data[payloadStart..<payloadEnd])
		let decoded = try JSONDecoder().decode(type, from: payload)
		data.removeFirst(4 + count)
		return decoded
	}
}
