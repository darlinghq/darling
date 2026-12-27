// SPDX-License-Identifier: GPL-3.0-or-later

import Foundation

/// Any event that is ready to be handed on. GUESS: the names of the requirements.
public protocol ProcessEventType {
	var name: String { get }
	var json: JSON { get }
	var groupName: String? { get }
	var groupContentType: ContentType? { get }
}

/// An event with all of its values.
public struct ProcessEvent<Event: EventType>: ProcessEventType {
	public let name: String
	public let json: JSON
	public let nonJitteredEventTimestamp: Date
	public let groupName: String?
	public let groupContentType: ContentType?

	init(name: String, json: JSON, timestamp: Date, groupName: String?, groupContentType: ContentType?) {
		self.name = name
		self.json = json
		nonJitteredEventTimestamp = timestamp
		self.groupName = groupName
		self.groupContentType = groupContentType
	}

	public init(name: String, json: JSON, groupName: String?, groupContentType: ContentType?) {
		self.init(name: name, json: json, timestamp: Date(), groupName: groupName, groupContentType: groupContentType)
	}

	public init(name: String, json: JSON, groupName: String?) { self.init(name: name, json: json, groupName: groupName, groupContentType: nil) }
}

/// Gets the events and hears about sessions and groups.
public protocol EventProcessorType: AnyObject {
	func didStartSession(_ session: Session)
	func didUpdateSession(_ session: Session)
	func didUpdateSession(_ session: Session, submitEventQueues: Bool)
	func didEndSession(_ session: Session, endDate: Date)
	func didEnterGroup(_ group: Group)
	func didLeaveGroup(_ group: Group)
	func resumeBackgroundProcessing(forIdentifier identifier: String, completion: @escaping () -> Void) -> Bool
	func process<Event: EventType>(processEvent: ProcessEvent<Event>)
}

extension EventProcessorType {
	public func didStartSession(_ session: Session) {}
	public func didUpdateSession(_ session: Session) {}
	public func didUpdateSession(_ session: Session, submitEventQueues: Bool) {}
	public func didEndSession(_ session: Session, endDate: Date) {}
	public func didEnterGroup(_ group: Group) {}
	public func didLeaveGroup(_ group: Group) {}
	public func resumeBackgroundProcessing(forIdentifier identifier: String, completion: @escaping () -> Void) -> Bool { false }
}

public final class ProcessorManager {
	private let lock = NSLock()
	private var processors: [any EventProcessorType] = []

	public func add(eventProcessor: any EventProcessorType) {
		lock.lock()
		processors.append(eventProcessor)
		lock.unlock()
	}

	var all: [any EventProcessorType] {
		lock.lock()
		defer { lock.unlock() }
		return processors
	}
}

/// Makes its processors when they are needed for the first time.
public final class LazyEventProcessor: EventProcessorType {
	private let lock = NSRecursiveLock()
	private var provider: (() -> [any EventProcessorType])?
	private var processors: [any EventProcessorType] = []

	public init(underlyingProcessorProvider: @escaping () -> [any EventProcessorType]) { provider = underlyingProcessorProvider }

	public func resolve() { _ = all }

	private var all: [any EventProcessorType] {
		lock.lock()
		defer { lock.unlock() }
		if let make = provider {
			provider = nil
			processors = make()
		}
		return processors
	}

	public func didStartSession(_ session: Session) { for processor in all { processor.didStartSession(session) } }
	public func didUpdateSession(_ session: Session) { for processor in all { processor.didUpdateSession(session) } }
	public func didUpdateSession(_ session: Session, submitEventQueues: Bool) {
		for processor in all { processor.didUpdateSession(session, submitEventQueues: submitEventQueues) }
	}
	public func didEndSession(_ session: Session, endDate: Date) { for processor in all { processor.didEndSession(session, endDate: endDate) } }
	public func didEnterGroup(_ group: Group) { for processor in all { processor.didEnterGroup(group) } }
	public func didLeaveGroup(_ group: Group) { for processor in all { processor.didLeaveGroup(group) } }
	public func resumeBackgroundProcessing(forIdentifier identifier: String, completion: @escaping () -> Void) -> Bool {
		all.contains { $0.resumeBackgroundProcessing(forIdentifier: identifier, completion: completion) }
	}
	public func process<Event: EventType>(processEvent: ProcessEvent<Event>) { for processor in all { processor.process(processEvent: processEvent) } }
}

public enum LoggingEventProcessorFormat {
	case `default`
	case json(options: JSONSerialization.WritingOptions)
}

/// Writes the events to the log.
public final class LoggingEventProcessor: EventProcessorType {
	private let logFormat: LoggingEventProcessorFormat
	public init(logFormat: LoggingEventProcessorFormat) { self.logFormat = logFormat }

	public func process<Event: EventType>(processEvent: ProcessEvent<Event>) {
		switch logFormat {
		case .default: NSLog("%@", "Event \(processEvent.name)")
		case .json(let options):
			let text = (try? processEvent.json.toData(options: options)).map { String(decoding: $0, as: UTF8.self) } ?? ""
			NSLog("%@", "Event \(processEvent.name) \(text)")
		}
	}
}

/// On macOS, this sends events to a server. Here they are dropped: Darling sends nobody's usage data anywhere.
public final class UploadBatchEventProcessor: EventProcessorType {
	private let client: Client, endpoint: any EndpointType, contentType: ContentType, config: UploadBatchEventConfig

	public init(client: Client, endpoint: any EndpointType, contentType: ContentType, config: UploadBatchEventConfig) {
		self.client = client
		self.endpoint = endpoint
		self.contentType = contentType
		self.config = config
	}

	public func process<Event: EventType>(processEvent: ProcessEvent<Event>) {}
}

/// Sends what an earlier run of the application left behind. As nothing is kept, there is never anything to repair or to send.
public class FlushManager {
	private let appSessionManager: AppSessionManager

	public init(
		appSessionManager: AppSessionManager, client: Client, endpoint: any EndpointType, contentType: ContentType, config: UploadBatchEventConfig,
		clientFactory: any UploadClientFactory
	) {
		self.appSessionManager = appSessionManager
	}

	public func repairThenFlush(repair: @escaping (Batch) throws -> [any ProcessEventType], completion: (() -> Void)?) {
		if let completion { DispatchQueue.global().async(execute: completion) }
	}
}
