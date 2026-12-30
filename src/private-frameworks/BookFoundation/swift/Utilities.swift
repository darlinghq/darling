// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

@preconcurrency import Foundation

// MARK: - Property Wrapper & Helpers

private protocol AnyOptional {
	var isNil: Bool { get }
}

extension Optional: AnyOptional {
	var isNil: Bool { self == nil }
}

// GUESS: UserDefaults-backed property wrapper.
@propertyWrapper
public struct UserDefault<Value> {
	public let key: String
	public let defaults: UserDefaults
	public let defaultValue: Value

	public init(_ key: String, defaults: UserDefaults = .standard, defaultValue: Value) {
		self.key = key
		self.defaults = defaults
		self.defaultValue = defaultValue
	}

	public var wrappedValue: Value {
		get {
			(defaults.object(forKey: key) as? Value) ?? defaultValue
		}
		set {
			if let opt = newValue as? AnyOptional, opt.isNil {
				defaults.removeObject(forKey: key)
			} else {
				defaults.set(newValue, forKey: key)
			}
		}
	}
}

// GUESS: Codable notification payload helper protocol.
public protocol Notificationable: Codable {
	static var Name: Notification.Name { get }
}

public extension Notificationable {
	static var Name: Notification.Name {
		Notification.Name(String(reflecting: Self.self))
	}

	init?(notification: Notification) {
		guard let data = notification.userInfo?["payload"] as? Data,
		      let decoded = try? JSONDecoder().decode(Self.self, from: data) else {
			return nil
		}
		self = decoded
	}

	func toNotification(object: Any? = nil) -> Notification? {
		guard let data = try? JSONEncoder().encode(self) else {
			return nil
		}
		return Notification(name: Self.Name, object: object, userInfo: ["payload": data])
	}
}

public protocol ReflectedStringConvertible: CustomStringConvertible {}

public extension ReflectedStringConvertible {
	var description: String {
		let mirror = Mirror(reflecting: self)
		let fields = mirror.children.compactMap { child -> String? in
			guard let label = child.label else { return nil }
			return "\(label): \(child.value)"
		}.joined(separator: ", ")
		return "\(type(of: self))(\(fields))"
	}
}

// GUESS: runtime capability checks.
public struct Capabilities: Sendable {
	public static var isInternalBuild: Bool {
		false
	}
}

// GUESS: locale writing-direction helper.
public struct LocaleLanguageDirection: Sendable {
	public static var isRTL: Bool {
		guard let code = Locale.current.languageCode else { return false }
		return Locale.characterDirection(forLanguage: code) == .rightToLeft
	}
}
