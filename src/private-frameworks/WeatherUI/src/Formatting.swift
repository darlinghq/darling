// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import os
import UIKit

// AppleTemperatureUnit first, then the region, as in Foundation's MeasurementFormatter, except that a locale without
// a region gets Celsius.
private func shownTemperature(_ temperature: Measurement<UnitTemperature>) -> Measurement<UnitTemperature> {
	let unit: UnitTemperature
	switch UserDefaults.standard.string(forKey: "AppleTemperatureUnit") {
	case "Celsius": unit = .celsius
	case "Fahrenheit": unit = .fahrenheit
	default: unit = ["US", "PR", "BS", "KY", "PW"].contains(Locale.current.regionCode ?? "") ? .fahrenheit : .celsius
	}
	// Adding zero turns -0 into 0.
	return Measurement(value: temperature.converted(to: unit).value.rounded() + 0, unit: unit)
}

extension Measurement where UnitType == UnitTemperature {
	// GUESS: whole degrees with the unit, in the locale's short pattern.
	public func formattedString() -> String {
		let formatter = MeasurementFormatter()
		formatter.locale = Locale.current
		formatter.unitOptions = .providedUnit
		formatter.unitStyle = .short
		formatter.numberFormatter.maximumFractionDigits = 0
		return formatter.string(from: shownTemperature(self))
	}

	// GUESS: the same number with neither degree sign nor unit.
	public func formattedDigitsOnlyString() -> String {
		let formatter = NumberFormatter()
		formatter.locale = Locale.current
		formatter.numberStyle = .decimal
		formatter.maximumFractionDigits = 0
		let value = shownTemperature(self).value
		return formatter.string(from: NSNumber(value: value)) ?? String(value)
	}
}

extension AttributedString {
	// GUESS: inline markup only with whitespace kept, and extended attributes allowed.
	public init(markdown: String, fallback: String) {
		let options = MarkdownParsingOptions(allowsExtendedAttributes: true, interpretedSyntax: .inlineOnlyPreservingWhitespace)
		do {
			self = try AttributedString(markdown: markdown, options: options, baseURL: nil)
		} catch {
			self = AttributedString(fallback)
		}
	}
}

extension Date {
	// GUESS: the day of the current calendar and its time zone.
	public var startOfDay: Date {
		Calendar.current.startOfDay(for: self)
	}

	// GUESS: the locale's abbreviated month, day and year.
	public func formattedMonthDayYear(timeZone: TimeZone) -> String {
		let formatter = DateFormatter()
		formatter.locale = Locale.current
		formatter.timeZone = timeZone
		formatter.setLocalizedDateFormatFromTemplate("yMMMd")
		return formatter.string(from: self)
	}
}

extension Logger {
	// GUESS: the text.
	public static var subsystem: String {
		"com.apple.WeatherUI"
	}
}

private enum Logged {
	static let badHex: Void = NSLog("WeatherUI: UIColor(hex:) was given no color, using black")
}

extension UIColor {
	// GUESS: RGB, RGBA, RRGGBB or RRGGBBAA with an optional "#". Anything else gives opaque black.
	public convenience init(hex: String) {
		var digits = hex.trimmingCharacters(in: .whitespacesAndNewlines)
		if digits.hasPrefix("#") {
			digits.removeFirst()
		}
		if digits.count == 3 || digits.count == 4 {
			digits = String(digits.flatMap { [$0, $0] })
		}
		if digits.count == 6 {
			digits += "ff"
		}
		var rgba: UInt32 = 0x0000_00ff
		if digits.count == 8, digits.allSatisfy({ $0.isASCII && $0.isHexDigit }), let value = UInt32(digits, radix: 16) {
			rgba = value
		} else {
			_ = Logged.badHex
		}
		func component(_ shift: UInt32) -> CGFloat {
			CGFloat((rgba >> shift) & 0xff) / 255
		}
		self.init(red: component(24), green: component(16), blue: component(8), alpha: component(0))
	}
}
