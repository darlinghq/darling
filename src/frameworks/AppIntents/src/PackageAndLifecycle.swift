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

/// Identifies a module or package whose App Intents should be discovered alongside an app.
@available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
public protocol AppIntentsPackage {
    static var includedPackages: [any AppIntentsPackage.Type] { get }
}

@available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
extension AppIntentsPackage {
    public static var includedPackages: [any AppIntentsPackage.Type] { [] }
}

/// Default empty query used by `TransientAppEntity` types, which are constructed on the fly rather than queried.
// GUESS: entities(for:) returns [] because transient entities are not backed by a persistent query store.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public struct _TransientAppEntityQuery<Entity: TransientAppEntity>: EntityQuery {
    public init() {}

    public func entities(for identifiers: [Entity.ID]) async throws -> [Entity] {
        []
    }
}

/// An entity whose instances are transient and do not require a backing `EntityQuery`.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public protocol TransientAppEntity: AppEntity {
    init()
}

@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
extension TransientAppEntity {
    public static var defaultQuery: _TransientAppEntityQuery<Self> {
        _TransientAppEntityQuery()
    }

    // GUESS: a protocol extension has nowhere to keep a per-instance identifier, and an identifier has to stay the same
    // between reads, so every transient entity reports the nil UUID. Two instances of one type cannot be told apart by it.
    public var id: UUID {
        UUID(uuid: (0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0))
    }
}

/// Describes the deprecation of an `AppIntent`, optionally naming a replacement intent type.
@available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
public struct IntentDeprecation<ReplacementIntent: AppIntent>: Sendable {
    public let replacedBy: ReplacementIntent.Type?

    public init(replacedBy: ReplacementIntent.Type) {
        self.replacedBy = replacedBy
    }

    init() {
        self.replacedBy = nil
    }
}

/// Marks an `AppIntent` as deprecated, optionally pointing to a replacement intent.
@available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
public protocol DeprecatedAppIntent: AppIntent {
    associatedtype ReplacementIntent: AppIntent = Never
    static var deprecation: IntentDeprecation<ReplacementIntent> { get }
}

@available(macOS 14.0, iOS 17.0, watchOS 10.0, tvOS 17.0, *)
extension DeprecatedAppIntent {
    public static var deprecation: IntentDeprecation<Never> {
        IntentDeprecation<Never>()
    }
}
