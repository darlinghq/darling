// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation
import os
import UIKit

private func wholeDegrees(_ temperature: Measurement<UnitTemperature>) -> (number: String, unit: String) {
	let locale = Locale.current
	let fahrenheit = !locale.usesMetricSystem
	let value = temperature.converted(to: fahrenheit ? .fahrenheit : .celsius).value.rounded()
	let formatter = NumberFormatter()
	formatter.locale = locale
	formatter.numberStyle = .decimal
	formatter.maximumFractionDigits = 0
	// Adding zero turns -0 into 0.
	let number = formatter.string(from: NSNumber(value: value + 0)) ?? String(value + 0)
	return (number, fahrenheit ? "°F" : "°C")
}

extension Measurement where UnitType == UnitTemperature {
	// GUESS: whole degrees Fahrenheit where the locale does not use the metric system, as in "72°F".
	public func formattedString() -> String {
		let degrees = wholeDegrees(self)
		return degrees.number + degrees.unit
	}

	// GUESS: the same number with neither degree sign nor unit.
	public func formattedDigitsOnlyString() -> String {
		wholeDegrees(self).number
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

extension UIColor {
	// GUESS: RGB, RRGGBB or RRGGBBAA, with an optional "#" or "0x". Anything else gives a fully transparent black.
	public convenience init(hex: String) {
		var digits = Substring(hex.trimmingCharacters(in: .whitespacesAndNewlines))
		if digits.hasPrefix("#") {
			digits = digits.dropFirst()
		} else if digits.lowercased().hasPrefix("0x") {
			digits = digits.dropFirst(2)
		}
		var full = String(digits)
		if full.count == 3 {
			full = String(full.flatMap { [$0, $0] })
		}
		if full.count == 6 {
			full += "ff"
		}
		var rgba: UInt32 = 0
		if full.count == 8 && full.allSatisfy(\.isHexDigit) {
			rgba = UInt32(full, radix: 16) ?? 0
		}
		func component(_ shift: UInt32) -> CGFloat {
			CGFloat((rgba >> shift) & 0xff) / 255
		}
		self.init(red: component(24), green: component(16), blue: component(8), alpha: component(0))
	}
}
