// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// The helpers around promises and queues that applications import. GUESS throughout.

import Foundation
import ObjectiveC

public func syncOnMain(_ block: () -> ()) {
	if Thread.isMainThread {
		block()
	} else {
		DispatchQueue.main.sync(execute: block)
	}
}

public func asyncMain(block: @escaping () -> ()) {
	DispatchQueue.main.async(execute: block)
}

extension DispatchQueue {
	/// `sync`, except that the main queue on the main thread runs the block at once instead of deadlocking.
	public func syncValue<A>(_ block: @escaping () -> A?) -> A? {
		self === DispatchQueue.main && Thread.isMainThread ? block() : sync(execute: block)
	}
}

extension DispatchGroup {
	public func notifySyncIfEmpty(queue: DispatchQueue, block: @escaping () -> ()) {
		if wait(timeout: .now()) == .success {
			block()
		} else {
			notify(queue: queue, execute: block)
		}
	}
}

// GUESS: both requirements, which are those whose method descriptors applications import.
public protocol Disposable {
	func dispose()
	/// Disposes when the object goes away.
	func dispose(on object: AnyObject)
}

private var disposalKey: UInt8 = 0

private final class Disposals {
	var all: [() -> ()] = []

	deinit {
		all.forEach { $0() }
	}
}

final class Disposal: Disposable {
	private let lock = NSLock()
	private var action: (() -> ())?

	init(_ action: @escaping () -> ()) {
		self.action = action
	}

	func dispose() {
		lock.lock()
		let action = self.action
		self.action = nil
		lock.unlock()
		action?()
	}

	func dispose(on object: AnyObject) {
		objc_sync_enter(object)
		defer { objc_sync_exit(object) }
		let disposals = objc_getAssociatedObject(object, &disposalKey) as? Disposals ?? Disposals()
		disposals.all.append { self.dispose() }
		objc_setAssociatedObject(object, &disposalKey, disposals, .OBJC_ASSOCIATION_RETAIN)
	}
}

/// Listeners that may come and go while the others are being called.
final class Listeners<A> {
	private let lock = NSLock()
	private var next = 0
	private var all: [Int: A] = [:]

	/// In the order in which they were added.
	var values: [A] {
		lock.lock()
		defer { lock.unlock() }
		return all.sorted { $0.key < $1.key }.map { $0.value }
	}

	func add(_ listener: A) -> Disposable {
		lock.lock()
		defer { lock.unlock() }
		next += 1
		let id = next
		all[id] = listener
		return Disposal { [weak self] in
			guard let self = self else { return }
			self.lock.lock()
			defer { self.lock.unlock() }
			self.all[id] = nil
		}
	}
}

public final class AsyncObservable<A> {
	private let lock = NSLock()
	private var value: A
	private let blocks = Listeners<(A) -> ()>()

	public init(value: A) {
		self.value = value
	}

	/// A quiet value is kept without telling anybody.
	public func next(value: A, quiet: Bool) {
		lock.lock()
		self.value = value
		lock.unlock()
		if !quiet {
			blocks.values.forEach { $0(value) }
		}
	}

	/// An eager block also gets the present value.
	public func onNext(on queue: DispatchQueue, eager: Bool, block: @escaping (A) -> ()) -> Disposable {
		let call = { (value: A) in dispatch(on: queue) { block(value) } }
		let disposable = blocks.add(call)
		if eager {
			lock.lock()
			let value = self.value
			lock.unlock()
			call(value)
		}
		return disposable
	}
}

public final class OnlyOnceDeferredPromise<A> {
	private let deferred = Promise<A>()

	public init() {}

	// GUESS: never nil here.
	public var promise: Promise<A>? { deferred }

	/// Only the first value counts.
	public func resolve(_ value: A) {
		deferred.settle(.success(value))
	}
}

public struct PromiseDeduperFlags: OptionSet {
	public let rawValue: Int

	public init(rawValue: Int) {
		self.rawValue = rawValue
	}
}

/// One promise for each key while it is pending.
public final class PromiseDeduper<Key: Hashable, Value> {
	private let lock = NSRecursiveLock()
	private var pending: [Key: Promise<Value>] = [:]

	// No flag is known.
	public init(options: PromiseDeduperFlags) {}

	public func promise(key: Key, createBlock: () -> Promise<Value>) -> Promise<Value> {
		lock.lock()
		defer { lock.unlock() }
		if let promise = pending[key] {
			return promise
		}
		// Under the lock, so that no second block runs for the key; the block must not wait for another thread.
		let promise = createBlock()
		pending[key] = promise
		// A settled promise calls back at once, which removes the key again.
		promise.observe(on: zalgo) { _ in
			self.lock.lock()
			defer { self.lock.unlock() }
			self.pending[key] = nil
		}
		return promise
	}
}

/// An operation that reports its result to a block. The framework's own kinds of it say when.
public class AsyncOperation<A>: Operation {
	public var completion: ((Result<A>) -> ())?
}
