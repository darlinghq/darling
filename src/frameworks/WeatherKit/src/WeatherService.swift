@preconcurrency import CoreLocation
@preconcurrency import Foundation

public enum WeatherError: LocalizedError, Hashable, Sendable {
	case permissionDenied
	case unknown

	public var errorDescription: String? {
		switch self {
		case .permissionDenied: return "This app may not use the weather service."
		case .unknown: return "The weather service failed."
		}
	}

	public var failureReason: String? {
		switch self {
		case .permissionDenied: return "The weather service accepts only apps that Apple has registered for it."
		case .unknown: return nil
		}
	}

	public var recoverySuggestion: String? {
		switch self {
		case .permissionDenied: return "Use an app that gets the weather from another service."
		case .unknown: return nil
		}
	}

	public var helpAnchor: String? { nil }
}

public struct WeatherQuery<T>: Sendable {
	init() {}

	public static var availability: WeatherQuery<WeatherAvailability> { .init() }
	public static var current: WeatherQuery<CurrentWeather> { .init() }
	public static var minute: WeatherQuery<Forecast<MinuteWeather>?> { .init() }
	public static var hourly: WeatherQuery<Forecast<HourWeather>> { .init() }
	public static var daily: WeatherQuery<Forecast<DayWeather>> { .init() }
	public static var alerts: WeatherQuery<[WeatherAlert]?> { .init() }
	// Not documented; applications import it.
	public static var airQuality: WeatherQuery<AirQuality?> { .init() }
}

extension WeatherQuery where T == Forecast<HourWeather> {
	public static func hourly(startDate: Date, endDate: Date) -> WeatherQuery<T> { .init() }
}

extension WeatherQuery where T == Forecast<DayWeather> {
	public static func daily(startDate: Date, endDate: Date) -> WeatherQuery<T> { .init() }
}

// The weather comes from a server of Apple's that wants a token which only an app with the WeatherKit capability gets.
// Darling cannot get one, so every request fails with the documented error for that.
public final class WeatherService: Sendable {
	public static let shared = WeatherService()

	public init() {}

	public final var attribution: WeatherAttribution {
		get async throws { throw WeatherError.permissionDenied }
	}

	public final func weather(for location: CLLocation) async throws -> Weather { throw WeatherError.permissionDenied }

	@preconcurrency
	public final func weather<T: Sendable>(for location: CLLocation, including dataSet: WeatherQuery<T>) async throws -> T { throw WeatherError.permissionDenied }

	@preconcurrency
	public final func weather<T1: Sendable, T2: Sendable>(
		for location: CLLocation, including dataSet1: WeatherQuery<T1>, _ dataSet2: WeatherQuery<T2>
	) async throws -> (T1, T2) { throw WeatherError.permissionDenied }

	@preconcurrency
	public final func weather<T1: Sendable, T2: Sendable, T3: Sendable>(
		for location: CLLocation, including dataSet1: WeatherQuery<T1>, _ dataSet2: WeatherQuery<T2>, _ dataSet3: WeatherQuery<T3>
	) async throws -> (T1, T2, T3) { throw WeatherError.permissionDenied }

	@preconcurrency
	public final func weather<T1: Sendable, T2: Sendable, T3: Sendable, T4: Sendable>(
		for location: CLLocation, including dataSet1: WeatherQuery<T1>, _ dataSet2: WeatherQuery<T2>, _ dataSet3: WeatherQuery<T3>, _ dataSet4: WeatherQuery<T4>
	) async throws -> (T1, T2, T3, T4) { throw WeatherError.permissionDenied }

	@preconcurrency
	public final func weather<T1: Sendable, T2: Sendable, T3: Sendable, T4: Sendable, T5: Sendable>(
		for location: CLLocation, including dataSet1: WeatherQuery<T1>, _ dataSet2: WeatherQuery<T2>, _ dataSet3: WeatherQuery<T3>, _ dataSet4: WeatherQuery<T4>, _ dataSet5: WeatherQuery<T5>
	) async throws -> (T1, T2, T3, T4, T5) { throw WeatherError.permissionDenied }

	@preconcurrency
	public final func weather<T1: Sendable, T2: Sendable, T3: Sendable, T4: Sendable, T5: Sendable, T6: Sendable>(
		for location: CLLocation, including dataSet1: WeatherQuery<T1>, _ dataSet2: WeatherQuery<T2>, _ dataSet3: WeatherQuery<T3>, _ dataSet4: WeatherQuery<T4>, _ dataSet5: WeatherQuery<T5>, _ dataSet6: WeatherQuery<T6>
	) async throws -> (T1, T2, T3, T4, T5, T6) { throw WeatherError.permissionDenied }
}
