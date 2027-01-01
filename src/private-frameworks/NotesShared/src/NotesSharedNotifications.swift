// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

public struct NotificationSource<Element>: AsyncSequence {
    private final class Observation: @unchecked Sendable {
        private let tokens: [NSObjectProtocol]

        init(_ tokens: [NSObjectProtocol]) {
            self.tokens = tokens
        }

        deinit {
            tokens.forEach { NotificationCenter.default.removeObserver($0) }
        }
    }

    private let names: [Notification.Name]
    private let object: AnyObject?
    private let transform: @Sendable (Notification) -> Element?

    public init(observing name: Notification.Name, object: AnyObject?,
                transform: @escaping @Sendable (Notification) -> Element?) {
        self.init(observing: [name], object: object, transform: transform)
    }

    public init<Names: Sequence>(observing names: Names, object: AnyObject?,
                                 transform: @escaping @Sendable (Notification) -> Element?)
        where Names.Element == Notification.Name {
        self.names = Array(names)
        self.object = object
        self.transform = transform
    }

    public struct Iterator: AsyncIteratorProtocol {
        private var base: AsyncStream<Element>.Iterator
        private let observation: AnyObject

        fileprivate init(base: AsyncStream<Element>.Iterator, observation: AnyObject) {
            self.base = base
            self.observation = observation
        }

        public mutating func next() async -> Element? {
            await base.next()
        }
    }

    public func makeAsyncIterator() -> Iterator {
        var continuation: AsyncStream<Element>.Continuation!
        let stream = AsyncStream<Element> { continuation = $0 }
        let sink = continuation!
        let transform = self.transform
        let observation = Observation(names.map { name in
            NotificationCenter.default.addObserver(forName: name, object: object, queue: nil) { notification in
                if let element = transform(notification) {
                    sink.yield(element)
                }
            }
        })
        return Iterator(base: stream.makeAsyncIterator(), observation: observation)
    }
}
