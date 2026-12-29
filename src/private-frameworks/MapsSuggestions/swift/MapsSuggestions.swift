// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

// GUESS: reference-boxed lock so copies of the wrapper share thread-safe state.
@propertyWrapper
public struct MapsSuggestionsThreadSafe<Value>: @unchecked Sendable {
	private final class Storage: @unchecked Sendable {
		private let lock = NSLock()
		private var value: Value

		init(_ value: Value) {
			self.value = value
		}

		func get() -> Value {
			lock.lock()
			defer { lock.unlock() }
			return value
		}

		func set(_ newValue: Value) {
			var displaced = newValue
			lock.lock()
			swap(&value, &displaced)
			lock.unlock()
			withExtendedLifetime(displaced) {}
		}
	}

	private let storage: Storage

	public init(wrappedValue: Value) {
		self.storage = Storage(wrappedValue)
	}

	public var wrappedValue: Value {
		get { storage.get() }
		nonmutating set { storage.set(newValue) }
	}
}
