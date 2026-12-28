// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// URL routing. GUESS throughout: the names are those that applications import. In a pattern, the scheme and the
// host ignore case, and a nil host, path or fragment matches any. A path is compared part by part: ":name" takes
// one part as the value of that name, and a last "*" takes all the rest.

import Foundation

public struct URLHandlerPattern {
	public enum Param {
		/// The query item of this name is a value of the match, when the URL has it.
		case optionalExists(String)
	}

	// No condition is among the imported names, so there is none to make.
	public enum Condition {}

	private let scheme: String
	private let host: String?
	private let path: String?
	private let fragment: String?
	private let params: [Param]

	public init(scheme: String, host: String?, path: String?, fragment: String?) {
		self.init(scheme: scheme, host: host, path: path, fragment: fragment, params: [], conditions: [:])
	}

	public init(scheme: String, host: String?, path: String?, fragment: String?, params: [Param],
			conditions: [String: [Condition]]) {
		self.scheme = scheme
		self.host = host
		self.path = path
		self.fragment = fragment
		self.params = params
	}

	func match(_ url: URL) -> URLHandlerMatch? {
		guard let parts = URLComponents(url: url, resolvingAgainstBaseURL: true),
				parts.scheme?.lowercased() == scheme.lowercased(),
				host == nil || parts.host?.lowercased() == host?.lowercased(),
				fragment == nil || parts.fragment == fragment else {
			return nil
		}
		var values: [String: String] = [:]
		for case .optionalExists(let name) in params {
			values[name] = parts.queryItems?.first { $0.name == name }?.value
		}
		if let path = path {
			// Split before decoding, so that an encoded slash stays inside its part.
			var actual = parts.percentEncodedPath.split(separator: "/").map { String($0).removingPercentEncoding ?? String($0) }
			var wanted = path.split(separator: "/").map(String.init)
			if wanted.last == "*" {
				wanted.removeLast()
				actual = Array(actual.prefix(wanted.count))
			}
			guard wanted.count == actual.count else {
				return nil
			}
			for (want, part) in zip(wanted, actual) {
				if want.hasPrefix(":") {
					values[String(want.dropFirst())] = part
				} else if want != part {
					return nil
				}
			}
		}
		return URLHandlerMatch(url: url, values: URLHandlerMatch.Values(values: values))
	}
}

public struct URLHandlerMatch {
	public struct Values {
		let values: [String: String]

		public subscript(name: String) -> String? {
			values[name]
		}
	}

	public let url: URL
	public let values: Values
}

public struct URLHandlerContext<A> {
	public let clientContext: A
	public let match: URLHandlerMatch
}

public protocol URLHandlerType {
	associatedtype URLContextType
	var patterns: [URLHandlerPattern] { get }
	/// Answers whether the URL is dealt with.
	func handleURL(for context: URLHandlerContext<URLContextType>) -> Bool
}

public protocol URLHandlerProcessorType {
	associatedtype URLContextType
	var patterns: [URLHandlerPattern] { get }
	func processURL(for context: URLHandlerContext<URLContextType>)
}

// No requirement is among the imported names.
public protocol AsyncURLHandlerType {}

private func context<A>(_ clientContext: A, _ url: URL, _ patterns: [URLHandlerPattern]) -> URLHandlerContext<A>? {
	for pattern in patterns {
		if let match = pattern.match(url) {
			return URLHandlerContext(clientContext: clientContext, match: match)
		}
	}
	return nil
}

/// Every processor whose pattern matches sees the URL first, then the handlers are asked until one answers true,
/// both in the order they were added. What is added twice runs twice.
open class URLHandlerManager<A> {
	private let lock = NSLock()
	private var processors: [(URL, A) -> ()] = []
	private var handlers: [(URL, A) -> Bool] = []

	public init() {}

	public final func add<H: URLHandlerType>(handler: H) where H.URLContextType == A {
		lock.lock()
		defer { lock.unlock() }
		handlers.append { url, value in
			context(value, url, handler.patterns).map { handler.handleURL(for: $0) } ?? false
		}
	}

	public final func add<P: URLHandlerProcessorType>(processor: P) where P.URLContextType == A {
		lock.lock()
		defer { lock.unlock() }
		processors.append { url, value in
			if let found = context(value, url, processor.patterns) {
				processor.processURL(for: found)
			}
		}
	}

	public final func handle(url: URL, context: A) -> Bool {
		// The calls are made without the lock, so that they may add more.
		lock.lock()
		let (processors, handlers) = (self.processors, self.handlers)
		lock.unlock()
		for process in processors {
			process(url, context)
		}
		return handlers.contains { $0(url, context) }
	}
}
