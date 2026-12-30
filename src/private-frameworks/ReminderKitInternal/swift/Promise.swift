// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Dispatch
import Foundation

public func ReminderKitInternalVerify() {
}

public func throwingCast<T>(
    _ value: Any,
    as type: T.Type,
    failureMessage: String? = nil
) throws -> T {
    if let casted = value as? T {
        return casted
    }
    let message = failureMessage ?? "Unable to cast \(Swift.type(of: value)) to \(type)"
    throw NSError(
        domain: "com.apple.reminderkitinternal.cast",
        code: 1,
        userInfo: [NSLocalizedDescriptionKey: message]
    )
}

private let _zalgoQueue = DispatchQueue(label: "com.apple.reminderkitinternal.zalgo")
private let _zalgoIfMainQueue = DispatchQueue(label: "com.apple.reminderkitinternal.zalgoIfMain")

public var zalgo: DispatchQueue {
    _zalgoQueue
}

public var zalgoIfMain: DispatchQueue {
    _zalgoIfMainQueue
}

public final class RDIDispatchQueue {
    public static let backgroundQueue = DispatchQueue(
        label: "com.apple.reminderkitinternal.background",
        qos: .background
    )
    public static let storeQueue = DispatchQueue(
        label: "com.apple.reminderkitinternal.store",
        qos: .default
    )
    public static let storeUserInteractiveQueue = DispatchQueue(
        label: "com.apple.reminderkitinternal.store.userInteractive",
        qos: .userInteractive
    )
    public static let utilityQueue = DispatchQueue(
        label: "com.apple.reminderkitinternal.utility",
        qos: .utility
    )
}

public struct REM_os_activity {
    public static func labelUserAction(_ label: StaticString, dso: UnsafeRawPointer? = nil) {
        _ = label
        _ = dso
    }
}

public struct OrderedSet<Element: Hashable>: RandomAccessCollection, Equatable, Hashable {
    private var storage: [Element] = []
    private var seen: Set<Element> = []

    public init(_ elements: [Element]) {
        storage.reserveCapacity(elements.count)
        seen.reserveCapacity(elements.count)
        for element in elements where seen.insert(element).inserted {
            storage.append(element)
        }
    }

    public var startIndex: Int { storage.startIndex }
    public var endIndex: Int { storage.endIndex }
    public subscript(position: Int) -> Element { storage[position] }

    public func contains(_ element: Element) -> Bool {
        seen.contains(element)
    }

    public static func == (lhs: OrderedSet<Element>, rhs: OrderedSet<Element>) -> Bool {
        lhs.storage == rhs.storage
    }

    public func hash(into hasher: inout Hasher) {
        hasher.combine(storage)
    }
}

public enum PromiseError: Error, Equatable {
    case cancelled
    case abandoned
}

internal func _rkiDispatch(on queue: DispatchQueue, _ work: @escaping () -> Void) {
    if queue === _zalgoQueue {
        work()
    } else if queue === _zalgoIfMainQueue {
        if Thread.isMainThread {
            work()
        } else {
            DispatchQueue.main.async(execute: work)
        }
    } else {
        queue.async(execute: work)
    }
}

private final class _PromiseResolverBox<Value> {
    private let lock = NSLock()
    private var promise: Promise<Value>?

    init(_ promise: Promise<Value>) {
        self.promise = promise
    }

    func settle(_ result: Result<Value, Error>) {
        lock.lock()
        let target = promise
        promise = nil
        lock.unlock()
        target?._settle(result)
    }
}

open class Promise<Value> {
    private enum State {
        case pending
        case fulfilled(Value)
        case rejected(Error)
    }

    private let lock = NSLock()
    private var state: State
    private var callbacks: [(DispatchQueue, (Result<Value, Error>) -> Void)] = []

    public init(value: Value) {
        self.state = .fulfilled(value)
    }

    public init(error: Error) {
        self.state = .rejected(error)
    }

    public init(resolver: (@escaping (Value) -> Void, @escaping (Error) -> Void) -> Void) {
        self.state = .pending
        let box = _PromiseResolverBox(self)
        resolver(
            { value in box.settle(.success(value)) },
            { error in box.settle(.failure(error)) }
        )
    }

    public convenience init(task: Task<Value, Error>) {
        self.init { fulfill, reject in
            Task.detached {
                do {
                    fulfill(try await task.value)
                } catch {
                    reject(error)
                }
            }
        }
    }

    fileprivate init(_pending: Void) {
        self.state = .pending
    }

    fileprivate func _settle(_ result: Result<Value, Error>) {
        let pendingCallbacks: [(DispatchQueue, (Result<Value, Error>) -> Void)]
        lock.lock()
        guard case .pending = state else {
            lock.unlock()
            return
        }
        switch result {
        case .success(let value):
            state = .fulfilled(value)
        case .failure(let error):
            state = .rejected(error)
        }
        pendingCallbacks = callbacks
        callbacks.removeAll()
        lock.unlock()

        for (queue, callback) in pendingCallbacks {
            _rkiDispatch(on: queue) {
                callback(result)
            }
        }
    }

    private func _observe(on queue: DispatchQueue, _ callback: @escaping (Result<Value, Error>) -> Void) {
        let settled: Result<Value, Error>?
        lock.lock()
        switch state {
        case .pending:
            callbacks.append((queue, callback))
            settled = nil
        case .fulfilled(let value):
            settled = .success(value)
        case .rejected(let error):
            settled = .failure(error)
        }
        lock.unlock()

        if let settled {
            _rkiDispatch(on: queue) {
                callback(settled)
            }
        }
    }

    open func then<U>(
        on queue: DispatchQueue = zalgo,
        closure: @escaping (Value) throws -> Promise<U>
    ) -> Promise<U> {
        let next = Promise<U>(_pending: ())
        _observe(on: queue) { result in
            switch result {
            case .success(let value):
                do {
                    let chained = try closure(value)
                    chained._observe(on: zalgo) { next._settle($0) }
                } catch {
                    next._settle(.failure(error))
                }
            case .failure(let error):
                next._settle(.failure(error))
            }
        }
        return next
    }

    open func then<U>(
        on queue: DispatchQueue = zalgo,
        closure: @escaping (Value) throws -> U
    ) -> Promise<U> {
        let next = Promise<U>(_pending: ())
        _observe(on: queue) { result in
            switch result {
            case .success(let value):
                do {
                    next._settle(.success(try closure(value)))
                } catch {
                    next._settle(.failure(error))
                }
            case .failure(let error):
                next._settle(.failure(error))
            }
        }
        return next
    }

    @discardableResult
    open func error(
        on queue: DispatchQueue = zalgo,
        closure: @escaping (Error) -> Void
    ) -> Promise<Value> {
        let next = Promise<Value>(_pending: ())
        _observe(on: queue) { result in
            if case .failure(let err) = result {
                closure(err)
            }
            next._settle(result)
        }
        return next
    }

    @discardableResult
    open func always(
        on queue: DispatchQueue = zalgo,
        closure: @escaping () -> Void
    ) -> Promise<Value> {
        let next = Promise<Value>(_pending: ())
        _observe(on: queue) { result in
            closure()
            next._settle(result)
        }
        return next
    }

    open func rebase(to queue: DispatchQueue) -> Promise<Value> {
        let next = Promise<Value>(_pending: ())
        _observe(on: queue) { result in
            next._settle(result)
        }
        return next
    }

    open func cast<U>(as type: U.Type) -> Promise<U> {
        then(on: zalgo) { value in
            try throwingCast(value, as: type)
        }
    }

    public static func all<C: Collection>(
        on queue: DispatchQueue = zalgo,
        _ promises: C
    ) -> Promise<[Value]> where C.Element == Promise<Value> {
        let list = Array(promises)
        if list.isEmpty {
            return Promise<[Value]>(value: [])
        }
        let resultPromise = Promise<[Value]>(_pending: ())
        let stateLock = NSLock()
        var values = Array<Value?>(repeating: nil, count: list.count)
        var remaining = list.count
        var settled = false

        for (index, item) in list.enumerated() {
            item._observe(on: queue) { outcome in
                var finish: Result<[Value], Error>?
                stateLock.lock()
                if !settled {
                    switch outcome {
                    case .success(let value):
                        values[index] = value
                        remaining -= 1
                        if remaining == 0 {
                            settled = true
                            finish = .success(values.map { $0! })
                            values.removeAll()
                        }
                    case .failure(let error):
                        settled = true
                        finish = .failure(error)
                        values.removeAll()
                    }
                }
                stateLock.unlock()
                if let finish {
                    resultPromise._settle(finish)
                }
            }
        }
        return resultPromise
    }
}

extension Promise {
    public func errorAsNil() -> Promise<Value?> {
        let next = Promise<Value?>(_pending: ())
        _observe(on: zalgo) { result in
            switch result {
            case .success(let value):
                next._settle(.success(value))
            case .failure:
                next._settle(.success(nil))
            }
        }
        return next
    }
}

public func firstly<T>(closure: () throws -> Promise<T>) -> Promise<T> {
    do {
        return try closure()
    } catch {
        return Promise<T>(error: error)
    }
}

public final class DeferredPromise<Value> {
    private let lock = NSLock()
    private var _promise: Promise<Value>?
    private var resolved = false

    public init() {
        self._promise = Promise<Value>(_pending: ())
    }

    deinit {
        if !resolved, let pending = _promise {
            pending._settle(.failure(PromiseError.abandoned))
        }
    }

    public var promise: Promise<Value>? {
        lock.lock()
        defer { lock.unlock() }
        return _promise
    }

    public func resolve(_ value: Value) {
        lock.lock()
        let target = resolved ? nil : _promise
        resolved = true
        lock.unlock()
        target?._settle(.success(value))
    }
}
