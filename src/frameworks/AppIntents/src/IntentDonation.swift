//
// This file is part of Darling.
//
// Copyright (C) 2026 Darling Developers
//
// Darling is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Darling is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with Darling.  If not, see <http://www.gnu.org/licenses/>.

import Foundation

/// An opaque identifier returned when donating an intent to `IntentDonationManager`.
// GUESS: Encodes as a single-value UUID string; Apple's internal representation is opaque.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct IntentDonationIdentifier: Hashable, Codable, Sendable {
    private let rawValue: String

    init(rawValue: String = UUID().uuidString) {
        self.rawValue = rawValue
    }

    public init(from decoder: any Decoder) throws {
        let container = try decoder.singleValueContainer()
        self.rawValue = try container.decode(String.self)
    }

    public func encode(to encoder: any Encoder) throws {
        var container = encoder.singleValueContainer()
        try container.encode(rawValue)
    }
}

/// A predicate matching previously donated intents for deletion.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct IntentDonationMatchingPredicate: Sendable {
    let identifier: IntentDonationIdentifier

    public static func donationIdentifier(_ identifier: IntentDonationIdentifier) -> IntentDonationMatchingPredicate {
        IntentDonationMatchingPredicate(identifier: identifier)
    }
}

/// Records and deletes in-process intent donations.
// GUESS: Darling has no system Siri/Shortcuts donation daemon, so donations are tracked
// in an in-memory set for the process lifetime and async methods check Task cancellation.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct IntentDonationManager: Sendable {
    private final class Store: @unchecked Sendable {
        private let lock = NSLock()
        private var identifiers: Set<IntentDonationIdentifier> = []

        func record() -> IntentDonationIdentifier {
            let id = IntentDonationIdentifier()
            lock.lock()
            identifiers.insert(id)
            lock.unlock()
            return id
        }

        func delete(matching predicate: IntentDonationMatchingPredicate) -> [IntentDonationIdentifier] {
            lock.lock()
            let removed = identifiers.remove(predicate.identifier)
            lock.unlock()
            return removed.map { [$0] } ?? []
        }
    }

    private let store: Store

    public static let shared = IntentDonationManager(store: Store())

    private init(store: Store) {
        self.store = store
    }

    @discardableResult
    public func donate<I: AppIntent>(intent: I) -> IntentDonationIdentifier {
        store.record()
    }

    @discardableResult
    public func donate<I: AppIntent>(intent: I) async throws -> IntentDonationIdentifier {
        try Task.checkCancellation()
        return store.record()
    }

    @discardableResult
    public func donate<I: AppIntent, R: IntentResult>(intent: I, result: R) async throws -> IntentDonationIdentifier {
        try Task.checkCancellation()
        return store.record()
    }

    @discardableResult
    public func deleteDonations(matching predicate: IntentDonationMatchingPredicate) async throws -> [IntentDonationIdentifier] {
        try Task.checkCancellation()
        return store.delete(matching: predicate)
    }
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension AppIntent {
    /// Donates this intent through `IntentDonationManager.shared`.
    @discardableResult
    public func donate() async throws -> IntentDonationIdentifier {
        try await IntentDonationManager.shared.donate(intent: self)
    }
}
