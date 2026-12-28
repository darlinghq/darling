// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Dispatch

// The app's imports name no requirement of this protocol; schedule(_:) is our own.
public protocol TaskScheduler {
	func schedule(_ work: @escaping () -> Void)
}

extension DispatchQueue: TaskScheduler {
	public func schedule(_ work: @escaping () -> Void) {
		async(execute: work)
	}
}

/// A result that arrives once: the first resolve(_:) or reject(_:) wins, later ones are ignored.
public final class Promise<Value> {
	private let lock = DispatchQueue(label: "org.darlinghq.JetEngine.Promise")
	private var result: Result<Value, Error>?
	// They take the promise as an argument, so that an unsettled promise does not retain itself.
	private var waiting: [(Promise<Value>) -> Void] = []
	// True while settle hands the callbacks out: later ones queue behind them.
	private var isHandingOut = false

	public init() {}

	public init(value: Value) {
		result = .success(value)
	}

	public init(error: Error) {
		result = .failure(error)
	}

	public func resolve(_ value: Value) {
		settle(.success(value))
	}

	public func reject(_ error: Error) {
		settle(.failure(error))
	}

	public func then(perform: @escaping (Value) -> Void, orCatchError: @escaping (Error) -> Void, on scheduler: TaskScheduler) {
		whenSettled(on: scheduler) { _, result in
			switch result {
			case .success(let value): perform(value)
			case .failure(let error): orCatchError(error)
			}
		}
	}

	public func always(on scheduler: TaskScheduler, perform: @escaping (Promise<Value>) -> Void) {
		whenSettled(on: scheduler) { promise, _ in perform(promise) }
	}

	private func settle(_ new: Result<Value, Error>) {
		let isFirst: Bool = lock.sync {
			guard case .none = result else { return false }
			result = new
			isHandingOut = true
			return true
		}
		guard isFirst else { return }
		while true {
			let ready: [(Promise<Value>) -> Void] = lock.sync {
				defer { waiting = [] }
				isHandingOut = !waiting.isEmpty
				return waiting
			}
			if ready.isEmpty { return }
			ready.forEach { $0(self) }
		}
	}

	private func whenSettled(on scheduler: TaskScheduler, _ body: @escaping (Promise<Value>, Result<Value, Error>) -> Void) {
		let deliver: (Promise<Value>) -> Void = { promise in
			let result = promise.lock.sync { promise.result! }
			scheduler.schedule { body(promise, result) }
		}
		let settled: Bool = lock.sync {
			if case .some = result, !isHandingOut { return true }
			waiting.append(deliver)
			return false
		}
		if settled {
			deliver(self)
		}
	}
}
