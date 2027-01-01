// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Dispatch
@preconcurrency import Foundation
import os

// MARK: - Foundation Extensions

public extension JSONDecoder {
	func decode<T: Decodable>(
		_ type: T.Type,
		withJSONObject jsonObject: Any,
		options: NSJSONWritingOptions = []
	) throws -> T {
		guard options.contains(.fragmentsAllowed) || JSONSerialization.isValidJSONObject(jsonObject) else {
			throw DecodingError.dataCorrupted(
				DecodingError.Context(codingPath: [], debugDescription: "Invalid JSON object")
			)
		}
		let data = try JSONSerialization.data(withJSONObject: jsonObject, options: options)
		return try decode(type, from: data)
	}
}

public extension DateInterval {
	func distance(_ component: Calendar.Component, calendar: Calendar = .current) -> Int? {
		let comps = calendar.dateComponents([component], from: start, to: end)
		return comps.value(for: component)
	}
}

public extension URL {
	init?(object: NSObject?) {
		if let url = object as? URL {
			self = url
		} else if let str = object as? String, let url = URL(string: str) {
			self = url
		} else {
			return nil
		}
	}

	func isEquivalent(to other: URL) -> Bool {
		standardized.absoluteURL == other.standardized.absoluteURL
	}

	func pathWithoutLeadingSlash() -> String {
		path.leadingSlashesRemoved()
	}

	func pathQueryAndFragmentWithoutLeadingSlash() -> String {
		guard let comps = URLComponents(url: self, resolvingAgainstBaseURL: true) else {
			return pathWithoutLeadingSlash()
		}
		var result = comps.percentEncodedPath.leadingSlashesRemoved()
		if let query = comps.percentEncodedQuery, !query.isEmpty {
			result += "?" + query
		}
		if let fragment = comps.percentEncodedFragment, !fragment.isEmpty {
			result += "#" + fragment
		}
		return result
	}
}

public extension Date {
	init?(
		year: Int,
		month: Int,
		day: Int,
		hour: Int = 0,
		minute: Int = 0,
		calendar: Calendar = .current
	) {
		var comps = DateComponents()
		comps.year = year
		comps.month = month
		comps.day = day
		comps.hour = hour
		comps.minute = minute
		guard let date = calendar.date(from: comps) else {
			return nil
		}
		self = date
	}

	func previousDay(calendar: Calendar = .current) -> Date {
		calendar.date(byAdding: .day, value: -1, to: self) ?? addingTimeInterval(-86400)
	}

	func nextDay(calendar: Calendar = .current) -> Date {
		calendar.date(byAdding: .day, value: 1, to: self) ?? addingTimeInterval(86400)
	}

	func isEqual(to other: Date, components: Set<Calendar.Component>, calendar: Calendar = .current) -> Bool {
		calendar.dateComponents(components, from: self) == calendar.dateComponents(components, from: other)
	}
}

public extension Calendar {
	static var gregorian: Calendar {
		Calendar(identifier: .gregorian)
	}
}

// MARK: - CoreGraphics Extensions

public extension CGFloat {
	var floor: CGFloat {
		Foundation.floor(self)
	}

	var ceiling: CGFloat {
		Foundation.ceil(self)
	}

	var rounded: CGFloat {
		Foundation.round(self)
	}
}

public extension CGRect {
	var isLandscape: Bool {
		width > height
	}

	static func from(size: CGSize) -> CGRect {
		CGRect(origin: .zero, size: size)
	}

	func center(in container: CGRect) -> CGRect {
		CGRect(
			x: container.midX - width / 2,
			y: container.midY - height / 2,
			width: width,
			height: height
		)
	}
}

public extension CGSize {
	var isInfinite: Bool {
		width.isInfinite || height.isInfinite
	}

	var isLandscape: Bool {
		width > height
	}

	var isNan: Bool {
		width.isNaN || height.isNaN
	}

	func scaledToFit(in target: CGSize, times: Int = 1, horizontally: Bool = true) -> CGSize {
		guard width.isFinite, height.isFinite, target.width.isFinite, target.height.isFinite,
		      width > 0, height > 0, target.width > 0, target.height > 0, times > 0 else {
			return .zero
		}
		let factor = CGFloat(times)
		let scale = horizontally
			? (target.width * factor) / width
			: (target.height * factor) / height
		return CGSize(width: width * scale, height: height * scale)
	}
}

// MARK: - Swift Standard Library & System Extensions

public extension OSAllocatedUnfairLock {
	var valueWithLock: State {
		get { withLock { $0 } }
		nonmutating set { withLock { $0 = newValue } }
	}
}

public extension FloatingPoint {
	func normalize(from source: ClosedRange<Self>, to destination: ClosedRange<Self>, clamp: Bool = true) -> Self {
		guard !isNaN else {
			return .nan
		}
		let span = source.upperBound - source.lowerBound
		let destSpan = destination.upperBound - destination.lowerBound
		guard span != 0, span.isFinite, destSpan.isFinite else {
			return destination.lowerBound
		}
		var t = (self - source.lowerBound) / span
		if clamp {
			t = t.clamped(0 ... 1)
		}
		return destination.lowerBound + t * destSpan
	}
}

public extension Comparable {
	func clamped(_ range: ClosedRange<Self>) -> Self {
		Swift.min(Swift.max(self, range.lowerBound), range.upperBound)
	}
}

public extension String {
	func urlQueryEscaped(excludingCharacters: String? = nil) -> String? {
		var allowed = CharacterSet.urlQueryAllowed
		if let excluding = excludingCharacters {
			allowed.remove(charactersIn: excluding)
		}
		return addingPercentEncoding(withAllowedCharacters: allowed)
	}

	func leadingSlashesRemoved() -> String {
		var idx = startIndex
		while idx < endIndex && self[idx] == "/" {
			idx = index(after: idx)
		}
		return String(self[idx...])
	}

	func append(pathComponent: String) -> String {
		(self as NSString).appendingPathComponent(pathComponent)
	}

	static func random(length: Int) -> String {
		guard length > 0 else { return "" }
		let alphabet = Array("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")
		var result = ""
		result.reserveCapacity(length)
		for _ in 0 ..< length {
			result.append(alphabet[Int.random(in: 0 ..< alphabet.count)])
		}
		return result
	}
}

public extension Sequence {
	func compact<T>() -> [T] where Element == T? {
		compactMap { $0 }
	}
}

public extension Array where Element: Hashable {
	func containsDuplicates() -> Bool {
		var seen = Set<Element>()
		seen.reserveCapacity(count)
		for elem in self {
			if !seen.insert(elem).inserted {
				return true
			}
		}
		return false
	}
}

public extension RandomAccessCollection {
	var firstAndLast: (first: Element, last: Element)? {
		guard let f = first, let l = last else { return nil }
		return (first: f, last: l)
	}

	func element(
		_ target: Element,
		equatedBy predicate: (Element, Element) -> Bool,
		offsetBy offset: Int
	) -> Element? {
		guard let idx = firstIndex(where: { predicate($0, target) }) else {
			return nil
		}
		guard let shifted = index(idx, offsetBy: offset, limitedBy: offset >= 0 ? endIndex : startIndex) else {
			return nil
		}
		return shifted < endIndex ? self[shifted] : nil
	}
}

public extension RandomAccessCollection where Element: Equatable {
	func element(_ target: Element, offsetBy offset: Int) -> Element? {
		element(target, equatedBy: ==, offsetBy: offset)
	}
}

public extension Collection {
	var isNotEmpty: Bool {
		!isEmpty
	}

	subscript(safe index: Index) -> Element? {
		validate(index: index) ? self[index] : nil
	}

	func validate(index: Index) -> Bool {
		index >= startIndex && index < endIndex
	}
}

public extension Optional where Wrapped == Int {
	var int32Value: Int32? {
		flatMap { Int32(exactly: $0) }
	}
}

public extension UserDefaults {
	// GUESS: shared app-group UserDefaults suite.
	static var booksAppGroup: UserDefaults {
		UserDefaults(suiteName: "group.org.darlinghq.BookFoundation") ?? .standard
	}

	// GUESS: registers baseline reading preference defaults.
	static func books_registerReadingSettings() {
		booksAppGroup.register([:])
	}
}

public extension DispatchQueue {
	static func dispatchAsyncOnMainIfNeeded(block: @escaping () -> Void) {
		if Thread.isMainThread {
			block()
		} else {
			DispatchQueue.main.async(execute: block)
		}
	}
}
