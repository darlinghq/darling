// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

// The app's types conform to this protocol: it has exactly the imported requirements.
public protocol AnyStateful {}

public protocol Stateful: AnyStateful, Equatable {
	init()
}

/// The state of something that has none.
public struct NilState: Stateful {
	public init() {}
}

/// Where a state lives in a store. No imported name makes a path of more than one component.
public struct StatePath<Component> {
	let component: Component

	public init(component: Component) {
		self.component = component
	}
}

// The app's imports name no requirement of this protocol; these three are our own.
public protocol StateStore {
	associatedtype PathComponent
	var transactionLock: NSRecursiveLock { get }
	func value(at path: StatePath<PathComponent>) -> Any?
	func setValue(_ value: Any?, at path: StatePath<PathComponent>)
}

extension StateStore {
	public func performTransaction<Result>(_ body: () throws -> Result) throws -> Result {
		transactionLock.lock()
		defer { transactionLock.unlock() }
		return try body()
	}
}

/// State that is kept in memory only.
public final class TransientStateStore<PathComponent: Hashable>: StateStore {
	public let transactionLock = NSRecursiveLock()
	private var values: [PathComponent: Any] = [:]

	// The lock is always used: a store that is not concurrent only never waits for it.
	public init(isConcurrent: Bool) {}

	public func value(at path: StatePath<PathComponent>) -> Any? {
		transactionLock.lock()
		defer { transactionLock.unlock() }
		return values[path.component]
	}

	public func setValue(_ value: Any?, at path: StatePath<PathComponent>) {
		transactionLock.lock()
		defer { transactionLock.unlock() }
		values[path.component] = value
	}

	public func removeState(at path: StatePath<PathComponent>, recursively: Bool) {
		setValue(nil, at: path)
	}

	public func removeAllState() {
		transactionLock.lock()
		defer { transactionLock.unlock() }
		values = [:]
	}
}

/// One place in a store, whatever the type of the lens that reads it.
struct StateLocation {
	let lock: NSRecursiveLock
	let read: () -> Any?
	let write: (Any?) -> Void

	init<Store: StateStore>(_ path: StatePath<Store.PathComponent>, in store: Store) {
		lock = store.transactionLock
		read = { store.value(at: path) }
		write = { store.setValue($0, at: path) }
	}
}

/// Reads the state at one place. A lens of Never only names the place.
public struct StateLens<Value> {
	let location: StateLocation

	public init<Store: StateStore>(contentsOf path: StatePath<Store.PathComponent>, in store: Store) {
		location = StateLocation(path, in: store)
	}

	public init(_ lens: StateLens<Never>) {
		location = lens.location
	}

	public init(_ lens: WritableStateLens<Value>) {
		location = lens.location
	}

	public init(_ lens: WritableStateLens<Never>) {
		location = lens.location
	}
}

extension StateLens where Value: Stateful {
	public var currentValue: Value {
		location.read() as? Value ?? Value()
	}
}

/// An update changed its own state from inside; that inner change is kept.
struct NestedStateUpdate: Error {}

/// Reads and changes the state at one place.
public struct WritableStateLens<Value> {
	let location: StateLocation

	public init<Store: StateStore>(contentsOf path: StatePath<Store.PathComponent>, in store: Store) {
		location = StateLocation(path, in: store)
	}

	public init(_ lens: WritableStateLens<Never>) {
		location = lens.location
	}
}

extension WritableStateLens where Value: Stateful {
	public var currentValue: Value {
		location.read() as? Value ?? Value()
	}

	public func updateValue(_ update: (inout Value) throws -> Void) throws {
		location.lock.lock()
		defer { location.lock.unlock() }
		let before = currentValue
		var value = before
		try update(&value)
		// The update changed this place itself: writing would undo that change.
		if currentValue != before {
			guard value == before else { throw NestedStateUpdate() }
			return
		}
		location.write(value)
	}
}

/// A value that can only be read, with its members.
@dynamicMemberLookup
public struct ReadOnlyLens<Value> {
	public let value: Value

	public init(_ value: Value) {
		self.value = value
	}

	public subscript<Member>(dynamicMember path: KeyPath<Value, Member>) -> Member {
		value[keyPath: path]
	}
}

extension ReadOnlyLens: Equatable where Value: Equatable {}

/// A value with the identity that a diffable data source tells items apart by.
public struct DiffableLens<Value>: Hashable {
	public let value: Value
	private let id: AnyHashable

	// No name that the App Store imports makes one: this is for JetUI, which gives them to a data source.
	public init(value: Value, id: AnyHashable) {
		self.value = value
		self.id = id
	}

	public static func == (left: DiffableLens, right: DiffableLens) -> Bool {
		left.id == right.id
	}

	public func hash(into hasher: inout Hasher) {
		hasher.combine(id)
	}
}
