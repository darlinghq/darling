// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// UnitDefaults, UnitManagerType, UnitSetupManagerType, and UnitManager
// for WeatherCore (Wave 1A). GUESS throughout where inferred from dynamic imports.

@preconcurrency import Foundation

public struct UnitDefaults: Sendable {
	private let usesMetric: Bool

	public init(locale: Locale) {
		self.usesMetric = locale.usesMetricSystem
	}

	public var temperature: UnitTemperature { usesMetric ? .celsius : .fahrenheit }
	public var windSpeed: UnitSpeed { usesMetric ? .kilometersPerHour : .milesPerHour }
	public var windGust: UnitSpeed { windSpeed }
	public var pressure: UnitPressure { usesMetric ? .hectopascals : .inchesOfMercury }
	public var visibility: UnitLength { usesMetric ? .kilometers : .miles }
	public var precipitationRainfall: UnitLength { usesMetric ? .millimeters : .inches }
	public var precipitationSnowfall: UnitLength { usesMetric ? .centimeters : .inches }
}

public protocol UnitManagerType: AnyObject {
	var precipitationRainfall: UnitLength { get }
}

public protocol UnitSetupManagerType: AnyObject {
	func setupClient()
}

public final class UnitManager: UnitManagerType {
	public enum Notification {
		public static let didUpdateUnits = Foundation.Notification.Name("WeatherCore.UnitManager.didUpdateUnits")
	}

	public static let standard = UnitManager()

	private let stateLock = NSLock()
	private let persistenceLock = NSRecursiveLock()
	private let defaults: UserDefaults
	private var _temperature: UnitConfiguration.Temperature?
	private var _windSpeed: UnitConfiguration.WindSpeed?
	private var _pressure: UnitConfiguration.Pressure?
	private var _distance: UnitConfiguration.Distance?
	private var _precipitation: UnitConfiguration.Precipitation?

	private static let tempKey = "WeatherCore.preferredTemperatureUnit"
	private static let windKey = "WeatherCore.preferredWindSpeedUnit"
	private static let pressureKey = "WeatherCore.preferredPressureUnit"
	private static let distanceKey = "WeatherCore.preferredDistanceUnit"
	private static let precipKey = "WeatherCore.preferredPrecipitationUnit"

	public init(defaults: UserDefaults = .weatherShared) {
		self.defaults = defaults
		refreshUnitsFromStorage()
	}

	private func withStateLock<T>(_ body: () -> T) -> T {
		stateLock.lock()
		defer { stateLock.unlock() }
		return body()
	}

	public var availableTemperatureUnits: [UnitConfiguration.Temperature] { UnitConfiguration.Temperature.allCases }
	public var availableWindSpeedUnits: [UnitConfiguration.WindSpeed] { UnitConfiguration.WindSpeed.allCases }
	public var availablePressureUnits: [UnitConfiguration.Pressure] { UnitConfiguration.Pressure.allCases }
	public var availableDistanceUnits: [UnitConfiguration.Distance] { UnitConfiguration.Distance.allCases }
	public var availablePrecipitationUnits: [UnitConfiguration.Precipitation] { UnitConfiguration.Precipitation.allCases }

	public var systemWideTemperatureUnit: UnitConfiguration.Temperature? {
		UnitDefaults(locale: .current).temperature == .fahrenheit ? .fahrenheit : .celsius
	}

	public var preferredTemperatureUnit: UnitConfiguration.Temperature? { withStateLock { _temperature } }
	public var preferredWindUnit: UnitConfiguration.WindSpeed? { withStateLock { _windSpeed } }
	public var preferredPressureUnit: UnitConfiguration.Pressure? { withStateLock { _pressure } }
	public var preferredDistanceUnit: UnitConfiguration.Distance? { withStateLock { _distance } }
	public var preferredPrecipitationUnit: UnitConfiguration.Precipitation? { withStateLock { _precipitation } }

	public var hasPreferredUnits: Bool {
		withStateLock {
			_temperature != nil || _windSpeed != nil || _pressure != nil || _distance != nil || _precipitation != nil
		}
	}

	public var temperature: UnitTemperature {
		preferredTemperatureUnit?.asUnit ?? UnitDefaults(locale: .current).temperature
	}
	public var windSpeed: UnitSpeed {
		preferredWindUnit?.asUnit ?? UnitDefaults(locale: .current).windSpeed
	}
	public var windGust: UnitSpeed { windSpeed }
	public var pressure: UnitPressure {
		preferredPressureUnit?.asUnit ?? UnitDefaults(locale: .current).pressure
	}
	public var visibility: UnitLength {
		preferredDistanceUnit?.asUnit ?? UnitDefaults(locale: .current).visibility
	}
	public var precipitationRainfall: UnitLength {
		preferredPrecipitationUnit?.asUnit ?? UnitDefaults(locale: .current).precipitationRainfall
	}

	public func setPreferredTemperatureUnit(_ unit: UnitConfiguration.Temperature?) {
		update(\._temperature, to: unit, key: Self.tempKey)
	}

	public func setPreferredWindSpeedUnit(_ unit: UnitConfiguration.WindSpeed?) {
		update(\._windSpeed, to: unit, key: Self.windKey)
	}

	public func setPreferredPressureUnit(_ unit: UnitConfiguration.Pressure?) {
		update(\._pressure, to: unit, key: Self.pressureKey)
	}

	public func setPreferredDistanceUnit(_ unit: UnitConfiguration.Distance?) {
		update(\._distance, to: unit, key: Self.distanceKey)
	}

	public func setPreferredPrecipitationUnit(_ unit: UnitConfiguration.Precipitation?) {
		update(\._precipitation, to: unit, key: Self.precipKey)
	}

	public func resetPreferredUnits() {
		persistenceLock.lock()
		withStateLock {
			_temperature = nil
			_windSpeed = nil
			_pressure = nil
			_distance = nil
			_precipitation = nil
		}
		for key in [Self.tempKey, Self.windKey, Self.pressureKey, Self.distanceKey, Self.precipKey] {
			defaults.removeObject(forKey: key)
		}
		persistenceLock.unlock()
		NotificationCenter.default.post(name: Notification.didUpdateUnits, object: self)
	}

	public func refreshUnitsFromStorage() {
		persistenceLock.lock()
		let temp = defaults.string(forKey: Self.tempKey).flatMap(UnitConfiguration.Temperature.init(rawValue:))
		let wind = defaults.string(forKey: Self.windKey).flatMap(UnitConfiguration.WindSpeed.init(rawValue:))
		let pressure = defaults.string(forKey: Self.pressureKey).flatMap(UnitConfiguration.Pressure.init(rawValue:))
		let distance = defaults.string(forKey: Self.distanceKey).flatMap(UnitConfiguration.Distance.init(rawValue:))
		let precip = defaults.string(forKey: Self.precipKey).flatMap(UnitConfiguration.Precipitation.init(rawValue:))
		withStateLock {
			_temperature = temp
			_windSpeed = wind
			_pressure = pressure
			_distance = distance
			_precipitation = precip
		}
		persistenceLock.unlock()
	}

	private func update<T: RawRepresentable>(
		_ path: ReferenceWritableKeyPath<UnitManager, T?>,
		to value: T?,
		key: String
	) where T.RawValue == String {
		persistenceLock.lock()
		withStateLock {
			self[keyPath: path] = value
		}
		if let value {
			defaults.set(value.rawValue, forKey: key)
		} else {
			defaults.removeObject(forKey: key)
		}
		persistenceLock.unlock()
		NotificationCenter.default.post(name: Notification.didUpdateUnits, object: self)
	}
}
