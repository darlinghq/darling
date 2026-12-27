// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Dispatch
import Foundation

public struct EventSubscription<Payload> {
	let id = UUID()
}

// defaultScheduler is the only imported requirement; observe(on:_:) is our own.
public protocol EventEmitter: AnyObject {
	associatedtype Event
	static var defaultScheduler: TaskScheduler { get }
	func observe(on scheduler: TaskScheduler, _ handler: @escaping (Event) -> Void) -> EventSubscription<Event>
}

extension EventEmitter {
	/// Calls the method while the target lives. The event does not retain the target.
	public func addObserver<Target: AnyObject>(
		on scheduler: TaskScheduler, target: Target, method: @escaping (Target) -> (Event) -> Void
	) -> EventSubscription<Event> {
		observe(on: scheduler) { [weak target] event in
			if let target = target {
				method(target)(event)
			}
		}
	}
}

final class Observers<Payload> {
	private let lock = NSLock()
	private var observers: [(id: UUID, scheduler: TaskScheduler, handler: (Payload) -> Void)] = []

	func add(on scheduler: TaskScheduler, _ handler: @escaping (Payload) -> Void) -> EventSubscription<Payload> {
		let subscription = EventSubscription<Payload>()
		lock.lock()
		observers.append((subscription.id, scheduler, handler))
		lock.unlock()
		return subscription
	}

	func remove(_ subscription: EventSubscription<Payload>) {
		lock.lock()
		observers.removeAll { $0.id == subscription.id }
		lock.unlock()
	}

	func current() -> [(id: UUID, scheduler: TaskScheduler, handler: (Payload) -> Void)] {
		lock.lock()
		defer { lock.unlock() }
		return observers
	}
}

/// Calls its observers before post(_:) returns, whatever scheduler they named.
public final class SyncEvent<Payload>: EventEmitter {
	private let observers = Observers<Payload>()

	public init() {}

	public static var defaultScheduler: TaskScheduler { DispatchQueue.main }

	public func observe(on scheduler: TaskScheduler, _ handler: @escaping (Payload) -> Void) -> EventSubscription<Payload> {
		observers.add(on: scheduler, handler)
	}

	public func post(_ event: Payload) {
		observers.current().forEach { $0.handler(event) }
	}

	public func removeObserver(_ subscription: EventSubscription<Payload>) {
		observers.remove(subscription)
	}
}

/// Calls each observer on the scheduler it named.
public final class AsyncEvent<Payload>: EventEmitter {
	private let observers = Observers<Payload>()

	init() {}

	public static var defaultScheduler: TaskScheduler { DispatchQueue.main }

	public func observe(on scheduler: TaskScheduler, _ handler: @escaping (Payload) -> Void) -> EventSubscription<Payload> {
		observers.add(on: scheduler, handler)
	}

	func post(_ event: Payload) {
		for observer in observers.current() {
			observer.scheduler.schedule { observer.handler(event) }
		}
	}

	public func removeObserver(_ subscription: EventSubscription<Payload>) {
		observers.remove(subscription)
	}
}
