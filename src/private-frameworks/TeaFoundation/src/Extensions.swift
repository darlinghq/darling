// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Additions to Foundation and the standard library. GUESS: the names are those that applications import.

import Foundation

extension Date {
	public func addSeconds(_ seconds: Int, calendar: Calendar) -> Date {
		calendar.date(byAdding: .second, value: seconds, to: self)!
	}

	public func addMinutes(_ minutes: Int, calendar: Calendar) -> Date {
		calendar.date(byAdding: .minute, value: minutes, to: self)!
	}

	public func addDays(_ days: Int, calendar: Calendar) -> Date {
		calendar.date(byAdding: .day, value: days, to: self)!
	}
}

extension Locale {
	public var textDirectionIsRTL: Bool {
		NSLocale.characterDirection(forLanguage: identifier) == .rightToLeft
	}
}

extension URL {
	/// The value of the first query item of that name.
	public func queryItem(for name: String) -> String? {
		URLComponents(url: self, resolvingAgainstBaseURL: true)?.queryItems?.first { $0.name == name }?.value
	}
}

extension String {
	public func uppercasedWithPreferredLocale() -> String {
		uppercased(with: Locale.preferredLanguages.first.map { Locale(identifier: $0) } ?? Locale.current)
	}
}

extension Sequence {
	/// The first element of each key, in order.
	public func unique<Key: Hashable>(by key: (Element) throws -> Key) rethrows -> [Element] {
		var seen: Set<Key> = []
		return try filter { seen.insert(try key($0)).inserted }
	}
}

extension Array {
	public func sorting<Key: Comparable>(on key: (Element) -> Key) -> [Element] {
		map { (key($0), $0) }.sorted { $0.0 < $1.0 }.map { $0.1 }
	}
}

extension Array where Element: Numeric {
	public var total: Element { reduce(0, +) }
}

extension Collection where Index == Int {
	/// Where the element goes in a sorted collection, after its equals.
	public func insertionIndex(of element: Element, orderBy areInOrder: (Element, Element) -> Bool) -> Int {
		var low = startIndex, high = endIndex
		while low < high {
			let middle = (low + high) / 2
			if areInOrder(element, self[middle]) {
				high = middle
			} else {
				low = middle + 1
			}
		}
		return low
	}

	/// Pieces of `size` elements, the last one with the rest. No piece has 0 elements.
	public func chunk(by size: UInt) -> [[Element]] {
		if size == 0 {
			return []
		}
		let step = Int(clamping: size)
		return stride(from: startIndex, to: endIndex, by: step).map { start in
			Array(self[start..<(start + Swift.min(step, endIndex - start))])
		}
	}
}

extension Dictionary {
	/// Of two elements that get the same key, one stays.
	public func mapKeysAndValues<K: Hashable, V>(_ transform: (Key, Value) throws -> (K, V)) rethrows -> [K: V] {
		var result: [K: V] = [:]
		for (key, value) in self {
			let (newKey, newValue) = try transform(key, value)
			result[newKey] = newValue
		}
		return result
	}
}

extension NSAttributedString {
	/// A copy with the attribute on the whole string.
	public func addingAttribute(_ name: NSAttributedString.Key, value: Any) -> NSAttributedString {
		let result = NSMutableAttributedString(attributedString: self)
		result.addAttribute(name, value: value, range: NSRange(location: 0, length: result.length))
		return result
	}

	/// The format with each "%@" replaced by the next argument.
	public convenience init(_ format: NSAttributedString, arguments: NSAttributedString...) {
		let result = NSMutableAttributedString(attributedString: format)
		var from = 0
		for argument in arguments {
			let rest = NSRange(location: from, length: result.length - from)
			let found = (result.string as NSString).range(of: "%@", options: [], range: rest)
			if found.location == NSNotFound {
				break
			}
			result.replaceCharacters(in: found, with: argument)
			from = found.location + argument.length
		}
		self.init(attributedString: result)
	}
}
