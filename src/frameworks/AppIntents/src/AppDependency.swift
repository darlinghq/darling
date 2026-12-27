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

// The objects an application registers at launch for its intents to use. An application's own process is the only
// place they are kept.

/// Keeps the registered dependencies, found by their type and an optional key.
// Each is made only once; a later registration for the same type and key replaces it. macOS 26 makes it before the
// perform of an intent starts; Darling, which has nothing that runs intents, makes it at the first read.
// Recorded, not documented:
// https://github.com/cristim/darling/actions/runs/52054884108
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
public final class AppDependencyManager: @unchecked Sendable {
    /// The manager that intents read from unless they name another.
    public static let shared = AppDependencyManager()

    private struct Slot: Hashable {
        let type: ObjectIdentifier
        let key: AnyHashable?
    }

    // How long a read waits for a dependency that another thread, or an asynchronous function, is making.
    fileprivate static let timeLimit: TimeInterval = 30

    private let lock = NSLock()
    private var providers: [Slot: () -> any Sendable] = [:]

    /// Makes a manager of its own, for tests.
    public init() {}

    /// Registers what a function makes. Reading the dependency stops the application if the function throws.
    public func add<Dependency>(key: AnyHashable? = nil,
                                dependency dependencyProvider: @autoclosure @escaping () -> () throws -> Dependency)
        where Dependency: Sendable {
        register(Dependency.self, key: key) {
            do {
                return try dependencyProvider()()
            } catch {
                fatalError("AppIntents on Darling: making the dependency \(Dependency.self) failed: \(error)")
            }
        }
    }

    /// Registers a value.
    // Disfavored, or a function that can throw would fit this one too, as a value.
    @_disfavoredOverload
    public func add<Dependency>(key: AnyHashable? = nil,
                                dependency dependencyProvider: @autoclosure @escaping () -> Dependency)
        where Dependency: Sendable {
        register(Dependency.self, key: key, make: dependencyProvider)
    }

    /// Registers what an asynchronous function makes. The function runs when the dependency is first read, and the
    /// reading thread waits for it.
    public func add<Dependency>(key: AnyHashable? = nil,
                                dependency dependencyProvider: @escaping () async throws -> Dependency)
        where Dependency: Sendable {
        // The documented parameter is @Sendable, but the names that applications import forbid it. So a closure written
        // in main-actor code inherits that actor when built against Darling's module; programs built with Apple's SDK
        // are not affected.
        nonisolated(unsafe) let provider = dependencyProvider
        register(Dependency.self, key: key) {
            let pending = PendingDependency<Dependency>()
            Task.detached {
                do {
                    pending.finish(.success(try await provider()))
                } catch {
                    pending.finish(.failure(error))
                }
            }
            return pending.wait()
        }
    }

    private func register<Dependency>(_ type: Dependency.Type, key: AnyHashable?,
                                      make: @escaping () -> Dependency) where Dependency: Sendable {
        // Recursive, so a function that reads its own dependency overflows the stack instead of hanging.
        let once = NSRecursiveLock()
        var made: Dependency?
        let provide: () -> any Sendable = {
            // Two that need each other, read on two threads, would wait for ever.
            // The price: a second reader also stops the program when a function takes longer than the limit.
            if !once.lock(before: Date(timeIntervalSinceNow: Self.timeLimit)) {
                fatalError("AppIntents on Darling: the dependency \(Dependency.self) was not made in time")
            }
            defer { once.unlock() }
            if let made { return made }
            let value = make()
            made = value
            return value
        }
        lock.lock()
        defer { lock.unlock() }
        providers[Slot(type: ObjectIdentifier(type), key: key)] = provide
    }

    func dependency<Dependency>(_ type: Dependency.Type, key: AnyHashable?) -> Dependency {
        lock.lock()
        let provide = providers[Slot(type: ObjectIdentifier(type), key: key)]
        lock.unlock()
        // The function runs outside the lock, as it may read other dependencies.
        // Asked first, as the cast below would turn a missing optional into nil.
        guard let provide else {
            let keyed = key.map { " with the key \($0)" } ?? ""
            fatalError("AppIntents on Darling: no dependency of type \(type)\(keyed) is registered")
        }
        return provide() as! Dependency
    }
}

// What an asynchronous function is still making.
private final class PendingDependency<Dependency: Sendable>: @unchecked Sendable {
    private let condition = NSCondition()
    private var result: Result<Dependency, any Error>?

    func finish(_ result: Result<Dependency, any Error>) {
        condition.lock()
        defer { condition.unlock() }
        self.result = result
        condition.broadcast()
    }

    func wait() -> Dependency {
        // A function that needs the thread that waits here would never end; stop with a message instead of hanging.
        let deadline = Date(timeIntervalSinceNow: AppDependencyManager.timeLimit)
        condition.lock()
        defer { condition.unlock() }
        while result == nil {
            if !condition.wait(until: deadline) && result == nil {
                fatalError("AppIntents on Darling: the dependency \(Dependency.self) was not made in time")
            }
        }
        switch result! {
        case .success(let value):
            return value
        case .failure(let error):
            fatalError("AppIntents on Darling: making the dependency \(Dependency.self) failed: \(error)")
        }
    }
}

/// A property that reads a registered dependency.
// The documented init(key:manager:default:) is not here yet.
@available(macOS 13.0, iOS 16.0, watchOS 9.0, tvOS 16.0, *)
@propertyWrapper
public final class AppDependency<Value>: @unchecked Sendable where Value: Sendable {
    private let key: AnyHashable?
    private let manager: AppDependencyManager
    private let lock = NSLock()
    private var assigned: Value?

    /// Names the dependency. It does not have to be registered before it is first read.
    public init(key: AnyHashable? = nil, manager: AppDependencyManager = .shared) {
        self.key = key
        self.manager = manager
    }

    /// The registered dependency, or the value that was set here. Reading one that is not registered stops the
    /// application.
    // GUESS: the documentation does not say what reading an unregistered dependency does. macOS 26 also stops a
    // command line program that reads a registered one outside a run of an intent; Darling, which runs none, does not.
    public var wrappedValue: Value {
        get {
            lock.lock()
            let assigned = self.assigned
            lock.unlock()
            if let assigned { return assigned }
            return manager.dependency(Value.self, key: key)
        }
        set {
            lock.lock()
            defer { lock.unlock() }
            assigned = newValue
        }
    }

    /// The property wrapper itself.
    public var projectedValue: AppDependency<Value> { self }
}
