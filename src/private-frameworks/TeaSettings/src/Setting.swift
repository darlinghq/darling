// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Foundation

public enum Domain {
	case standard
	case domain(String)
}

// GUESS: recorded only; it restricts neither reads nor writes.
public enum Access {
	case `public`
	case `protected`
}

public struct Option<A> {
	let label: String
	let value: A
	let description: String?

	public init(label: String, value: A, description: String?) {
		self.label = label
		self.value = value
		self.description = description
	}
}

// The namespace that clients extend with their settings.
public final class Settings {}

public final class Setting<A: Settable> {
	let key: String
	let defaultValue: A
	let domain: Domain
	let access: Access
	var options: [Option<A>] = []
	var clamp: (A) -> A = { $0 }

	public init(_ key: String, defaultValue: A, domain: Domain, access: Access) {
		self.key = key
		self.defaultValue = defaultValue
		self.domain = domain
		self.access = access
	}

	// UserDefaults refuses a suite named like the application's own domain, which the standard one covers.
	var defaults: UserDefaults {
		switch domain {
		case .standard: return .standard
		case .domain(let name): return UserDefaults(suiteName: name) ?? .standard
		}
	}

	var storedValue: A? {
		defaults.object(forKey: key).flatMap { A.convert(from: $0) }.map(clamp)
	}

	var value: A { storedValue ?? defaultValue }
}

extension Setting where A: OptionType {
	public convenience init(_ key: String, defaultValue: A, domain: Domain, access: Access, options: [Option<A>]) {
		self.init(key, defaultValue: defaultValue, domain: domain, access: access)
		self.options = options
	}
}

extension Setting where A == FeatureState {
	public convenience init(_ key: String, defaultValue: FeatureState, access: Access) {
		self.init(key, defaultValue: defaultValue, domain: .standard, access: access)
	}

	// Clients import this form besides the generic initializer.
	public convenience init(_ key: String, defaultValue: FeatureState, domain: Domain, access: Access) {
		self.init(key, defaultValue: defaultValue, domain: domain, access: access, clamp: { $0 })
	}
}

extension Setting {
	convenience init(_ key: String, defaultValue: A, domain: Domain, access: Access, clamp: @escaping (A) -> A) {
		self.init(key, defaultValue: defaultValue, domain: domain, access: access)
		self.clamp = clamp
	}
}

extension Setting where A: RangeType {
	public convenience init(_ key: String, defaultValue: A, min lower: A, max upper: A, access: Access) {
		self.init(key, defaultValue: defaultValue, domain: .standard, access: access,
			clamp: { Swift.min(Swift.max($0, lower), upper) })
	}
}

@propertyWrapper
public final class SettingProperty<A: Settable> {
	let setting: Setting<A>

	public init(_ setting: Setting<A>) {
		self.setting = setting
	}

	public var wrappedValue: A { setting.value }
}

public final class SettingReader {
	public static let shared = SettingReader()

	public func read<A: Settable>(_ setting: Setting<A>) -> A {
		setting.value
	}

	// GUESS: `fallback` answers for the state that decides nothing.
	public func isEnabled(_ setting: Setting<FeatureState>, with fallback: Bool?) -> Bool {
		switch setting.value {
		case .enabled: return true
		case .disabled: return false
		case .default: return fallback ?? false
		}
	}
}

open class SettingGroup {
	private let key: String?
	private var enabled: Bool

	public required init(key: String?, defaultValue: Bool, access: Access) {
		self.key = key
		enabled = defaultValue
	}

	open var isEnabled: Bool {
		key.flatMap { UserDefaults.standard.object(forKey: $0) }.flatMap { Bool.convert(from: $0) } ?? enabled
	}

	// Without a key the state lasts as long as the object.
	open func setEnabled(_ value: Bool) {
		if let key {
			UserDefaults.standard.set(value, forKey: key)
		} else {
			enabled = value
		}
	}
}

public final class AppGroup {
	public let containerURL: URL

	public init(containerURL: URL) {
		self.containerURL = containerURL
	}
}
