// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Beaufort wind scale, Foundation unit extensions, UnitConfiguration, and ConfiguredUnit
// for WeatherCore (Wave 1A). GUESS throughout where inferred from dynamic imports.

@preconcurrency import Foundation

// MARK: - Beaufort Scale

public struct Beaufort: Equatable, Hashable, Sendable {
	public static let maxLevel: Int = 12
	public static let maxExtendedLevel: Int = 17

	public static func symbol(level: Int) -> String {
		"Bft \(max(0, min(level, maxExtendedLevel)))"
	}

	public struct Category: Equatable, Hashable, Sendable {
		public enum Range: Equatable, Hashable, Sendable {
			case closed(ClosedRange<Double>)
			case greaterThanOrEqual(Double)
		}

		public let level: Int
		public let name: String
		private let minMPS: Double
		private let maxMPS: Double?

		internal init(level: Int, name: String, minMPS: Double, maxMPS: Double?) {
			self.level = level
			self.name = name
			self.minMPS = minMPS
			self.maxMPS = maxMPS
		}

		public func range(in unit: UnitSpeed) -> Range {
			let rawLo = Measurement(value: minMPS, unit: UnitSpeed.metersPerSecond).converted(to: unit).value
			let lo = rawLo.isFinite ? rawLo : minMPS
			if let maxMPS {
				let rawHi = Measurement(value: maxMPS, unit: UnitSpeed.metersPerSecond).converted(to: unit).value
				let hi = rawHi.isFinite ? rawHi : maxMPS
				return .closed(min(lo, hi)...max(lo, hi))
			}
			return .greaterThanOrEqual(lo)
		}
	}

	// Standard Beaufort + extended (13-17) thresholds in m/s (WMO / CWB standard).
	internal static let table: [(minMPS: Double, maxMPS: Double?, name: String)] = [
		(0.0, 0.3, "Calm"),
		(0.3, 1.6, "Light air"),
		(1.6, 3.4, "Light breeze"),
		(3.4, 5.5, "Gentle breeze"),
		(5.5, 8.0, "Moderate breeze"),
		(8.0, 10.8, "Fresh breeze"),
		(10.8, 13.9, "Strong breeze"),
		(13.9, 17.2, "Near gale"),
		(17.2, 20.8, "Gale"),
		(20.8, 24.5, "Strong gale"),
		(24.5, 28.5, "Storm"),
		(28.5, 32.7, "Violent storm"),
		(32.7, 37.0, "Hurricane force"),
		(37.0, 41.5, "Beaufort 13"),
		(41.5, 46.2, "Beaufort 14"),
		(46.2, 51.0, "Beaufort 15"),
		(51.0, 56.1, "Beaufort 16"),
		(56.1, nil, "Beaufort 17"),
	]
}

public extension Measurement where UnitType == UnitSpeed {
	func beaufortCategory(useExtendedScale: Bool) -> Beaufort.Category {
		let mps = converted(to: .metersPerSecond).value
		let maxIdx = useExtendedScale ? Beaufort.maxExtendedLevel : Beaufort.maxLevel
		let safeMPS = (mps.isNaN || mps <= 0) ? 0.0 : mps
		for idx in 0..<maxIdx {
			let entry = Beaufort.table[idx]
			if let hi = entry.maxMPS, safeMPS < hi {
				return Beaufort.Category(level: idx, name: entry.name, minMPS: entry.minMPS, maxMPS: hi)
			}
		}
		let last = Beaufort.table[maxIdx]
		return Beaufort.Category(
			level: maxIdx,
			name: last.name,
			minMPS: last.minMPS,
			maxMPS: useExtendedScale ? last.maxMPS : nil
		)
	}
}

// MARK: - Foundation Unit Extensions

public extension UnitSpeed {
	// GUESS: synthetic Beaufort UnitSpeed with linear 1:1 converter fallback.
	static let beaufort = UnitSpeed(symbol: "Bft", converter: UnitConverterLinear(coefficient: 1.0))

	var isBeaufort: Bool {
		self === UnitSpeed.beaufort || symbol == UnitSpeed.beaufort.symbol
	}
}

public extension UnitLength {
	var isMetricVisibility: Bool {
		self == .kilometers || self == .meters
	}

	var isMetricPrecipitation: Bool {
		self == .millimeters || self == .centimeters
	}
}

public extension UnitPressure {
	var isMetric: Bool {
		self == .hectopascals || self == .millibars || self == .kilopascals || self == .millimetersOfMercury
	}
}

public extension UnitTemperature {
	var feelsLikeVarianceThreshold: Double {
		self == .fahrenheit ? 3.0 : 2.0
	}
}

// MARK: - UnitConfiguration & ConfiguredUnit

public struct UnitConfiguration: Equatable, Hashable, Sendable {
	public enum Temperature: String, CaseIterable, Codable, Equatable, Hashable, Sendable {
		case celsius
		case fahrenheit

		public var asUnit: UnitTemperature {
			switch self {
			case .celsius: return .celsius
			case .fahrenheit: return .fahrenheit
			}
		}

		public var symbol: String { asUnit.symbol }
		public var description: String {
			switch self {
			case .celsius: return "Celsius"
			case .fahrenheit: return "Fahrenheit"
			}
		}
	}

	public enum Precipitation: String, CaseIterable, Codable, Equatable, Hashable, Sendable {
		case millimeters
		case inches

		public init?(_ unit: UnitLength) {
			if unit == .inches {
				self = .inches
			} else if unit == .millimeters || unit == .centimeters {
				self = .millimeters
			} else {
				return nil
			}
		}

		public var asUnit: UnitLength {
			switch self {
			case .millimeters: return .millimeters
			case .inches: return .inches
			}
		}

		public var symbol: String { asUnit.symbol }
		public var description: String {
			switch self {
			case .millimeters: return "Millimeters"
			case .inches: return "Inches"
			}
		}
	}

	public enum Distance: String, CaseIterable, Codable, Equatable, Hashable, Sendable {
		case kilometers
		case miles

		public init?(_ unit: UnitLength) {
			if unit == .miles {
				self = .miles
			} else if unit == .kilometers || unit == .meters {
				self = .kilometers
			} else {
				return nil
			}
		}

		public var asUnit: UnitLength {
			switch self {
			case .kilometers: return .kilometers
			case .miles: return .miles
			}
		}

		public var symbol: String { asUnit.symbol }
		public var description: String {
			switch self {
			case .kilometers: return "Kilometers"
			case .miles: return "Miles"
			}
		}
	}

	public enum Pressure: String, CaseIterable, Codable, Equatable, Hashable, Sendable {
		case millibars
		case inchesOfMercury
		case millimetersOfMercury
		case hectopascals
		case kilopascals

		public init?(_ unit: UnitPressure) {
			if unit == .millibars { self = .millibars }
			else if unit == .inchesOfMercury { self = .inchesOfMercury }
			else if unit == .millimetersOfMercury { self = .millimetersOfMercury }
			else if unit == .hectopascals { self = .hectopascals }
			else if unit == .kilopascals { self = .kilopascals }
			else { return nil }
		}

		public var asUnit: UnitPressure {
			switch self {
			case .millibars: return .millibars
			case .inchesOfMercury: return .inchesOfMercury
			case .millimetersOfMercury: return .millimetersOfMercury
			case .hectopascals: return .hectopascals
			case .kilopascals: return .kilopascals
			}
		}

		public var symbol: String { asUnit.symbol }
		public var description: String {
			switch self {
			case .millibars: return "Millibars"
			case .inchesOfMercury: return "Inches of Mercury"
			case .millimetersOfMercury: return "Millimeters of Mercury"
			case .hectopascals: return "Hectopascals"
			case .kilopascals: return "Kilopascals"
			}
		}
	}

	public enum WindSpeed: String, CaseIterable, Codable, Equatable, Hashable, Sendable {
		case milesPerHour
		case kilometersPerHour
		case metersPerSecond
		case knots
		case beaufort

		public init?(_ unit: UnitSpeed) {
			if unit.isBeaufort { self = .beaufort }
			else if unit == .milesPerHour { self = .milesPerHour }
			else if unit == .kilometersPerHour { self = .kilometersPerHour }
			else if unit == .metersPerSecond { self = .metersPerSecond }
			else if unit == .knots { self = .knots }
			else { return nil }
		}

		public var asUnit: UnitSpeed {
			switch self {
			case .milesPerHour: return .milesPerHour
			case .kilometersPerHour: return .kilometersPerHour
			case .metersPerSecond: return .metersPerSecond
			case .knots: return .knots
			case .beaufort: return .beaufort
			}
		}

		public var symbol: String { asUnit.symbol }
		public var description: String {
			switch self {
			case .milesPerHour: return "Miles per Hour"
			case .kilometersPerHour: return "Kilometers per Hour"
			case .metersPerSecond: return "Meters per Second"
			case .knots: return "Knots"
			case .beaufort: return "Beaufort"
			}
		}
	}
}

public enum ConfiguredUnit: Equatable, Hashable, Sendable {
	case temperature(UnitConfiguration.Temperature?)
	case precipitation(UnitConfiguration.Precipitation?)
	case distance(UnitConfiguration.Distance?)
	case pressure(UnitConfiguration.Pressure?)
	case windSpeed(UnitConfiguration.WindSpeed?)
}
