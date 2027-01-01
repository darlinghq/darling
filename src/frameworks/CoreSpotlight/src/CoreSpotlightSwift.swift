// Copyright (C) 2026 Darling developers
//
// The Swift API of CoreSpotlight on the Objective-C classes: the results of a query as an asynchronous sequence.

@_exported import CoreSpotlight
import Foundation

// Only what applications were found to load is declared: the values have no comparison or hashing conformances.

@available(macOS 13.0, *)
extension CSSuggestion {
    public var localizedAttributedSuggestion: AttributedString {
        AttributedString(__localizedAttributedSuggestion)
    }
}

// The two halves of -start (CSSearchQueryInternal.h).
@objc private protocol QueryStarting {
    func cs_claimStart() -> Bool
    func cs_runClaimedStart()
}

@available(macOS 13.0, *)
extension CSSearchQuery {
    // Starts the query; its handlers feed the stream, and are replaced by this. A query that was started before
    // keeps its handlers, and the sequence fails, with an error code of our choice. macOS aborts the program there
    // (black-box observation on macOS 26.7.3 (tier 2)).
    fileprivate func deliveries<Element>(
        _ connect: (@escaping (Element) -> Void) -> Void
    ) -> AsyncThrowingStream<Element, Error> {
        AsyncThrowingStream { continuation in
            let starting = unsafeBitCast(self, to: QueryStarting.self)
            guard starting.cs_claimStart() else {
                continuation.finish(throwing: NSError(
                    domain: CSSearchQueryErrorDomain, code: -2002,  // CSSearchQueryErrorCodeInvalidQuery
                    userInfo: [NSLocalizedDescriptionKey: "The query was already started"]))
                return
            }
            connect { continuation.yield($0) }
            completionHandler = { continuation.finish(throwing: $0) }
            // GUESS: a cancelled task ends the loop normally, and cancels the query.
            continuation.onTermination = { [weak self] termination in
                if case .cancelled = termination { self?.cancel() }
            }
            starting.cs_runClaimedStart()
        }
    }

    public struct Results: AsyncSequence, @unchecked Sendable {
        public typealias Element = Item

        public struct Item: @unchecked Sendable {
            public var item: CSSearchableItem
        }

        public struct Iterator: AsyncIteratorProtocol {
            var base: AsyncThrowingStream<Item, Error>.Iterator

            public mutating func next() async throws -> Item? { try await base.next() }
        }

        let stream: AsyncThrowingStream<Item, Error>

        public func makeAsyncIterator() -> Iterator { Iterator(base: stream.makeAsyncIterator()) }
    }

    public var results: Results {
        Results(stream: deliveries { deliver in
            foundItemsHandler = { items in items.forEach { deliver(Results.Item(item: $0)) } }
        })
    }
}

@available(macOS 13.0, *)
extension CSUserQuery {
    public struct Item: @unchecked Sendable {
        public var item: CSSearchableItem
    }

    public struct Suggestion: @unchecked Sendable {
        public var suggestion: CSSuggestion
    }

    public struct Responses: AsyncSequence, @unchecked Sendable {
        public typealias Element = Response

        public enum Response: Sendable {
            case item(CSUserQuery.Item)
            case suggestion(CSUserQuery.Suggestion)

            // GUESS: not documented. An item is identified by its unique identifier, a suggestion by its text.
            public var id: String {
                switch self {
                case .item(let found): return found.item.uniqueIdentifier
                case .suggestion(let found): return found.suggestion.__localizedAttributedSuggestion.string
                }
            }
        }

        public struct Iterator: AsyncIteratorProtocol {
            var base: AsyncThrowingStream<Response, Error>.Iterator

            public mutating func next() async throws -> Response? { try await base.next() }
        }

        let stream: AsyncThrowingStream<Response, Error>

        public func makeAsyncIterator() -> Iterator { Iterator(base: stream.makeAsyncIterator()) }
    }

    public var responses: Responses {
        Responses(stream: deliveries { deliver in
            foundItemsHandler = { items in items.forEach { deliver(.item(Item(item: $0))) } }
            foundSuggestionsHandler = { found in found.forEach { deliver(.suggestion(Suggestion(suggestion: $0))) } }
        })
    }
}
