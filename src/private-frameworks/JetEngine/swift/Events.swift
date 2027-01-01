// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Dispatch
import Foundation

public struct EventSubscription<Payload> {
	let id = UUID()
}

// defaultScheduler is the only imported requirement; observe(on:while:_:) is our own.
public protocol EventEmitter: AnyObject {
	associatedtype Event
	static var defaultScheduler: TaskScheduler { get }
	func observe(on scheduler: TaskScheduler, while target: AnyObject?, _ handler: @escaping (Event) -> Void) -> EventSubscription<Event>
}

extension EventEmitter {
	public func observe(on scheduler: TaskScheduler, _ handler: @escaping (Event) -> Void) -> EventSubscription<Event> {
		observe(on: scheduler, while: nil, handler)
	}

	/// Calls the method while the target lives. The event does not retain the target.
	public func addObserver<Target: AnyObject>(
		on scheduler: TaskScheduler, target: Target, method: @escaping (Target) -> (Event) -> Void
	) -> EventSubscription<Event> {
		observe(on: scheduler, while: target) { [weak target] event in
			if let target = target {
				method(target)(event)
			}
		}
	}
}

struct Observer<Payload> {
	let id: UUID
	let scheduler: TaskScheduler
	let isTracked: Bool
	weak var target: AnyObject?
	let handler: (Payload) -> Void

	var isDead: Bool { isTracked && target == nil }
}

/// The observers of one event. The entry of a target that is gone is dropped at the next change or post.
final class Observers<Payload> {
	private let lock = NSLock()
	private var observers: [Observer<Payload>] = []

	func add(on scheduler: TaskScheduler, while target: AnyObject?, _ handler: @escaping (Payload) -> Void) -> EventSubscription<Payload> {
		let subscription = EventSubscription<Payload>()
		let observer = Observer(id: subscription.id, scheduler: scheduler, isTracked: target != nil, target: target, handler: handler)
		lock.lock()
		observers.removeAll { $0.isDead }
		observers.append(observer)
		lock.unlock()
		return subscription
	}

	func remove(_ subscription: EventSubscription<Payload>) {
		lock.lock()
		observers.removeAll { $0.id == subscription.id || $0.isDead }
		lock.unlock()
	}

	func current() -> [Observer<Payload>] {
		lock.lock()
		defer { lock.unlock() }
		observers.removeAll { $0.isDead }
		return observers
	}

	/// Calls the observer unless it was removed since the post.
	func deliver(_ event: Payload, to observer: Observer<Payload>) {
		lock.lock()
		let isThere = observers.contains { $0.id == observer.id }
		lock.unlock()
		if isThere {
			observer.handler(event)
		}
	}
}

/// Like AsyncEvent, but a post on the main thread reaches the observers of the main queue before it returns.
public final class SyncEvent<Payload>: EventEmitter {
	private let observers = Observers<Payload>()

	public init() {}

	public static var defaultScheduler: TaskScheduler { DispatchQueue.main }

	public func observe(on scheduler: TaskScheduler, while target: AnyObject?, _ handler: @escaping (Payload) -> Void) -> EventSubscription<Payload> {
		observers.add(on: scheduler, while: target, handler)
	}

	public func post(_ event: Payload) {
		for observer in observers.current() {
			if observer.scheduler as AnyObject === DispatchQueue.main && Thread.isMainThread {
				observers.deliver(event, to: observer)
			} else {
				observer.scheduler.schedule { [observers] in observers.deliver(event, to: observer) }
			}
		}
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

	public func observe(on scheduler: TaskScheduler, while target: AnyObject?, _ handler: @escaping (Payload) -> Void) -> EventSubscription<Payload> {
		observers.add(on: scheduler, while: target, handler)
	}

	func post(_ event: Payload) {
		for observer in observers.current() {
			observer.scheduler.schedule { [observers] in observers.deliver(event, to: observer) }
		}
	}

	public func removeObserver(_ subscription: EventSubscription<Payload>) {
		observers.remove(subscription)
	}
}
