// SPDX-License-Identifier: GPL-3.0-or-later

import Foundation

func invalid(_ value: Any, _ why: String) -> Error { EncodingError.invalidValue(value, EncodingError.Context(codingPath: [], debugDescription: why)) }

/// Fails where Int64() would stop the program: not a number, or too large.
func wholeNumber(_ value: Double) throws -> Int64 {
	guard let number = Int64(exactly: value.rounded()) else { throw invalid(value, "no whole number") }
	return number
}

/// How the values of an event are written.
public struct DataEventFormatter: Sendable {
	let granularity: TimestampGranularity
	let jitter: Double
	var durations = TimeDurationGranularity.seconds

	/// QUIRK: dates are whole milliseconds since 1970, rounded to the nearest unit. Tier 2 (black-box), macOS 26.7.3,
	/// appanalytics_events. GUESS: they are shifted after that.
	func milliseconds(_ date: Date) throws -> Int64 {
		let seconds = (date.timeIntervalSince1970 / granularity.seconds).rounded() * granularity.seconds + jitter
		return try wholeNumber(seconds * 1000)
	}
}

/// A part of an event, such as what an article is or which version an application has.
public protocol DataEventType: Decodable, Encodable {
	static var requiresTrackingConsent: Bool { get }
	static var requiresDiagnosticsConsent: Bool { get }
	func toDict(dataEventFormatter: DataEventFormatter) throws -> [String: Any]
	func toDict(timestampGranularity: TimestampGranularity) throws -> [String: Any]
	func toDict(timestampConfiguration: (granularity: TimestampGranularity, jitter: Double)) throws -> [String: Any]
}

extension DataEventType {
	public static var requiresTrackingConsent: Bool { true }
	public static var requiresDiagnosticsConsent: Bool { false }

	public func toDict(dataEventFormatter: DataEventFormatter) throws -> [String: Any] {
		let encoder = JSONEncoder()
		encoder.dateEncodingStrategy = .custom { date, encoder in
			var container = encoder.singleValueContainer()
			try container.encode(dataEventFormatter.milliseconds(date))
		}
		return try JSONSerialization.jsonObject(with: encoder.encode(self)) as? [String: Any] ?? [:]
	}

	public func toDict(timestampGranularity: TimestampGranularity) throws -> [String: Any] {
		try toDict(timestampConfiguration: (granularity: timestampGranularity, jitter: 0))
	}

	public func toDict(timestampConfiguration: (granularity: TimestampGranularity, jitter: Double)) throws -> [String: Any] {
		try toDict(dataEventFormatter: DataEventFormatter(granularity: timestampConfiguration.granularity, jitter: timestampConfiguration.jitter))
	}
}

/// GUESS: a unique value replaces an older one of its type in the same tracker, and one with onlyOnce is used for one event.
public enum DataEventTrait: Sendable {
	case unique
	case onlyOnce
}

/// Stands in an event for a value that the trackers know. The name of the property is the key in the event.
public enum EventProperty<Value: Codable>: Sendable {
	case required
	case optional
}

protocol AnyEventProperty {
	var isRequired: Bool { get }
	var valueType: Any.Type { get }
}

extension EventProperty: AnyEventProperty {
	var isRequired: Bool { if case .required = self { true } else { false } }
	var valueType: Any.Type { Value.self }
}

public enum SessionGroup: Sendable {
	case `default`
}

/// Something that happens in an application. Its stored properties of type EventProperty say which values belong to it.
public protocol EventType {
	static var sessionGroup: SessionGroup { get }
	static var samplingThreshold: Int? { get }
	static var timestampGranularity: TimestampGranularity { get }
	static var requiresTrackingConsent: Bool { get }
	static var timeDurationGranularity: TimeDurationGranularity { get }
	static var requiresDiagnosticsConsent: Bool { get }
	init()
}

extension EventType {
	public static var requiresTrackingConsent: Bool { true }
}

/// GUESS: the names of the cases.
public enum EventSubmitResult<Event: EventType> {
	case success(ProcessEvent<Event>)
	case failed(any Error)
}

/// A value under a key of its own, for all events of a session.
public struct SessionData<Value: DataEventType> {
	let key: String
	let data: Value
	public init(key: String, data: Value) {
		self.key = key
		self.data = data
	}
}

public enum AppAnalyticsDevicePlatform: String, Codable, Sendable {
	case iOS, macOS, iPadOS, visionOS, unknown
}

public struct AppAnalyticsDeviceData: DataEventType {
	let devicePlatform: AppAnalyticsDevicePlatform
	let osVersion: String
	public init(devicePlatform: AppAnalyticsDevicePlatform, osVersion: String) {
		self.devicePlatform = devicePlatform
		self.osVersion = osVersion
	}
}

public struct AppAnalyticsLocaleData: DataEventType {
	let countryCode: String
	let productType: String
	public init(countryCode: String, productType: String) {
		self.countryCode = countryCode
		self.productType = productType
	}
}

public struct AppAnalyticsAppData: DataEventType {
	let appVersion: String
	public init(appVersion: String) { self.appVersion = appVersion }
}

/// What the framework itself knows about each event.
public struct EventData: DataEventType {
	let eventID: String
	public let eventTimestamp: Date
	let eventPath: String
	let sessionID: String
	let appSessionID: String?
	public init(eventID: String, eventTimestamp: Date, eventPath: String, sessionID: String, appSessionID: String?) {
		self.eventID = eventID
		self.eventTimestamp = eventTimestamp
		self.eventPath = eventPath
		self.sessionID = sessionID
		self.appSessionID = appSessionID
	}
}

/// The start and the end of an event that takes time.
public struct TimedData: DataEventType {
	let startTimestamp: Date
	public let endTimestamp: Date
	let duration: Double
	public init(startTimestamp: Date, endTimestamp: Date) {
		self.startTimestamp = startTimestamp
		self.endTimestamp = endTimestamp
		duration = endTimestamp.timeIntervalSince(startTimestamp)
	}

	/// The duration comes from the exact dates, in milliseconds, rounded to the unit that the event asks for.
	public func toDict(dataEventFormatter: DataEventFormatter) throws -> [String: Any] {
		[
			"startTimestamp": try dataEventFormatter.milliseconds(startTimestamp), "endTimestamp": try dataEventFormatter.milliseconds(endTimestamp),
			"duration": try wholeNumber((duration * dataEventFormatter.durations.perSecond).rounded() * 1000 / dataEventFormatter.durations.perSecond),
		]
	}
}

open class JSON: NSObject {
	let object: Any
	init(object: Any) { self.object = object }
	public init?(_ data: Data) {
		guard let object = try? JSONSerialization.jsonObject(with: data) else { return nil }
		self.object = object
	}
	open func toData(options: NSJSONWritingOptions) throws -> Data {
		// An application can write its data itself. For anything but JSON, the serialization raises an Objective-C exception.
		guard JSONSerialization.isValidJSONObject(object) else { throw invalid(object, "no JSON") }
		return try JSONSerialization.data(withJSONObject: object, options: options)
	}
}

/// Events that belong together, on their way out.
public struct Batch {
	public let contentType: ContentType
	public let sessionData: [String: Any]
	public let sessionStartDate: Date?
	public let events: [[String: Any]]
	public let groupName: String?
}

/// An event as it is written, read back.
public struct BatchEvent: Decodable {
	public struct Event: Decodable {
		public let eventData: EventData?
	}
	public struct Metadata: Decodable {
		public let name: String
	}
	public struct PrivateMetadata: Decodable {
		public let nonJitteredEventTimestamp: Int64
	}
	public let data: Event
	public let metadata: Metadata
	public let privateMetadata: PrivateMetadata?
}
