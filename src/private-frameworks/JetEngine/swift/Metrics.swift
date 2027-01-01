// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

// Events are built and, at most, kept in memory. Nothing is sent anywhere.

/// The fields of one event.
public struct MetricsData {
	let fields: [String: Any]

	// No imported name makes one: this is for the frameworks that give the app its events.
	public init(fields: [String: Any]) {
		self.fields = fields
	}
}

public struct LintedMetricsEvent {
	public let fields: [String: Any]
}

public struct MetricsFieldsContext {
	public struct Property<Value> {
		let name: String

		public init(name: String) {
			self.name = name
		}
	}

	private(set) var values: [String: Any] = [:]

	public init() {}

	public mutating func addValue<Value>(_ value: Value, forProperty property: Property<Value>) {
		values[property.name] = value
	}

	public func addingValue<Value>(_ value: Value, forProperty property: Property<Value>) -> MetricsFieldsContext {
		var context = self
		context.addValue(value, forProperty: property)
		return context
	}
}

public struct MetricsFieldInclusionRequest: Hashable {
	let name: String

	public init(name: String) {
		self.name = name
	}

	public static var pageFields: MetricsFieldInclusionRequest {
		MetricsFieldInclusionRequest(name: "pageFields")
	}
}

public struct MetricsFieldExclusionRequest: Hashable {
	let name: String

	public init(name: String) {
		self.name = name
	}
}

public protocol MetricsFieldsProvider {}
public protocol MetricsFieldsBuilder {}
public protocol MetricsEventLinter {}

// The app's imports name no requirement of this protocol; record(_:topic:) is our own.
public protocol MetricsEventRecorder {
	func record(_ event: LintedMetricsEvent, topic: String?)
}

/// Providers add fields when something asks for them by request; nothing here asks, so none is kept.
public struct MetricsFieldsAggregator {
	public init() {}

	public func addOptInProvider(_ provider: MetricsFieldsProvider, forRequest request: MetricsFieldInclusionRequest) {}

	public func addOptOutProvider(_ provider: MetricsFieldsProvider, forRequest request: MetricsFieldExclusionRequest) {}
}

public struct MetricsPipeline {
	public let aggregator: MetricsFieldsAggregator
	public let linter: MetricsEventLinter
	public let recorder: MetricsEventRecorder

	public init(
		builderType: MetricsFieldsBuilder.Type, aggregator: MetricsFieldsAggregator, linter: MetricsEventLinter,
		recorder: MetricsEventRecorder
	) {
		self.aggregator = aggregator
		self.linter = linter
		self.recorder = recorder
	}

	/// The event has the data's fields and the context's values; the data wins where both name a field.
	public func process(_ data: MetricsData, using context: MetricsFieldsContext) -> Promise<LintedMetricsEvent> {
		let event = LintedMetricsEvent(fields: context.values.merging(data.fields) { $1 })
		recorder.record(event, topic: nil)
		return Promise(value: event)
	}
}

/// Keeps the newest events, up to the size given.
public final class InMemoryMetricsEventRecorder: MetricsEventRecorder {
	public typealias Record = (topic: String?, event: LintedMetricsEvent)

	private let historySize: Int
	private let lock = NSLock()
	private var records: [Record] = []
	public let onEventRecorded = AsyncEvent<(topic: String?, event: LintedMetricsEvent)>()

	public init(historySize: Int) {
		self.historySize = historySize
	}

	public var eventsSnapshot: [(topic: String?, event: LintedMetricsEvent)] {
		lock.lock()
		defer { lock.unlock() }
		return records
	}

	public func record(_ event: LintedMetricsEvent, topic: String?) {
		lock.lock()
		records.append((topic, event))
		records.removeFirst(max(0, records.count - max(0, historySize)))
		lock.unlock()
		onEventRecorded.post((topic, event))
	}
}
