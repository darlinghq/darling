// The part of WeatherUI that Maps imports. The formats, symbols and colours are Darling's own choices.
import Foundation
import os
import UIKit
import WeatherKit
import WeatherUI

setvbuf(stdout, nil, _IONBF, 0)
var failures = 0
func expect(_ passed: Bool, _ what: String) {
	if !passed { print("FAIL:", what); failures += 1 }
}

// The first UserDefaults hands the launch arguments to CFPreferences, so it must exist before Locale.current is read.
let defaults = UserDefaults.standard
let locale = Locale.current
// The registered runs that pass -AppleLocale must really be in that locale.
let arguments = CommandLine.arguments
let pinned = arguments.firstIndex(of: "-AppleLocale").map { arguments[$0 + 1] }
print("locale", locale.identifier)
if let pinned { expect(locale.identifier == pinned, "locale \(locale.identifier), wanted \(pinned)") }

func localized(_ value: Int) -> String {
	let formatter = NumberFormatter()
	formatter.locale = locale
	return formatter.string(from: NSNumber(value: value))!
}
func check(_ temperature: Measurement<UnitTemperature>, _ degrees: Int, _ suffixes: [String]) {
	let digits = temperature.formattedDigitsOnlyString()
	let text = temperature.formattedString()
	expect(digits == localized(degrees), "digits of \(temperature): \(digits)")
	expect(text.hasPrefix(localized(degrees)) && suffixes.contains { text.hasSuffix($0) }, "text of \(temperature): \(text)")
}

// Some locales leave the F out; the measured ones keep the C (macOS 26.7.3, public Foundation formatter).
for (setting, unit, suffixes, boiling) in [("Celsius", UnitTemperature.celsius, ["°C"], 100), ("Fahrenheit", .fahrenheit, ["°F", "°"], 212)] {
	defaults.set(setting, forKey: "AppleTemperatureUnit")
	check(Measurement(value: 72.4, unit: unit), 72, suffixes)
	check(Measurement(value: -12.6, unit: unit), -13, suffixes)
	check(Measurement(value: -0.4, unit: unit), 0, suffixes)
	check(Measurement(value: 373.15, unit: .kelvin), boiling, suffixes)
}
defaults.removeObject(forKey: "AppleTemperatureUnit")

// Without a setting of the user's the region decides.
if defaults.string(forKey: "AppleTemperatureUnit") == nil {
	let literal = ["de_DE": "22 °C", "en_GB": "22°C", "en_BS": "72°"]
	if let pinned, let text = literal[pinned] {
		let temperature = Measurement(value: 22.2, unit: UnitTemperature.celsius)
		expect(temperature.formattedString() == text, "text in \(pinned): \(temperature.formattedString())")
		expect(temperature.formattedDigitsOnlyString() == String(text.prefix(2)), "digits in \(pinned)")
	}
} else {
	print("skipped the literal temperature checks: AppleTemperatureUnit is set globally")
}

let bold = AttributedString(markdown: "**bold**  text\nnext", fallback: "fallback")
expect(String(bold.characters) == "bold  text\nnext", "markdown text: \(String(bold.characters))")
expect(bold.runs.contains { $0.inlinePresentationIntent == .stronglyEmphasized }, "bold run")
expect(String(AttributedString(markdown: "**open", fallback: "fallback").characters) == "**open", "unclosed emphasis stays text")
let broken = AttributedString(markdown: "^[a](inflect: )", fallback: "**fallback**")
expect(String(broken.characters) == "**fallback**", "fallback as plain text: \(String(broken.characters))")

// 2026-12-31 23:59:59 UTC
let lastSecond = Date(timeIntervalSince1970: 1_798_761_599)
let start = lastSecond.startOfDay
expect(start == Calendar.current.startOfDay(for: lastSecond) && start <= lastSecond && start.startOfDay == start, "start of day")
let utc = lastSecond.formattedMonthDayYear(timeZone: TimeZone(secondsFromGMT: 0)!)
let east = lastSecond.formattedMonthDayYear(timeZone: TimeZone(secondsFromGMT: 3600)!)
expect(utc != east, "the time zone decides the day: \(utc), \(east)")
if locale.calendar.identifier == .gregorian, localized(2026) == "2026" {
	expect(utc.contains("2026") && east.contains("2027"), "the year across midnight: \(utc), \(east)")
}

let unfillable = ["wind", "wind.snow", "thermometer.snowflake", "hurricane", "tropicalstorm"]
for condition in WeatherCondition.allCases {
	for daylight in [false, true] {
		let plain = condition.conditionIcon(isDaylight: daylight, isFilled: false, forLightBackground: false)
		let filled = condition.conditionIcon(isDaylight: daylight, isFilled: true, forLightBackground: true)
		expect(!plain.name.isEmpty && !plain.name.hasSuffix(".fill"), "symbol of \(condition)")
		expect(filled.name == (unfillable.contains(plain.name) ? plain.name : plain.name + ".fill"), "filled symbol of \(condition)")
		expect(!plain.palette.isEmpty && plain.palette.count == filled.palette.count && plain.palette != filled.palette, "palette of \(condition)")
	}
}
expect(WeatherCondition.clear.conditionIcon(isDaylight: true, isFilled: false, forLightBackground: false).name == "sun.max", "clear day")
expect(WeatherCondition.clear.conditionIcon(isDaylight: false, isFilled: true, forLightBackground: false).name == "moon.stars.fill", "clear night")

expect(Logger.subsystem == "com.apple.WeatherUI", "subsystem")

func components(_ hex: String) -> [Int] {
	var red: CGFloat = -1, green: CGFloat = -1, blue: CGFloat = -1, alpha: CGFloat = -1
	expect(UIColor(hex: hex).getRed(&red, green: &green, blue: &blue, alpha: &alpha), "components of \(hex)")
	return [red, green, blue, alpha].map { Int(($0 * 255).rounded()) }
}
for hex in ["#FF8800", "ff8800", " #F80 ", "#F80F", "#FF8800FF"] {
	expect(components(hex) == [255, 136, 0, 255], "color \(hex)")
}
expect(components("#FF880080") == [255, 136, 0, 128], "alpha")
for hex in ["", "#", "#12", "#12345", "#1234567", "zzzzzz", "+12345", "0xFF8800", "#123456789"] {
	expect(components(hex) == [0, 0, 0, 255], "bad color \(hex)")
}

print(failures == 0 ? "PASS" : "\(failures) failures")
exit(failures == 0 ? 0 : 1)
