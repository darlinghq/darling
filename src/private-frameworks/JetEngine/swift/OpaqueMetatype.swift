// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

/// A type as a value that can be compared, hashed and printed.
public struct OpaqueMetatype: Hashable, CustomStringConvertible {
	private let type: Any.Type

	public init(_ type: Any.Type) {
		self.type = type
	}

	public init(of value: Any) {
		self.init(Swift.type(of: value))
	}

	public var description: String {
		String(describing: type)
	}

	public static func == (left: OpaqueMetatype, right: OpaqueMetatype) -> Bool {
		left.type == right.type
	}

	public func hash(into hasher: inout Hasher) {
		hasher.combine(ObjectIdentifier(type))
	}
}
