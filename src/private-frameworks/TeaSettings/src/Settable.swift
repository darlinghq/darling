// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Clean-room TeaSettings.framework. There is no public documentation: the types and signatures come from
// the names that applications import. Behavior that the names do not give is marked GUESS.

import Foundation

public protocol Settable: Equatable {
	func toData() -> Any
	static func convert(from data: Any) -> Self?
	static var dataType: DataType { get }
}

// GUESS: no case of it is imported, so it tells no types apart.
public enum DataType {
	case value
}

public protocol OptionType {}

// GUESS: the base protocol.
public protocol RangeType: Comparable {}

// GUESS: stored values are converted like the typed getters of UserDefaults convert them.
extension Bool: Settable {
	public func toData() -> Any { self }
	public static func convert(from data: Any) -> Bool? {
		(data as? NSNumber)?.boolValue ?? (data as? NSString)?.boolValue
	}
	public static var dataType: DataType { .value }
}

extension Int: Settable, RangeType {
	public func toData() -> Any { self }
	public static func convert(from data: Any) -> Int? {
		(data as? NSNumber)?.integerValue ?? (data as? NSString)?.integerValue
	}
	public static var dataType: DataType { .value }
}

extension Int64: Settable, RangeType {
	public func toData() -> Any { self }
	public static func convert(from data: Any) -> Int64? {
		(data as? NSNumber)?.longLongValue ?? (data as? NSString)?.longLongValue
	}
	public static var dataType: DataType { .value }
}

extension Double: Settable, RangeType {
	public func toData() -> Any { self }
	public static func convert(from data: Any) -> Double? {
		(data as? NSNumber)?.doubleValue ?? (data as? NSString)?.doubleValue
	}
	public static var dataType: DataType { .value }
}

extension String: Settable, OptionType {
	public func toData() -> Any { self }
	public static func convert(from data: Any) -> String? {
		(data as? String) ?? (data as? NSNumber)?.stringValue
	}
	public static var dataType: DataType { .value }
}

extension RawRepresentable where RawValue: Settable {
	public func toData() -> Any { rawValue.toData() }
	public static func convert(from data: Any) -> Self? {
		RawValue.convert(from: data).flatMap { Self(rawValue: $0) }
	}
	public static var dataType: DataType { RawValue.dataType }
}

// GUESS: the raw type and raw values.
public enum FeatureState: String, Settable {
	case `default`
	case enabled
	case disabled
}
