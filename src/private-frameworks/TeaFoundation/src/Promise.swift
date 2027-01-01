// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// A promise with the names that applications import. The behaviour follows what PromiseKit (MIT) documents:
// callbacks run on the given queue, the main queue unless said otherwise. GUESS throughout.

import Foundation

public enum Result<A> {
	case success(A)
	case failure(Error)
}

public enum PromiseError: Error {
	case timedOut(String)
}

/// Queue markers, as PromiseKit's: a callback "on" one of them does not go through that queue.
private let immediately = DispatchQueue(label: "TeaFoundation.zalgo")
private let immediatelyIfMain = DispatchQueue(label: "TeaFoundation.zalgoIfMain")

public var zalgo: DispatchQueue { immediately }

/// GUESS: at once on the main thread, else later on the main queue.
public var zalgoIfMain: DispatchQueue { immediatelyIfMain }

func dispatch(on queue: DispatchQueue, _ block: @escaping () -> ()) {
	if queue === immediately || (queue === immediatelyIfMain && Thread.isMainThread) {
		block()
	} else {
		(queue === immediatelyIfMain ? .main : queue).async(execute: block)
	}
}

private func logDisposed() {
	NSLog("TeaFoundation: the object to dispose on is gone, so the promise never settles")
}

public final class Promise<A> {
	private let lock = NSLock()
	private var result: Swift.Result<A, Error>?
	private var waiting: [(Swift.Result<A, Error>) -> ()] = []

	init() {}

	public init(value: A) {
		result = .success(value)
	}

	public init(error: Error) {
		result = .failure(error)
	}

	public init(resolver: (@escaping (A) -> (), @escaping (Error) -> ()) -> ()) {
		resolver({ self.settle(.success($0)) }, { self.settle(.failure($0)) })
	}

	/// The first result stays.
	func settle(_ result: Swift.Result<A, Error>) {
		lock.lock()
		guard self.result == nil else { return lock.unlock() }
		self.result = result
		let callbacks = waiting
		waiting = []
		lock.unlock()
		callbacks.forEach { $0(result) }
	}

	func observe(on queue: DispatchQueue, _ callback: @escaping (Swift.Result<A, Error>) -> ()) {
		let run = { (result: Swift.Result<A, Error>) in dispatch(on: queue) { callback(result) } }
		lock.lock()
		if let result = result {
			lock.unlock()
			run(result)
		} else {
			waiting.append(run)
			lock.unlock()
		}
	}

	/// A new promise that `next` settles from this one's result; what `next` throws rejects it.
	private func chain<B>(on queue: DispatchQueue, _ next: @escaping (Swift.Result<A, Error>, Promise<B>) throws -> ()) -> Promise<B> {
		let promise = Promise<B>()
		observe(on: queue) { result in
			do {
				try next(result, promise)
			} catch {
				promise.settle(.failure(error))
			}
		}
		return promise
	}

	func follow(_ other: Promise<A>) {
		other.observe(on: immediately) { self.settle($0) }
	}

	@discardableResult
	public func then<B>(on queue: DispatchQueue = .main, closure: @escaping (A) throws -> Promise<B>) -> Promise<B> {
		chain(on: queue) { result, promise in promise.follow(try closure(result.get())) }
	}

	@discardableResult
	public func then<B>(on queue: DispatchQueue = .main, closure: @escaping (A) throws -> B) -> Promise<B> {
		chain(on: queue) { result, promise in promise.settle(.success(try closure(result.get()))) }
	}

	// GUESS: once the object to dispose on is gone, the chain stops and its promise never settles.
	@discardableResult
	public func then<B, C: AnyObject>(on queue: DispatchQueue = .main, disposeOn object: C,
	                                  closure: @escaping (A, C) throws -> Promise<B>) -> Promise<B> {
		chain(on: queue) { [weak object] result, promise in
			guard let object = object else { return logDisposed() }
			promise.follow(try closure(result.get(), object))
		}
	}

	@discardableResult
	public func then<B, C: AnyObject>(on queue: DispatchQueue = .main, disposeOn object: C,
	                                  closure: @escaping (A, C) throws -> B) -> Promise<B> {
		chain(on: queue) { [weak object] result, promise in
			guard let object = object else { return logDisposed() }
			promise.settle(.success(try closure(result.get(), object)))
		}
	}

	/// The returned promise has the same result, and settles after the closure.
	@discardableResult
	public func error(on queue: DispatchQueue = .main, closure: @escaping (Error) -> ()) -> Promise<A> {
		chain(on: queue) { result, promise in
			if case .failure(let error) = result {
				closure(error)
			}
			promise.settle(result)
		}
	}

	@discardableResult
	public func always(on queue: DispatchQueue = .main, closure: @escaping () -> ()) -> Promise<A> {
		chain(on: queue) { result, promise in
			closure()
			promise.settle(result)
		}
	}

	@discardableResult
	public func recover(on queue: DispatchQueue = .main, closure: @escaping (Error) throws -> Promise<A>) -> Promise<A> {
		chain(on: queue) { result, promise in
			switch result {
			case .success: promise.settle(result)
			case .failure(let error): promise.follow(try closure(error))
			}
		}
	}

	public func timeout(after deadline: DispatchTime, on queue: DispatchQueue = .main, message: String?) -> Promise<A> {
		let promise = Promise<A>()
		promise.follow(self)
		let timer = queue === immediately || queue === immediatelyIfMain ? .global() : queue
		timer.asyncAfter(deadline: deadline) { promise.settle(.failure(PromiseError.timedOut(message ?? ""))) }
		return promise
	}

	public func asOptional() -> Promise<A?> {
		then(on: immediately) { value -> A? in value }
	}

	public func resolveAsync() async throws -> A {
		try await withCheckedThrowingContinuation { continuation in
			observe(on: immediately) { continuation.resume(with: $0) }
		}
	}
}

public func firstly<A>(closure: () throws -> Promise<A>) -> Promise<A> {
	do {
		return try closure()
	} catch {
		return Promise(error: error)
	}
}

public func firstly<A, B: AnyObject>(on queue: DispatchQueue = .main, disposeOn object: B,
                                     closure: @escaping (B) throws -> Promise<A>) -> Promise<A> {
	Promise(value: ()).then(on: queue, disposeOn: object) { _, object in try closure(object) }
}

/// The values in the order of the promises, or the first error.
public func when<A>(on queue: DispatchQueue = .main, _ promises: [Promise<A>]) -> Promise<[A]> {
	let all = Promise<[A]>()
	let lock = NSLock()
	var values = [A?](repeating: nil, count: promises.count)
	var missing = promises.count
	if missing == 0 {
		all.settle(.success([]))
	}
	for (index, promise) in promises.enumerated() {
		promise.observe(on: queue) { result in
			switch result {
			case .success(let value):
				lock.lock()
				values[index] = value
				missing -= 1
				let complete = missing == 0
				lock.unlock()
				if complete {
					all.settle(.success(values.map { $0! }))
				}
			case .failure(let error):
				all.settle(.failure(error))
			}
		}
	}
	return all
}

public func when<A>(on queue: DispatchQueue = .main, _ promises: Promise<A>...) -> Promise<[A]> {
	when(on: queue, promises)
}

public func when2<A, B>(on queue: DispatchQueue = .main, _ first: Promise<A>, _ second: Promise<B>) -> Promise<(A, B)> {
	let both = [first.then(on: zalgo) { $0 as Any }, second.then(on: zalgo) { $0 as Any }]
	return when(on: queue, both).then(on: zalgo) { ($0[0] as! A, $0[1] as! B) }
}
