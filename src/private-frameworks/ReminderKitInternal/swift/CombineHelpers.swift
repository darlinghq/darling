// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Combine
import Foundation

public final class InitiallyEmptyCurrentValueSubject<Output, Failure: Error>: Subject {
    private let inner = CurrentValueSubject<Output?, Failure>(nil)

    public init() {
    }

    public func send(_ value: Output) {
        inner.send(value)
    }

    public func send(completion: Subscribers.Completion<Failure>) {
        inner.send(completion: completion)
    }

    public func send(subscription: Subscription) {
        inner.send(subscription: subscription)
    }

    public func receive<S: Subscriber>(subscriber: S)
    where S.Input == Output, S.Failure == Failure {
        inner.compactMap { $0 }.receive(subscriber: subscriber)
    }
}

extension Publisher {
    public func sink<Target: AnyObject>(
        weakTarget: Target,
        receiveValue: @escaping (Target, Output) -> Void,
        receiveCompletion: ((Target, Subscribers.Completion<Failure>) -> Void)? = nil
    ) -> AnyCancellable {
        sink(
            receiveCompletion: { [weak weakTarget] completion in
                guard let target = weakTarget else { return }
                receiveCompletion?(target, completion)
            },
            receiveValue: { [weak weakTarget] value in
                guard let target = weakTarget else { return }
                receiveValue(target, value)
            }
        )
    }
}

private final class _RKIOneShotBox {
    let lock = NSLock()
    var cancellable: AnyCancellable?
    var finished = false
}

extension Publisher where Failure == Error {
    public func sinkNextOutput(_ handler: @escaping (Result<Output, Error>) -> Void) {
        let box = _RKIOneShotBox()
        let token = self.sink(
            receiveCompletion: { completion in
                box.lock.lock()
                let shouldFire = !box.finished
                box.finished = true
                let tok = box.cancellable
                box.cancellable = nil
                box.lock.unlock()
                tok?.cancel()
                if shouldFire, case .failure(let error) = completion {
                    handler(.failure(error))
                }
            },
            receiveValue: { value in
                box.lock.lock()
                let shouldFire = !box.finished
                box.finished = true
                let tok = box.cancellable
                box.cancellable = nil
                box.lock.unlock()
                tok?.cancel()
                if shouldFire {
                    handler(.success(value))
                }
            }
        )
        box.lock.lock()
        if box.finished {
            box.lock.unlock()
            token.cancel()
        } else {
            box.cancellable = token
            box.lock.unlock()
        }
    }
}

extension Publisher where Failure == Never {
    public func firstValue() async -> Output {
        await withCheckedContinuation { continuation in
            let box = _RKIOneShotBox()
            let token = self.sink(
                receiveCompletion: { _ in
                    box.lock.lock()
                    let didResume = box.finished
                    box.finished = true
                    let tok = box.cancellable
                    box.cancellable = nil
                    box.lock.unlock()
                    tok?.cancel()
                    if !didResume {
                        preconditionFailure("Publisher finished without emitting a value")
                    }
                },
                receiveValue: { value in
                    box.lock.lock()
                    let shouldResume = !box.finished
                    box.finished = true
                    let tok = box.cancellable
                    box.cancellable = nil
                    box.lock.unlock()
                    tok?.cancel()
                    if shouldResume {
                        continuation.resume(returning: value)
                    }
                }
            )
            box.lock.lock()
            if box.finished {
                box.lock.unlock()
                token.cancel()
            } else {
                box.cancellable = token
                box.lock.unlock()
            }
        }
    }

    public var rem_bufferedValues: AsyncPublisher<Publishers.Buffer<Self>> {
        self.buffer(size: Int.max, prefetch: .byRequest, whenFull: .dropOldest).values
    }
}
