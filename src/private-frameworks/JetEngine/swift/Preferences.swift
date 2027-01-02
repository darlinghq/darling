// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

public protocol AnyPreferenceKey {
	var lookupName: String { get }
}

public struct PreferenceKey<Value>: AnyPreferenceKey {
	public let lookupName: String

	public init(_ name: String) {
		lookupName = name
	}
}

// Only removeValue(forKey:) is an imported requirement; the other two are our own.
public protocol Preferences: AnyObject {
	func removeValue(forKey key: AnyPreferenceKey)
	func object(forKey name: String) -> Any?
	func set(_ value: Any?, forKey name: String)
}

extension Preferences {
	public subscript<Value>(key: PreferenceKey<Value>) -> Value? {
		get { object(forKey: key.lookupName).flatMap { $0 as? Value } }
		set { set(newValue.map { $0 as Any }, forKey: key.lookupName) }
	}

	/// A group of preferences: the same store with the group's name before every name.
	public subscript(key: PreferenceKey<Preferences>) -> Preferences {
		ScopedPreferences(base: self, prefix: key.lookupName + ".")
	}
}

final class ScopedPreferences: Preferences {
	private let base: Preferences
	private let prefix: String

	init(base: Preferences, prefix: String) {
		self.base = base
		self.prefix = prefix
	}

	func removeValue(forKey key: AnyPreferenceKey) {
		base.set(nil, forKey: prefix + key.lookupName)
	}

	func object(forKey name: String) -> Any? {
		base.object(forKey: prefix + name)
	}

	func set(_ value: Any?, forKey name: String) {
		base.set(value, forKey: prefix + name)
	}
}

/// The application's user defaults. A value that is not a property list stays in memory.
public final class LocalPreferences: Preferences {
	public static let currentApplication = LocalPreferences()

	private let defaults = UserDefaults.standard
	private let lock = NSLock()
	private var others: [String: Any] = [:]

	public func removeValue(forKey key: AnyPreferenceKey) {
		set(nil, forKey: key.lookupName)
	}

	// UserDefaults tells its observers before it returns, so it is never called with the lock held.
	public func object(forKey name: String) -> Any? {
		lock.lock()
		let other = others[name]
		lock.unlock()
		return other ?? defaults.object(forKey: name)
	}

	public func set(_ value: Any?, forKey name: String) {
		let isList = value.map { PropertyListSerialization.propertyList($0, isValidFor: .binary) } ?? false
		lock.lock()
		others[name] = isList ? nil : value
		lock.unlock()
		if isList {
			defaults.set(value, forKey: name)
		} else {
			defaults.removeObject(forKey: name)
		}
	}
}
