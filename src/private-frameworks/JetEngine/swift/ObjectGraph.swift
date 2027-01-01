// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

/// One registration: how a request for a type is answered.
public struct Dependency {
	let key: ObjectIdentifier
	let resolve: (BaseObjectGraph) -> Any?

	public init<A>(satisfying type: A.Type, with value: A) {
		key = ObjectIdentifier(type)
		resolve = { _ in value }
	}

	/// The value is asked of the graph at each request; nil counts as not registered.
	public init<A>(satisfying type: A.Type, resolving: @escaping (BaseObjectGraph) -> A?) {
		key = ObjectIdentifier(type)
		resolve = { resolving($0) }
	}
}

/// Dependencies by type. A graph never changes its dependencies: adding returns a new graph.
public class BaseObjectGraph {
	public var name: String
	private let values: [ObjectIdentifier: (BaseObjectGraph) -> Any?]
	private static let processDefault = BaseObjectGraph(name: "default")

	required init(name: String, values: [ObjectIdentifier: (BaseObjectGraph) -> Any?]) {
		self.name = name
		self.values = values
	}

	public convenience init(_ other: BaseObjectGraph) {
		self.init(name: other.name, values: other.values)
	}

	public convenience init(name: String, _ dependencies: Dependency...) {
		self.init(name: name, values: Dictionary(dependencies.map { ($0.key, $0.resolve) }) { $1 })
	}

	public func adding(dependency: Dependency) -> Self {
		adding(allDependencies: CollectionOfOne(dependency))
	}

	public func adding<S: Sequence>(allDependencies: S) -> Self where S.Element == Dependency {
		var new = values
		for dependency in allDependencies {
			new[dependency.key] = dependency.resolve
		}
		return Self(name: name, values: new)
	}

	public func adding(allDependenciesOf other: BaseObjectGraph) -> Self {
		Self(name: name, values: values.merging(other.values) { $1 })
	}

	fileprivate func value<A>(_ type: A.Type) -> A? {
		values[ObjectIdentifier(type)]?(self).map { $0 as! A }
	}
}

extension BaseObjectGraph {
	/// The process-wide graph. It is empty: no name that the App Store imports replaces it.
	public static var current: Self {
		guard let graph = processDefault as? Self else {
			fatalError("JetEngine: no current \(Self.self)")
		}
		return graph
	}

	public func optional<A>(_ type: A.Type) -> A? {
		value(type)
	}

	// The apps' names for these two say _JetEngine_SwiftUI; aliases.txt exports them under those names too.
	public func inject<A>(_ type: A.Type) -> A {
		guard let found = value(type) else {
			fatalError("JetEngine: no dependency registered for \(String(reflecting: type))")
		}
		return found
	}

	public func injectIfAvailable<A>(_ type: A.Type) -> A? {
		value(type)
	}
}

public protocol Injectable {
	associatedtype MemberObjectGraph: BaseObjectGraph
}

public func inject<A, B: BaseObjectGraph>(_ type: A.Type, from graph: B) -> A {
	graph.inject(type)
}

public func inject<A: Injectable>(_ type: A.Type, from graph: A.MemberObjectGraph) -> A {
	graph.inject(type)
}
