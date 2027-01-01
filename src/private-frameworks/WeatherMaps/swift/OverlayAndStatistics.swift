// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import CoreGraphics
import Foundation
import UIKit
import WeatherCore

public enum WeatherMapPurpose: Equatable, Hashable, Sendable {
	case none
	case interactive(identifier: String)
	case snapshot(identifier: String)
}

// GUESS: the raw type and the raw values.
public enum WeatherMapPrecipitationOverlayKind: UInt8, Equatable, Hashable, Codable, Sendable {
	case auto = 0
	case radar = 1
	case forecast = 2

	public static func == (
		lhs: WeatherMapPrecipitationOverlayKind,
		rhs: WeatherMapPrecipitationOverlayKind
	) -> Bool {
		lhs.rawValue == rhs.rawValue
	}
}

public enum WeatherMapOverlayKind: Equatable, Hashable, Codable, CustomStringConvertible, Sendable {
	case precipitation(WeatherMapPrecipitationOverlayKind)
	case temperature
	case airQuality
	case wind

	// GUESS: the strings.
	public var description: String {
		switch self {
		case .precipitation(.auto): return "precipitation.auto"
		case .precipitation(.radar): return "precipitation.radar"
		case .precipitation(.forecast): return "precipitation.forecast"
		case .temperature: return "temperature"
		case .airQuality: return "airQuality"
		case .wind: return "wind"
		}
	}

	public static func == (lhs: WeatherMapOverlayKind, rhs: WeatherMapOverlayKind) -> Bool {
		switch (lhs, rhs) {
		case (.precipitation(let a), .precipitation(let b)): return a == b
		case (.temperature, .temperature): return true
		case (.airQuality, .airQuality): return true
		case (.wind, .wind): return true
		default: return false
		}
	}

	// GUESS: the wire format: a tag 0-3, then for precipitation its raw value. A failed read consumes nothing.
	public func write(to data: inout Data) throws {
		switch self {
		case .precipitation(let sub):
			data.append(0)
			data.append(sub.rawValue)
		case .temperature:
			data.append(1)
		case .airQuality:
			data.append(2)
		case .wind:
			data.append(3)
		}
	}

	public static func read(from data: inout Data) throws -> WeatherMapOverlayKind {
		guard !data.isEmpty else {
			throw CocoaError(.coderReadCorrupt)
		}
		let first = data.startIndex
		let tag = data[first]
		switch tag {
		case 0:
			let second = data.index(after: first)
			guard second < data.endIndex,
			      let sub = WeatherMapPrecipitationOverlayKind(rawValue: data[second])
			else {
				throw CocoaError(.coderReadCorrupt)
			}
			data.removeFirst(2)
			return .precipitation(sub)
		case 1:
			data.removeFirst(1)
			return .temperature
		case 2:
			data.removeFirst(1)
			return .airQuality
		case 3:
			data.removeFirst(1)
			return .wind
		default:
			throw CocoaError(.coderReadCorrupt)
		}
	}
}

// GUESS: the colours.
public enum WeatherMapBackground {
	public static func backgroundColor(for overlayKind: WeatherMapOverlayKind) -> UIColor {
		switch overlayKind {
		case .precipitation:
			return UIColor(red: 0.10, green: 0.16, blue: 0.25, alpha: 1.0)
		case .temperature:
			return UIColor(red: 0.16, green: 0.18, blue: 0.22, alpha: 1.0)
		case .airQuality:
			return UIColor(red: 0.14, green: 0.19, blue: 0.20, alpha: 1.0)
		case .wind:
			return UIColor(red: 0.11, green: 0.15, blue: 0.21, alpha: 1.0)
		}
	}
}

public enum WeatherMapDisplayMode: Equatable, Hashable, Sendable {
	public enum SnapshotTransition: Equatable, Hashable, Sendable {
		case animated(duration: CGFloat)
	}

	public enum SnapshotSizingBehavior: Equatable, Hashable, Sendable {
		case autoSizing
	}

	case interactive(transition: SnapshotTransition)
	case snapshot(SnapshotSizingBehavior, CGFloat)
}

public struct WeatherMapStallStatistics: Equatable, Hashable, Sendable {
	public let tasksStalled: Int
	public let activeTasksCount: Int
	public let avgStalledTimeMs: Int

	// Ours: no application imports this initializer.
	public init(tasksStalled: Int = 0, activeTasksCount: Int = 0, avgStalledTimeMs: Int = 0) {
		self.tasksStalled = tasksStalled
		self.activeTasksCount = activeTasksCount
		self.avgStalledTimeMs = avgStalledTimeMs
	}

	// GUESS: the text.
	public func description() -> String {
		"WeatherMapStallStatistics(tasksStalled: \(tasksStalled), activeTasksCount: \(activeTasksCount), avgStalledTimeMs: \(avgStalledTimeMs))"
	}
}

public struct WeatherMapSessionStatistics: Equatable, Hashable, Sendable {
	public struct RequestCounters: Equatable, Hashable, Sendable {
		public let requests: Int

		// Ours: the public initializers of the counters and of the session are not imported.
		public init(requests: Int = 0) {
			self.requests = requests
		}
	}

	public struct ResponseCounters: Equatable, Hashable, Sendable {
		public let error: Int
		public let success: Int
		public let cancelled: Int

		public init(error: Int = 0, success: Int = 0, cancelled: Int = 0) {
			self.error = error
			self.success = success
			self.cancelled = cancelled
		}
	}

	public struct Timing: Equatable, Hashable, Sendable {
		public let avgResponseTimeMs: Int

		public init(avgResponseTimeMs: Int = 0) {
			self.avgResponseTimeMs = avgResponseTimeMs
		}
	}

	public let requestCounters: RequestCounters
	public let responseCounters: ResponseCounters
	public let timing: Timing

	public init(
		requestCounters: RequestCounters = RequestCounters(),
		responseCounters: ResponseCounters = ResponseCounters(),
		timing: Timing = Timing()
	) {
		self.requestCounters = requestCounters
		self.responseCounters = responseCounters
		self.timing = timing
	}

	// GUESS: the text.
	public func description() -> String {
		"WeatherMapSessionStatistics(requests: \(requestCounters.requests), success: \(responseCounters.success), error: \(responseCounters.error), cancelled: \(responseCounters.cancelled), avgResponseTimeMs: \(timing.avgResponseTimeMs))"
	}
}

public enum RainExpectation: Equatable, Hashable, Sendable {
	case now
	case nextHour

	public static func == (lhs: RainExpectation, rhs: RainExpectation) -> Bool {
		switch (lhs, rhs) {
		case (.now, .now): return true
		case (.nextHour, .nextHour): return true
		default: return false
		}
	}
}

public struct WeatherMapPerformanceTestConditions: Equatable, Sendable {
	public let location: WeatherCore.Location?
	public let zoomLevel: CGFloat?

	public init(location: WeatherCore.Location?, zoomLevel: CGFloat?) {
		self.location = location
		self.zoomLevel = zoomLevel
	}

	// GUESS: nil keeps the current value.
	public func with(
		location: WeatherCore.Location?,
		zoomLevel: CGFloat?
	) -> WeatherMapPerformanceTestConditions {
		WeatherMapPerformanceTestConditions(
			location: location ?? self.location,
			zoomLevel: zoomLevel ?? self.zoomLevel
		)
	}
}
