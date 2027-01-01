@preconcurrency import CoreLocation
@preconcurrency import Foundation

public struct Wind: Codable, Equatable, Sendable {
	@frozen public enum CompassDirection: String, CaseIterable, Codable, CustomStringConvertible, Hashable, Sendable {
		case north
		case northNortheast
		case northeast
		case eastNortheast
		case east
		case eastSoutheast
		case southeast
		case southSoutheast
		case south
		case southSouthwest
		case southwest
		case westSouthwest
		case west
		case westNorthwest
		case northwest
		case northNorthwest

		public var description: String {
			switch self {
			case .north: return "North"
			case .northNortheast: return "North-northeast"
			case .northeast: return "Northeast"
			case .eastNortheast: return "East-northeast"
			case .east: return "East"
			case .eastSoutheast: return "East-southeast"
			case .southeast: return "Southeast"
			case .southSoutheast: return "South-southeast"
			case .south: return "South"
			case .southSouthwest: return "South-southwest"
			case .southwest: return "Southwest"
			case .westSouthwest: return "West-southwest"
			case .west: return "West"
			case .westNorthwest: return "West-northwest"
			case .northwest: return "Northwest"
			case .northNorthwest: return "North-northwest"
			}
		}

		public var accessibilityDescription: String { description }

		public var abbreviation: String {
			switch self {
			case .north: return "N"
			case .northNortheast: return "NNE"
			case .northeast: return "NE"
			case .eastNortheast: return "ENE"
			case .east: return "E"
			case .eastSoutheast: return "ESE"
			case .southeast: return "SE"
			case .southSoutheast: return "SSE"
			case .south: return "S"
			case .southSouthwest: return "SSW"
			case .southwest: return "SW"
			case .westSouthwest: return "WSW"
			case .west: return "W"
			case .westNorthwest: return "WNW"
			case .northwest: return "NW"
			case .northNorthwest: return "NNW"
			}
		}
	}

	public var compassDirection: CompassDirection
	public var direction: Measurement<UnitAngle>
	public var speed: Measurement<UnitSpeed>
	public var gust: Measurement<UnitSpeed>?

	public init(compassDirection: CompassDirection, direction: Measurement<UnitAngle>, speed: Measurement<UnitSpeed>, gust: Measurement<UnitSpeed>?) {
		self.compassDirection = compassDirection
		self.direction = direction
		self.speed = speed
		self.gust = gust
	}
}

public struct UVIndex: Codable, Equatable, Sendable {
	@frozen public enum ExposureCategory: String, CaseIterable, Codable, Comparable, CustomStringConvertible, Hashable, Sendable {
		case low
		case moderate
		case high
		case veryHigh
		case extreme

		public var description: String {
			switch self {
			case .low: return "Low"
			case .moderate: return "Moderate"
			case .high: return "High"
			case .veryHigh: return "Very high"
			case .extreme: return "Extreme"
			}
		}

		public var accessibilityDescription: String { description }

		public var rangeValue: ClosedRange<Int> {
			switch self {
			case .low: return 0...2
			case .moderate: return 3...5
			case .high: return 6...7
			case .veryHigh: return 8...10
			case .extreme: return 11...Int.max
			}
		}

		public static func < (lhs: ExposureCategory, rhs: ExposureCategory) -> Bool {
			lhs.rangeValue.lowerBound < rhs.rangeValue.lowerBound
		}
	}

	public var value: Int
	public var category: ExposureCategory

	public init(value: Int, category: ExposureCategory) {
		self.value = value
		self.category = category
	}
}

public struct WeatherAttribution: Codable, Equatable, Sendable {
	public var serviceName: String
	public var legalPageURL: URL
	public var squareMarkURL: URL
	public var combinedMarkDarkURL: URL
	public var combinedMarkLightURL: URL

	public init(serviceName: String, legalPageURL: URL, squareMarkURL: URL, combinedMarkDarkURL: URL, combinedMarkLightURL: URL) {
		self.serviceName = serviceName
		self.legalPageURL = legalPageURL
		self.squareMarkURL = squareMarkURL
		self.combinedMarkDarkURL = combinedMarkDarkURL
		self.combinedMarkLightURL = combinedMarkLightURL
	}
}

public struct WeatherMetadata: Codable, Equatable, Sendable {
	public var date: Date
	public var expirationDate: Date
	public let latitude: Double
	public let longitude: Double
	public var location: CLLocation { CLLocation(latitude: latitude, longitude: longitude) }

	public init(date: Date, expirationDate: Date, latitude: Double, longitude: Double) {
		self.date = date
		self.expirationDate = expirationDate
		self.latitude = latitude
		self.longitude = longitude
	}
}

public struct WeatherAvailability: Codable, Equatable, Sendable {
	public enum AvailabilityKind: String, Codable, Hashable, Sendable {
		case available
		case temporarilyUnavailable
		case unsupported
		case unknown
	}

	public var minuteAvailability: AvailabilityKind
	public var alertAvailability: AvailabilityKind
}

public struct CurrentWeather: Codable, Equatable, Sendable {
	public var date: Date
	public var cloudCover: Double
	public var condition: WeatherCondition
	public var symbolName: String
	public var dewPoint: Measurement<UnitTemperature>
	public var humidity: Double
	public var precipitationIntensity: Measurement<UnitSpeed>
	public var pressure: Measurement<UnitPressure>
	public var pressureTrend: PressureTrend
	public var isDaylight: Bool
	public var temperature: Measurement<UnitTemperature>
	public var apparentTemperature: Measurement<UnitTemperature>
	public var uvIndex: UVIndex
	public var visibility: Measurement<UnitLength>
	public var wind: Wind
	public var metadata: WeatherMetadata
}

public struct MinuteWeather: Codable, Equatable, Sendable {
	public var date: Date
	public var precipitation: Precipitation
	public var precipitationChance: Double
	public var precipitationIntensity: Measurement<UnitSpeed>
}

public struct HourWeather: Codable, Equatable, Sendable {
	public var date: Date
	public var cloudCover: Double
	public var condition: WeatherCondition
	public var symbolName: String
	public var dewPoint: Measurement<UnitTemperature>
	public var humidity: Double
	public var isDaylight: Bool
	public var precipitation: Precipitation
	public var precipitationChance: Double
	public var precipitationAmount: Measurement<UnitLength>
	public var pressure: Measurement<UnitPressure>
	public var pressureTrend: PressureTrend
	public var temperature: Measurement<UnitTemperature>
	public var apparentTemperature: Measurement<UnitTemperature>
	public var uvIndex: UVIndex
	public var visibility: Measurement<UnitLength>
	public var wind: Wind
}

public struct SunEvents: Codable, Equatable, Sendable {
	public var astronomicalDawn: Date?
	public var nauticalDawn: Date?
	public var civilDawn: Date?
	public var sunrise: Date?
	public var solarNoon: Date?
	public var sunset: Date?
	public var civilDusk: Date?
	public var nauticalDusk: Date?
	public var astronomicalDusk: Date?
	public var solarMidnight: Date?

	public init(astronomicalDawn: Date?, nauticalDawn: Date?, civilDawn: Date?, sunrise: Date?, solarNoon: Date?, sunset: Date?, civilDusk: Date?, nauticalDusk: Date?, astronomicalDusk: Date?, solarMidnight: Date?) {
		self.astronomicalDawn = astronomicalDawn
		self.nauticalDawn = nauticalDawn
		self.civilDawn = civilDawn
		self.sunrise = sunrise
		self.solarNoon = solarNoon
		self.sunset = sunset
		self.civilDusk = civilDusk
		self.nauticalDusk = nauticalDusk
		self.astronomicalDusk = astronomicalDusk
		self.solarMidnight = solarMidnight
	}
}

public struct MoonEvents: Codable, Equatable, Sendable {
	public var phase: MoonPhase
	public var moonrise: Date?
	public var moonset: Date?

	public init(phase: MoonPhase, moonrise: Date?, moonset: Date?) {
		self.phase = phase
		self.moonrise = moonrise
		self.moonset = moonset
	}
}

public struct DayWeather: Codable, Equatable, Sendable {
	public var date: Date
	public var condition: WeatherCondition
	public var symbolName: String
	public var highTemperature: Measurement<UnitTemperature>
	public var lowTemperature: Measurement<UnitTemperature>
	public var precipitation: Precipitation
	public var precipitationChance: Double
	public var rainfallAmount: Measurement<UnitLength>
	public var snowfallAmount: Measurement<UnitLength>
	public var precipitationAmount: Measurement<UnitLength>
	public var sun: SunEvents
	public var moon: MoonEvents
	public var uvIndex: UVIndex
	public var wind: Wind
}

public struct WeatherAlert: Codable, Equatable, Sendable {
	public var detailsURL: URL
	public var source: String
	public var summary: String
	public var region: String?
	public var severity: WeatherSeverity
	public var metadata: WeatherMetadata
}

public struct Forecast<Element: Codable & Equatable & Sendable>: Codable, Equatable, RandomAccessCollection, Sendable {
	public typealias Index = Int

	public var forecast: [Element]
	public var metadata: WeatherMetadata

	public init(_ forecast: [Element], metadata: WeatherMetadata) {
		self.forecast = forecast
		self.metadata = metadata
	}

	public var startIndex: Int { forecast.startIndex }
	public var endIndex: Int { forecast.endIndex }
	public subscript(position: Int) -> Element { forecast[position] }
}

extension Forecast where Element == MinuteWeather {
	// The service writes this text, and Darling gets no answer from it.
	public var summary: String { "" }
}

public struct Weather: Codable, Equatable, Sendable {
	public var currentWeather: CurrentWeather
	public var minuteForecast: Forecast<MinuteWeather>?
	public var hourlyForecast: Forecast<HourWeather>
	public var dailyForecast: Forecast<DayWeather>
	public var weatherAlerts: [WeatherAlert]?
	public var availability: WeatherAvailability
}
