// SPDX-License-Identifier: GPL-3.0-or-later

import Foundation
import ObjectiveC

/// Tells about sessions until it is let go.
public final class SessionObserver {
	/// Stands for the observer in the manager, which may still know it when the observer is gone.
	final class Token { var isOver = false }
	let token = Token()
	private weak var manager: SessionManager?
	init(manager: SessionManager?) { self.manager = manager }

	/// Lives as long as the object.
	public func dispose(on object: AnyObject) {
		objc_setAssociatedObject(object, Unmanaged.passUnretained(self).toOpaque(), self, .OBJC_ASSOCIATION_RETAIN)
	}

	deinit {
		manager?.remove(token)
	}
}

/// For Objective-C code, which cannot use the generic methods of a tracker.
public final class BridgedTracker: NSObject {
	let tracker: Tracker
	init(tracker: Tracker) { self.tracker = tracker }
}

enum SubmitError: Error {
	case noSession, notTimed, notAllowed
	case missingData(String)
}

/// Knows the values of one part of an application. It asks the tracker that it was made from for what it does not know itself.
public final class Tracker {
	// The first tracker belongs to its manager, so it must not hold it.
	private weak var owner: SessionManager?
	private let heldManager: SessionManager?
	var manager: SessionManager? { heldManager ?? owner }
	private let parent: Tracker?
	private let name: String
	private let identifier: String?

	// Only on the queue of the manager.
	private struct Entry {
		let data: any DataEventType
		let traits: [DataEventTrait]
	}
	private struct Pending {
		let types: [any DataEventType.Type]
		let submit: () -> Void
	}
	private var stack: [Entry] = []
	private var startDates: [ObjectIdentifier: Date] = [:]
	private var restarts: [ObjectIdentifier: (Date) -> Void] = [:]
	private var pending: [Pending] = []

	init(manager: SessionManager, parent: Tracker?, name: String, identifier: String?) {
		owner = manager
		heldManager = parent == nil ? nil : manager
		self.parent = parent
		self.name = name
		self.identifier = identifier
		manager.perform { [weak self, weak manager] in if let self { manager?.add(self) } }
	}

	/// Now if this is the queue of the manager already, later otherwise.
	private func perform(_ body: @escaping (SessionManager) -> Void) {
		if let manager { manager.perform { body(manager) } }
	}

	/// The same for an event, which fails if the manager is gone.
	private func perform<Event>(_ completion: ((EventSubmitResult<Event>) -> Void)?, _ body: @escaping (SessionManager) -> Void) {
		if manager == nil { completion?(.failed(SubmitError.noSession)) } else { perform(body) }
	}

	public var bridgedTracker: BridgedTracker { BridgedTracker(tracker: self) }

	/// QUIRK: the names of the trackers from the first one to this, without their identifiers. Tier 2 (black-box), macOS 26.7.3,
	/// appanalytics_events.
	private var path: String {
		parent.map { $0.path + "/" + name } ?? name
	}

	public func chain(name: String, identifier: String?) -> Tracker {
		guard let manager else { return self }
		return Tracker(manager: manager, parent: self, name: name, identifier: identifier)
	}

	// MARK: Blocks

	/// Several steps with nothing in between.
	public func transaction(block: @escaping (AccessTracker) -> Void) { perform { [self] _ in block(AccessTracker(tracker: self)) } }

	/// Now, or when the next session starts.
	public func whenSession(block: @escaping (AccessTracker) -> Void) {
		perform { manager in manager.whenSession { block(AccessTracker(tracker: self)) } }
	}

	/// Now, or never.
	public func ifSession(block: @escaping (AccessTracker) -> Void) {
		perform { [self] manager in if manager.session != nil { block(AccessTracker(tracker: self)) } }
	}

	public func onSessionChange(block: @escaping (AccessTracker, SessionChange) -> Void) -> SessionObserver {
		let observer = SessionObserver(manager: manager), token = observer.token
		perform { [weak self] manager in
			manager.add(token) { change in if let self { block(AccessTracker(tracker: self), change) } }
		}
		return observer
	}

	// MARK: Data

	public func push<Value: DataEventType>(data: Value, traits: [DataEventTrait], file: String, line: Int) {
		perform { [self] manager in
			// What can never be read again goes. A value for one event leaves the lasting one below it.
			let keepsLasting = traits.contains(.onlyOnce) && !traits.contains(.unique)
			stack.removeAll { type(of: $0.data) == Value.self && (!keepsLasting || $0.traits.contains(.onlyOnce)) }
			stack.append(Entry(data: data, traits: traits))
			manager.forEachTracker { $0.submitPending() }
		}
	}

	public func clearStack<Value: DataEventType>(of type: Value.Type, includeParentTrackers: Bool) {
		perform { [self] manager in
			var tracker: Tracker? = self
			while let current = tracker {
				current.stack.removeAll { Swift.type(of: $0.data) == type }
				tracker = includeParentTrackers ? current.parent : nil
			}
		}
	}

	private func value(of type: Any.Type) -> (any DataEventType)? {
		var tracker: Tracker? = self
		while let current = tracker {
			if let entry = current.stack.last(where: { Swift.type(of: $0.data) == type }) { return entry.data }
			tracker = current.parent
		}
		return nil
	}

	private func dropUsed(_ types: [Any.Type]) {
		var tracker: Tracker? = self
		while let current = tracker {
			current.stack.removeAll { entry in entry.traits.contains(.onlyOnce) && types.contains { $0 == type(of: entry.data) } }
			tracker = current.parent
		}
	}

	// MARK: Groups

	public func enterGroup(groupName: String, contentType: ContentType?) { perform { manager in manager.enterGroup(groupName, contentType) } }
	func leaveGroup() { perform { manager in manager.leaveGroup() } }

	// MARK: Time

	/// Begins to measure how long an event takes.
	public func time<Event: EventType>(_ type: Event.Type, submitAndRestartWithSession: Bool) {
		perform { [self] manager in
			// QUIRK: an event that is being timed keeps its first start. Tier 2 (black-box), macOS 26.7.3, appanalytics_events.
			if startDates[ObjectIdentifier(type)] == nil { start(type, Date()) }
			restarts[ObjectIdentifier(type)] = submitAndRestartWithSession
				? { [unowned self] date in submitNow(type, onlyIfTimed: true, date: date, completion: nil) } : nil
		}
	}

	func start<Event: EventType>(_ type: Event.Type, _ date: Date) { perform { [self] _ in startDates[ObjectIdentifier(type)] = date } }

	func sessionWillEnd(_ date: Date) {
		pending = []
		for (id, submit) in restarts where startDates[id] != nil { submit(date) }
	}

	func sessionDidStart() {
		for id in restarts.keys where startDates[id] == nil { startDates[id] = Date() }
	}

	// MARK: Events

	public func submit<Event: EventType>(_ type: Event.Type, onlyIfTimed: Bool, completion: ((EventSubmitResult<Event>) -> Void)?) {
		perform(completion) { [self] _ in submitOrWait(type, onlyIfTimed: onlyIfTimed, completion: completion) }
	}

	/// QUIRK: with gracefulNoSessionEventSubmission, an event without a session waits for the next one. Tier 2 (black-box),
	/// macOS 26.7.3, appanalytics_events.
	func submitOrWait<Event: EventType>(_ type: Event.Type, onlyIfTimed: Bool, completion: ((EventSubmitResult<Event>) -> Void)?) {
		let submit = { [self] in submitNow(type, onlyIfTimed: onlyIfTimed, date: Date(), completion: completion) }
		perform(completion) { manager in
			if manager.configuration.options.contains(.gracefulNoSessionEventSubmission) { manager.whenSession(submit) } else { submit() }
		}
	}

	func submitDelayed<Event: EventType>(
		_ type: Event.Type, onlyIfTimed: Bool, awaiting types: [any DataEventType.Type], completion: ((EventSubmitResult<Event>) -> Void)?
	) {
		perform(completion) { [self] _ in
			pending.append(Pending(types: types) { [unowned self] in submitNow(type, onlyIfTimed: onlyIfTimed, date: Date(), completion: completion) })
			submitPending()
		}
	}

	func submitPending() {
		let ready = pending.filter { $0.types.allSatisfy { value(of: $0) != nil } }
		pending.removeAll { $0.types.allSatisfy { value(of: $0) != nil } }
		for one in ready { one.submit() }
	}

	/// Everything about an event happens on the queue, also for an AccessTracker that somebody kept.
	func submitNow<Event: EventType>(_ type: Event.Type, onlyIfTimed: Bool, date: Date, completion: ((EventSubmitResult<Event>) -> Void)?) {
		perform(completion) { [self] manager in
			do {
				let event = try make(type, manager, onlyIfTimed: onlyIfTimed, date: date)
				for processor in manager.processorManager.all { processor.process(processEvent: event) }
				completion?(.success(event))
			} catch { completion?(.failed(error)) }
		}
	}

	private func make<Event: EventType>(_ type: Event.Type, _ manager: SessionManager, onlyIfTimed: Bool, date: Date) throws -> ProcessEvent<Event> {
		guard let session = manager.session else { throw SubmitError.noSession }
		let startDate = startDates.removeValue(forKey: ObjectIdentifier(type))
		if onlyIfTimed, startDate == nil { throw SubmitError.notTimed }
		guard manager.isAllowed(tracking: type.requiresTrackingConsent, diagnostics: type.requiresDiagnosticsConsent) else { throw SubmitError.notAllowed }
		// QUIRK: neither samplingThreshold nor the denylist of the privacy validation stops an event here.
		// Tier 2 (black-box), macOS 26.7.3, appanalytics_events.
		let formatter = DataEventFormatter(
			granularity: type.timestampGranularity, jitter: manager.configuration.timestampConfigurationProvider.timestampJitter,
			durations: type.timeDurationGranularity)
		let name = String(describing: type)
		// Without a value for a required property, the event goes out without the property.
		let lenient = manager.configuration.options.contains(.gracefulEventCreation)
		var values: [String: Any] = [:], used: [Any.Type] = []
		for case (let label?, let property as any AnyEventProperty) in Mirror(reflecting: type.init()).children {
			// QUIRK: these two are there only if the event requires them. Tier 2 (black-box), macOS 26.7.3,
			// appanalytics_events.
			let value: (any DataEventType)? = switch property.valueType {
			case is EventData.Type where !property.isRequired, is TimedData.Type where !property.isRequired: nil
			case is EventData.Type:
				EventData(
					eventID: UUID().uuidString, eventTimestamp: date, eventPath: path, sessionID: session.identifier, appSessionID: manager.appSessionID)
			case is TimedData.Type: startDate.map { TimedData(startTimestamp: $0, endTimestamp: date) }
			default: self.value(of: property.valueType)
			}
			guard let value else {
				if property.isRequired, !lenient { throw SubmitError.missingData(label) }
				continue
			}
			// QUIRK: data that needs consent to tracking stays, the event decides about that. Tier 2 (black-box), macOS 26.7.3,
			// appanalytics_events.
			guard manager.isAllowed(tracking: false, diagnostics: Swift.type(of: value).requiresDiagnosticsConsent) else {
				if property.isRequired, !lenient { throw SubmitError.notAllowed }
				continue
			}
			values[label] = try value.toDict(dataEventFormatter: formatter)
			used.append(property.valueType)
		}
		dropUsed(used)
		return ProcessEvent(
			name: name, json: JSON(object: values), timestamp: date, groupName: manager.group?.name, groupContentType: manager.group?.contentType)
	}
}

/// A tracker within a block, where nothing else happens in between.
public final class AccessTracker {
	private let tracker: Tracker
	init(tracker: Tracker) { self.tracker = tracker }

	public var isDiagnosticSubmissionAllowed: Bool { tracker.manager?.isDiagnosticSubmissionAllowed ?? false }

	public func push<Value: DataEventType>(data: Value, traits: [DataEventTrait], file: String, line: Int) {
		tracker.push(data: data, traits: traits, file: file, line: line)
	}

	public func clearStack<Value: DataEventType>(of type: Value.Type, includeParentTrackers: Bool) {
		tracker.clearStack(of: type, includeParentTrackers: includeParentTrackers)
	}

	public func enterGroup(groupName: String) { tracker.enterGroup(groupName: groupName, contentType: nil) }
	public func leaveGroup() { tracker.leaveGroup() }

	public func time<Event: EventType>(_ type: Event.Type, submitAndRestartWithSession: Bool) {
		tracker.time(type, submitAndRestartWithSession: submitAndRestartWithSession)
	}

	public func explicitTime<Event: EventType>(_ type: Event.Type, startTime: Date) { tracker.start(type, startTime) }

	/// GUESS: nobody reads userInfo.
	public func submit<Event: EventType>(_ type: Event.Type, onlyIfTimed: Bool, userInfo: Any?, completion: ((EventSubmitResult<Event>) -> Void)?) {
		tracker.submitOrWait(type, onlyIfTimed: onlyIfTimed, completion: completion)
	}

	public func explicitSubmit<Event: EventType>(_ type: Event.Type, submitTime: Date, completion: ((EventSubmitResult<Event>) -> Void)?) {
		tracker.submitNow(type, onlyIfTimed: false, date: submitTime, completion: completion)
	}

	/// Waits until there is a value of each type.
	public func delayedSubmit<Event: EventType>(
		_ type: Event.Type, onlyIfTimed: Bool, awaiting: [any DataEventType.Type], completion: ((EventSubmitResult<Event>) -> Void)?
	) {
		tracker.submitDelayed(type, onlyIfTimed: onlyIfTimed, awaiting: awaiting, completion: completion)
	}
}
