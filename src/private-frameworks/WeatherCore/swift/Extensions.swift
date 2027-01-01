// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Core utility protocols, types, and Foundation/CoreLocation/Dispatch/os extensions
// for WeatherCore (Wave 1A). GUESS throughout where inferred from dynamic imports.

import CoreLocation
import Dispatch
@preconcurrency import Foundation
import os

// MARK: - Clock & Debouncer

public protocol Clock {
	var time: Date { get }
}

public struct SystemClock: Clock, Sendable {
	public init() {}

	public var time: Date {
		Date()
	}
}

public final class Debouncer {
	private let interval: Double
	private let queue: DispatchQueue
	private let lock = NSLock()
	private var generation: UInt64 = 0
	private var pendingWorkItem: DispatchWorkItem?

	public init(interval: Double, queue: DispatchQueue) {
		self.interval = interval
		self.queue = queue
	}

	deinit {
		lock.lock()
		let item = pendingWorkItem
		pendingWorkItem = nil
		lock.unlock()
		item?.cancel()
	}

	public func execute(_ block: @escaping () -> Void) {
		let delay = interval.isFinite && interval > 0 ? interval : 0
		lock.lock()
		generation &+= 1
		let currentGen = generation
		let previous = pendingWorkItem
		let item = DispatchWorkItem { [weak self] in
			guard let self else { return }
			self.lock.lock()
			let isCurrent = (self.generation == currentGen)
			if isCurrent {
				self.pendingWorkItem = nil
			}
			self.lock.unlock()
			if isCurrent {
				block()
			}
		}
		pendingWorkItem = item
		lock.unlock()
		previous?.cancel()
		queue.asyncAfter(deadline: .now() + delay, execute: item)
	}
}

// MARK: - KeyValueStoreType & UserDefaults

public protocol KeyValueStoreType {
	func set<T>(_ value: T, for key: String)
	func commit()
}

private protocol OptionalUnwrappable {
	var unwrappedOrNil: Any? { get }
}

extension Optional: OptionalUnwrappable {
	var unwrappedOrNil: Any? {
		switch self {
		case .some(let value): return value
		case .none: return nil
		}
	}
}

private final class UnitsChangeBridge: NSObject {
	@objc dynamic var token: Int = 0
	private let lock = NSLock()
	private var observer: NSObjectProtocol?

	init(defaults: UserDefaults) {
		super.init()
		self.observer = NotificationCenter.default.addObserver(
			forName: Notification.Name("NSUserDefaultsDidChangeNotification"),
			object: defaults,
			queue: nil
		) { [weak self] _ in
			guard let self else { return }
			self.token &+= 1
		}
	}

	private func detach() {
		lock.lock()
		let obs = observer
		observer = nil
		lock.unlock()
		if let obs {
			NotificationCenter.default.removeObserver(obs)
		}
	}

	override func removeObserver(_ observer: NSObject, forKeyPath keyPath: String, context: UnsafeMutableRawPointer?) {
		super.removeObserver(observer, forKeyPath: keyPath, context: context)
		detach()
	}

	deinit {
		detach()
	}
}

extension UserDefaults: KeyValueStoreType {
	// GUESS: shared app group suite with standard fallback.
	public static var weatherShared: UserDefaults {
		UserDefaults(suiteName: "group.com.apple.weather") ?? .standard
	}

	public func get<T>(for key: String) -> T? {
		object(forKey: key) as? T
	}

	public func set<T>(_ value: T, for key: String) {
		if let optionalValue = value as? OptionalUnwrappable {
			if let unwrapped = optionalValue.unwrappedOrNil {
				set(unwrapped, forKey: key)
			} else {
				removeObject(forKey: key)
			}
		} else {
			set(value as Any, forKey: key)
		}
	}

	public func commit() {
		synchronize()
	}

	// GUESS: bridges NSUserDefaultsDidChangeNotification to an NSKeyValueObservation lifetime token.
	public func registerUnitsConfigurationChanges(_ handler: @escaping () -> Void) -> NSKeyValueObservation? {
		let bridge = UnitsChangeBridge(defaults: self)
		return bridge.observe(\.token, options: [.new]) { _, _ in
			_ = bridge
			handler()
		}
	}
}

// MARK: - Sequence Extension

public extension Sequence {
	func first<T>(map transform: (Element) throws -> T?) rethrows -> T? {
		for element in self {
			if let mapped = try transform(element) {
				return mapped
			}
		}
		return nil
	}
}

// MARK: - Date Extensions

public extension Date {
	func wc_addDays(_ days: Int, calendar: Calendar) -> Date {
		calendar.date(byAdding: .day, value: days, to: self) ?? addingTimeInterval(Double(days) * 86_400)
	}

	func wc_addHours(_ hours: Int, calendar: Calendar) -> Date {
		calendar.date(byAdding: .hour, value: hours, to: self) ?? addingTimeInterval(Double(hours) * 3_600)
	}

	func wc_addMinutes(_ minutes: Int, calendar: Calendar) -> Date {
		calendar.date(byAdding: .minute, value: minutes, to: self) ?? addingTimeInterval(Double(minutes) * 60)
	}

	func wc_addSeconds(_ seconds: Int, calendar: Calendar) -> Date {
		calendar.date(byAdding: .second, value: seconds, to: self) ?? addingTimeInterval(Double(seconds))
	}

	func isWithinHour(of other: Date) -> Bool {
		let delta = abs(timeIntervalSince(other))
		return delta.isFinite && delta < 3_600
	}

	func hour(timeZone: TimeZone, formatStyle: Date.FormatStyle) -> Int {
		var calendar = formatStyle.calendar
		calendar.timeZone = timeZone
		return calendar.component(.hour, from: self)
	}

	func noon(timeZone: TimeZone) -> Date {
		var calendar = Calendar(identifier: .gregorian)
		calendar.timeZone = timeZone
		var comps = calendar.dateComponents([.year, .month, .day], from: self)
		comps.hour = 12
		comps.minute = 0
		comps.second = 0
		return calendar.date(from: comps) ?? self
	}

	func midnight(timeZone: TimeZone) -> Date {
		var calendar = Calendar(identifier: .gregorian)
		calendar.timeZone = timeZone
		return calendar.startOfDay(for: self)
	}
}

// MARK: - Locale.Language Extensions

public extension Locale.Language {
	var isUrdu: Bool {
		languageCode?.identifier.lowercased() == "ur"
	}

	var isHebrew: Bool {
		let code = languageCode?.identifier.lowercased()
		return code == "he" || code == "iw"
	}

	var isChinese: Bool {
		languageCode?.identifier.lowercased() == "zh"
	}

	// GUESS: scripts with tall/low glyphs (Thai, Arabic, Urdu, Devanagari, Vietnamese, etc.).
	var languageContainsLowCharacters: Bool {
		guard let code = languageCode?.identifier.lowercased() else { return false }
		return ["ar", "ur", "fa", "th", "hi", "bn", "ta", "te", "ml", "kn", "gu", "pa", "my", "km", "lo", "vi"].contains(code)
	}

	// GUESS: CJK and related locales prefer full temperature scale labels.
	var prefersFullTemperatureScale: Bool {
		guard let code = languageCode?.identifier.lowercased() else { return false }
		return ["zh", "ja", "ko"].contains(code)
	}

	// GUESS: languages preferring objective temperature terminology.
	var prefersObjectiveTemperatureTerminology: Bool {
		isChinese
	}

	// GUESS: scripts preferring bottom-aligned scale labels.
	var prefersBottomAlignedTemperatureScaleLabel: Bool {
		isChinese || languageCode?.identifier.lowercased() == "ja"
	}
}

// MARK: - DispatchQueue, CLLocationCoordinate2D & os.Logger Extensions

public extension DispatchQueue {
	static let geocode = DispatchQueue(label: "com.apple.weather.geocode", qos: .utility)
}

public extension CLLocationCoordinate2D {
	static let losAngeles = CLLocationCoordinate2D(latitude: 34.0522, longitude: -118.2437)
	static let tokyo = CLLocationCoordinate2D(latitude: 35.6762, longitude: 139.6503)
	static let london = CLLocationCoordinate2D(latitude: 51.5074, longitude: -0.1278)
	static let amsterdam = CLLocationCoordinate2D(latitude: 52.3676, longitude: 4.9041)
}

public extension os.Logger {
	static let activeUser = Logger(subsystem: "com.apple.weather.core", category: "ActiveUser")
	static let automation = Logger(subsystem: "com.apple.weather.core", category: "Automation")
	static let savedLocations = Logger(subsystem: "com.apple.weather.core", category: "SavedLocations")
	static let predictedLocations = Logger(subsystem: "com.apple.weather.core", category: "PredictedLocations")
	static let predictedLocationNotifications = Logger(subsystem: "com.apple.weather.core", category: "PredictedLocationNotifications")
	static let predictedLocationIntentDonations = Logger(subsystem: "com.apple.weather.core", category: "PredictedLocationIntentDonations")
	static let locale = Logger(subsystem: "com.apple.weather.core", category: "Locale")
	static let geocode = Logger(subsystem: "com.apple.weather.core", category: "Geocode")
	static let intents = Logger(subsystem: "com.apple.weather.core", category: "Intents")
	static let privacy = Logger(subsystem: "com.apple.weather.core", category: "Privacy")
	static let identity = Logger(subsystem: "com.apple.weather.core", category: "Identity")
}
