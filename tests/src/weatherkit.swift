// The documented parts of WeatherKit that need no weather. The names, their order, the ranges and the symbols were compared
// on macOS 26.7.3. A real answer of the weather service needs an app that is registered for it.
//   swiftc -swift-version 5 weatherkit.swift
import CoreLocation
import Foundation
import WeatherKit

setvbuf(stdout, nil, _IONBF, 0)
var failures = 0
func expect(_ passed: Bool, _ what: String) {
	if !passed { print("FAIL:", what); failures += 1 }
}

func checkNames<T: RawRepresentable & CaseIterable & CustomStringConvertible & Codable & Equatable>(_ type: T.Type, _ names: String) where T.RawValue == String {
	expect(T.allCases.map(\.rawValue) == names.split(separator: " ").map(String.init), "names of \(type)")
	expect(T.allCases.allSatisfy { $0.description.isEmpty == ($0 as? Precipitation == Precipitation.none) }, "descriptions of \(type)")
	let all = Array(T.allCases)
	expect((try? JSONDecoder().decode([T].self, from: JSONEncoder().encode(all))) == all, "coding of \(type)")
}

checkNames(WeatherCondition.self, "blizzard blowingDust blowingSnow breezy clear cloudy drizzle flurries foggy freezingDrizzle freezingRain frigid hail haze heavyRain heavySnow hot hurricane isolatedThunderstorms mostlyClear mostlyCloudy partlyCloudy rain scatteredThunderstorms sleet smoky snow strongStorms sunFlurries sunShowers thunderstorms tropicalStorm windy wintryMix")
checkNames(WeatherSeverity.self, "minor moderate severe extreme unknown")
checkNames(Precipitation.self, "none hail mixed rain sleet snow")
checkNames(PressureTrend.self, "rising falling steady")
checkNames(MoonPhase.self, "new waxingCrescent firstQuarter waxingGibbous full waningGibbous lastQuarter waningCrescent")
checkNames(Wind.CompassDirection.self, "north northNortheast northeast eastNortheast east eastSoutheast southeast southSoutheast south southSouthwest southwest westSouthwest west westNorthwest northwest northNorthwest")
checkNames(UVIndex.ExposureCategory.self, "low moderate high veryHigh extreme")

expect(MoonPhase.allCases.map(\.symbolName) == ["new.moon", "waxing.crescent", "first.quarter", "waxing.gibbous", "full.moon", "waning.gibbous", "last.quarter", "waning.crescent"].map { "moonphase." + $0 }, "symbols of the moon")
expect(Wind.CompassDirection.allCases.map(\.abbreviation) == ["N", "NNE", "NE", "ENE", "E", "ESE", "SE", "SSE", "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"], "abbreviations")
expect(UVIndex.ExposureCategory.allCases.map(\.rangeValue) == [0...2, 3...5, 6...7, 8...10, 11...Int.max], "ranges of the UV index")
expect(UVIndex.ExposureCategory.allCases == UVIndex.ExposureCategory.allCases.sorted(), "order of the UV index")
expect(WeatherAvailability.AvailabilityKind(rawValue: "temporarilyUnavailable") == .temporarilyUnavailable, "kinds of availability")

expect(WeatherError.permissionDenied.errorDescription?.isEmpty == false && WeatherError.permissionDenied.failureReason?.isEmpty == false, "text of the denied error")
expect(WeatherError.permissionDenied.recoverySuggestion?.isEmpty == false && WeatherError.permissionDenied.helpAnchor == nil, "suggestion of the denied error")
expect(WeatherError.unknown.errorDescription?.isEmpty == false && WeatherError.unknown.failureReason == nil && WeatherError.unknown.recoverySuggestion == nil, "text of the unknown error")
expect(WeatherService.shared === WeatherService.shared && WeatherService() !== WeatherService.shared, "services")

// macOS answers a program that is not registered with an undocumented error.
func expectDenied(_ what: String, _ request: () async throws -> Void) async {
	do {
		try await request()
		expect(false, what + " succeeded")
	} catch {
#if DARLING
		expect(error as? WeatherError == .permissionDenied, what + ": error")
#endif
	}
}
let place: CLLocation = CLLocation(latitude: 40.75, longitude: -74)
let day = Date(timeIntervalSinceReferenceDate: 0)
await expectDenied("all weather") { _ = try await WeatherService.shared.weather(for: place) }
await expectDenied("current weather") { _ = try await WeatherService.shared.weather(for: place, including: .current) }
await expectDenied("two queries") { _ = try await WeatherService.shared.weather(for: place, including: .alerts, .minute) }
await expectDenied("days") { _ = try await WeatherService.shared.weather(for: place, including: .daily(startDate: day, endDate: day + 86400)) }

#if DARLING
// The initializers are not public API. Applications import them.
await expectDenied("air quality") { _ = try await WeatherService.shared.weather(for: place, including: .airQuality) }
let metadata = WeatherMetadata(date: day, expirationDate: day + 60, latitude: 40.75, longitude: -74)
expect(metadata.location.coordinate.latitude == 40.75 && metadata.location.coordinate.longitude == -74, "location of the metadata")
let speed = Measurement(value: 3, unit: UnitSpeed.metersPerSecond)
let wind = Wind(compassDirection: .north, direction: Measurement(value: 0, unit: .degrees), speed: speed, gust: nil)
let gusty = Wind(compassDirection: .north, direction: wind.direction, speed: speed, gust: speed * 2)
expect(wind.speed == speed && wind.gust == nil && wind != gusty, "wind")
let winds = Forecast([wind, gusty], metadata: metadata)
let decoded = try? JSONDecoder().decode(Forecast<Wind>.self, from: JSONEncoder().encode(winds))
expect(decoded == winds && decoded?[1].gust?.converted(to: .kilometersPerHour).value.rounded() == 22, "coding of measurements")
let sun = SunEvents(astronomicalDawn: nil, nauticalDawn: nil, civilDawn: nil, sunrise: day, solarNoon: nil, sunset: day + 9, civilDusk: nil, nauticalDusk: nil, astronomicalDusk: nil, solarMidnight: nil)
expect(sun.sunrise == day && sun.sunset == day + 9 && sun.solarNoon == nil, "sun")
expect(MoonEvents(phase: .full, moonrise: nil, moonset: day).moonset == day, "moon")
let forecast = Forecast([UVIndex(value: 1, category: .low), UVIndex(value: 9, category: .veryHigh)], metadata: metadata)
expect(forecast.count == 2 && forecast[1].value == 9 && forecast.map(\.category) == [.low, .veryHigh], "forecast as a collection")
expect((try? JSONDecoder().decode(Forecast<UVIndex>.self, from: JSONEncoder().encode(forecast))) == forecast, "coding of a forecast")
#endif
print(failures == 0 ? "PASS" : "\(failures) checks failed")
exit(failures == 0 ? 0 : 1)
