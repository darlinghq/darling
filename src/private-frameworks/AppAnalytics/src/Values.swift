// SPDX-License-Identifier: GPL-3.0-or-later

import Foundation

/// When collected events are handed on.
public struct FlushEvents: OptionSet, Sendable {
	public let rawValue: Int
	public init(rawValue: Int) { self.rawValue = rawValue }
	public static var didStartSession: FlushEvents { FlushEvents(rawValue: 1) }
	public static var didEndSession: FlushEvents { FlushEvents(rawValue: 2) }
	public static var didLeaveGroup: FlushEvents { FlushEvents(rawValue: 4) }
}

public final class FlushProcessor {
	let flushEvents: FlushEvents
	let flushInterval: Double
	public init(flushEvents: FlushEvents, flushInterval: Double) {
		self.flushEvents = flushEvents
		self.flushInterval = flushInterval
	}
}

public struct SyncRequirements: OptionSet, Sendable {
	public let rawValue: Int
	public init(rawValue: Int) { self.rawValue = rawValue }
	public static var trackingConsent: SyncRequirements { SyncRequirements(rawValue: 1) }
}

/// Dates in events are cut to this. No other case is known.
public enum TimestampGranularity: Sendable {
	case hour
	var seconds: Double { 3600 }
}

public struct TimeDurationGranularity: Sendable {
	let perSecond: Double
	public static var seconds: TimeDurationGranularity { TimeDurationGranularity(perSecond: 1) }
	public static var milliseconds: TimeDurationGranularity { TimeDurationGranularity(perSecond: 1000) }
}

/// Decides how dates are written. GUESS: the name of the requirement.
public protocol TimestampConfigurationProviderType {
	var timestampJitter: Double { get }
}

/// GUESS: the values are the smallest and the largest shift of a date, in seconds.
public enum TimestampJitter: TimestampConfigurationProviderType, Sendable {
	case enabled(Double, Double)
	case disabled
	public var timestampJitter: Double {
		switch self {
		case .enabled(let a, let b): (a - b).isFinite ? Double.random(in: min(a, b)...max(a, b)) : 0
		case .disabled: 0
		}
	}
}

public struct TimePrivacyConfiguration: Sendable {
	public static var `default`: TimePrivacyConfiguration { TimePrivacyConfiguration() }
}

/// Something that must not be in an event.
public struct DenylistDescriptor: Hashable, Sendable {
	let value: String
	public init(value: String) { self.value = value }
}

public enum PrivacyValidation: Sendable {
	case enabled(denylistDescriptors: Set<DenylistDescriptor>)
	case disabled // GUESS: the name.
	public var isEnabled: Bool { if case .enabled = self { true } else { false } }
	public var denylistDescriptors: Set<DenylistDescriptor> { if case .enabled(let all) = self { all } else { [] } }
}

public protocol PrivacyValidationProviderType: AnyObject {
	var privacyValidation: PrivacyValidation { get }
}

public enum DiagnosticsConsentStatus: Sendable {
	case allowed
	case disallowed
}

public struct DiagnosticsConsentProvider: Sendable {
	private let current: @Sendable () -> DiagnosticsConsentStatus
	/// Darling has no setting for this, and nobody was asked, so the answer is no.
	public static var `default`: DiagnosticsConsentProvider { DiagnosticsConsentProvider(current: { .disallowed }) }
	public static func custom(_ status: @escaping @Sendable () -> DiagnosticsConsentStatus) -> DiagnosticsConsentProvider {
		DiagnosticsConsentProvider(current: status)
	}
	public var status: DiagnosticsConsentStatus { current() }
}

public struct SummaryEventConfiguration: Sendable {
	let isEnabled: Bool
	public static var defaultCadence: SummaryEventConfiguration { SummaryEventConfiguration(isEnabled: true) }
	public static var disabled: SummaryEventConfiguration { SummaryEventConfiguration(isEnabled: false) }
}

/// The format of a batch. GUESS: the only case; applications pass nothing else than nil or a value they were given.
public enum ContentType: Sendable {
	case json
}

public final class Client: NSObject {
	public let identifier: String
	let name: String
	public let version: String
	public let buildNumber: String

	public init(identifier: String, name: String, version: String, buildNumber: String) {
		self.identifier = identifier
		self.name = name
		self.version = version
		self.buildNumber = buildNumber
	}

	public convenience init(bundle: Bundle) {
		func value(_ key: String) -> String { bundle.object(forInfoDictionaryKey: key) as? String ?? "" }
		self.init(
			identifier: bundle.bundleIdentifier ?? "", name: value("CFBundleName"), version: value("CFBundleShortVersionString"),
			buildNumber: value("CFBundleVersion"))
	}
}

/// Where events would go.
@objc public protocol EndpointType {}

public final class Endpoint: NSObject, EndpointType {
	let url: URL
	let name: String
	let sharedContainerIdentifier: String?
	public init(url: URL, name: String, sharedContainerIdentifier: String?) {
		self.url = url
		self.name = name
		self.sharedContainerIdentifier = sharedContainerIdentifier
	}
}

public protocol UploadClientFactory {}

public final class URLSessionUploadClientFactory: UploadClientFactory {
	public init() {}
}

public final class UploadBatchEventConfig: NSObject {
	let debuggingEnabled: Bool, transparencyLoggingEnabled: Bool
	init(debuggingEnabled: Bool, transparencyLoggingEnabled: Bool) {
		self.debuggingEnabled = debuggingEnabled
		self.transparencyLoggingEnabled = transparencyLoggingEnabled
	}
	public static var `default`: UploadBatchEventConfig { UploadBatchEventConfig(debuggingEnabled: false, transparencyLoggingEnabled: false) }
	public func with(debuggingEnabled: Bool) -> UploadBatchEventConfig {
		UploadBatchEventConfig(debuggingEnabled: debuggingEnabled, transparencyLoggingEnabled: transparencyLoggingEnabled)
	}
	public func with(transparencyLoggingEnabled: Bool) -> UploadBatchEventConfig {
		UploadBatchEventConfig(debuggingEnabled: debuggingEnabled, transparencyLoggingEnabled: transparencyLoggingEnabled)
	}
}

@globalActor public final actor AnalyticsActor {
	public static let shared = AnalyticsActor()
}
