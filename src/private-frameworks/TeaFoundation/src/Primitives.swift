// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Locks, caches and values that are safe to use from several threads. GUESS throughout.

import Darwin
import Foundation

// GUESS: no requirement is among the imported names; these two are what sync() needs.
public protocol Lock {
	func lock()
	func unlock()
}

extension Lock {
	public func sync<A>(_ block: () -> A) -> A {
		lock()
		defer { unlock() }
		return block()
	}
}

public final class UnfairLock: Lock {
	public struct Options: OptionSet {
		public let rawValue: Int

		public init(rawValue: Int) {
			self.rawValue = rawValue
		}

		public static var dataSynchronization: Options { Options(rawValue: 1) }
	}

	private let unfair = UnsafeMutablePointer<os_unfair_lock>.allocate(capacity: 1)

	// The options tune the kernel's lock, which changes nothing that a program can see.
	public init(options: Options) {
		unfair.initialize(to: os_unfair_lock())
	}

	deinit {
		unfair.deallocate()
	}

	public func lock() {
		os_unfair_lock_lock(unfair)
	}

	public func unlock() {
		os_unfair_lock_unlock(unfair)
	}
}

@propertyWrapper
public final class Atomic<A> {
	private let lock = NSLock()
	private var value: A

	public init(wrappedValue: A) {
		value = wrappedValue
	}

	public var wrappedValue: A {
		get {
			lock.lock()
			defer { lock.unlock() }
			return value
		}
		set {
			lock.lock()
			defer { lock.unlock() }
			value = newValue
		}
	}
}

public struct LazyOptions: OptionSet {
	public let rawValue: Int

	public init(rawValue: Int) {
		self.rawValue = rawValue
	}
}

/// A value that is loaded once, at its first use.
public class Lazy<A> {
	private let lock = NSRecursiveLock()
	private var loadBlock: (() -> A)?
	private var loaded: A?

	// No option is known.
	public init(options: LazyOptions, loadBlock: @escaping () -> A) {
		self.loadBlock = loadBlock
	}

	public var value: A {
		lock.lock()
		defer { lock.unlock() }
		if let load = loadBlock {
			loaded = load()
			loadBlock = nil
		}
		return loaded!
	}
}

extension Lazy: Equatable where A: Equatable {
	public static func == (left: Lazy<A>, right: Lazy<A>) -> Bool {
		left.value == right.value
	}
}

public final class Cache<Key: Hashable, Value> {
	private let lock = NSLock()
	private var values: [Key: Value]

	public init() {
		values = [:]
	}

	public init(_ values: [Key: Value]) {
		self.values = values
	}

	public subscript(key: Key) -> Value? {
		get {
			lock.lock()
			defer { lock.unlock() }
			return values[key]
		}
		set {
			lock.lock()
			defer { lock.unlock() }
			values[key] = newValue
		}
	}
}

/// At most `maxSize` values that expire: the one that was used longest ago goes first. A value that does not expire
/// stays and does not count.
public final class LRUCache<Key: Hashable, Value> {
	private let lock = NSLock()
	private let maxSize: Int
	private var values: [Key: Value] = [:]
	/// The keys that expire, the latest used last.
	private var order: [Key] = []

	public init(maxSize: Int) {
		self.maxSize = maxSize
	}

	public func cache(value: Value, for key: Key, expires: Bool) {
		lock.lock()
		defer { lock.unlock() }
		values[key] = value
		order.removeAll { $0 == key }
		if expires {
			order.append(key)
			while order.count > max(maxSize, 0) {
				values[order.removeFirst()] = nil
			}
		}
	}

	public subscript(key: Key) -> Value? {
		lock.lock()
		defer { lock.unlock() }
		if let index = order.firstIndex(of: key) {
			order.append(order.remove(at: index))
		}
		return values[key]
	}
}

// GUESS: binary serialization protocols inferred from WeatherDaemon conformances.
public protocol BinaryDecodable {
	static func read(from data: inout Data) throws -> Self
}

public protocol BinaryEncodable {
	func write(to data: inout Data) throws
}

// GUESS: concise structured description protocols inferred from WeatherCore conformances.
public protocol ShortDescriptionType {
	func describe(withIndentation indentation: Int) -> String
}

// The descriptions that are being made on a thread, one inside the other.
private let depthKey = "TeaFoundation.ShortDescription.depth"

public struct ShortDescription<A>: ShortDescriptionType {
	private static var maxDepth: Int { 4 }

	private let name: String?
	private let fields: [String: Any]

	public init(name: String? = nil, _ fields: [String: Any]) {
		self.name = name
		self.fields = fields
	}

	public func describe(withIndentation indentation: Int) -> String {
		let level = min(max(0, indentation), Self.maxDepth)
		let pad = String(repeating: "  ", count: level)
		let header = name ?? String(describing: A.self)
		// A value can reach itself through a collection, whose description starts again without indentation, and
		// more than once, so the limit has to be small.
		// Darling's Foundation declares the dictionary optional, that of macOS does not.
		let found: NSMutableDictionary? = Thread.current.threadDictionary
		let thread = found!
		let depth = thread[depthKey] as? Int ?? 0
		if level >= Self.maxDepth || depth >= Self.maxDepth {
			return "\(pad)\(header)(...)"
		}
		thread[depthKey] = depth + 1
		defer { thread[depthKey] = depth }
		if fields.isEmpty {
			return "\(pad)\(header)()"
		}
		let parts = fields.sorted { $0.key < $1.key }.map { (key, raw) -> String in
			let rendered: String
			if let nested = raw as? ShortDescriptionType {
				rendered = nested.describe(withIndentation: level + 1)
			} else if let describable = raw as? ShortDescribable {
				rendered = describable.shortDescription.describe(withIndentation: level + 1)
			} else {
				rendered = String(describing: raw)
			}
			return "\(key): \(rendered)"
		}
		return "\(pad)\(header)(\(parts.joined(separator: ", ")))"
	}
}

public protocol ShortDescribable: CustomStringConvertible {
	var shortDescription: ShortDescriptionType { get }
}

public extension ShortDescribable {
	var description: String {
		shortDescription.describe(withIndentation: 0)
	}
}
