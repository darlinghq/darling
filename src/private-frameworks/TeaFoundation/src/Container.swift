// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Dependency injection. There is no public documentation: the names are those that applications import, and the
// behaviour follows the model of Swinject (MIT): registrations by type and name, a factory that gets a resolver,
// and scopes. GUESS throughout.

import Foundation
import TeaFoundationShim

// GUESS: the requirements are those whose dispatch thunks applications import.
public protocol ResolverType {
	var bridgedResolver: TFResolver { get }
	func resolve<A>(_ type: A.Type) -> A?
	func resolve<A: AnyObject>(_ type: A.Type) -> A?
	func resolve<A>(_ type: A.Type, name: String?) -> A?
	func resolve<A: AnyObject>(_ type: A.Type, name: String?) -> A?
	func resolve<A>(_ type: A.Type, with: @escaping (ContextType) -> ()) -> A?
	func resolve<A: AnyObject>(_ type: A.Type, with: @escaping (ContextType) -> ()) -> A?
}

// GUESS: the requirements are those whose dispatch thunks applications import.
/// Values that take the place of registrations while one object is being resolved.
public protocol ContextType {
	func use<A>(_ value: A, for type: A.Type, name: String?)
	func useWeak<A: AnyObject>(_ value: A, for type: A.Type)
}

// GUESS: the requirements are those whose dispatch thunks applications import.
public protocol CallbackRegistrationType {
	func whenResolving<A>(_ type: A.Type, scope: CallbackScope, callback: @escaping (A, ResolverType) -> ())
	func whenResolving<A: AnyObject>(_ type: A.Type, scope: CallbackScope, callback: @escaping (A, ResolverType) -> ())
}

/// `singleton` is one object for each pool, `containerSingleton` one for each container. An object without a scope
/// is shared until the outermost resolve returns, Swinject's default "graph" scope.
public enum Scope {
	case singleton
	case containerSingleton
}

public enum CallbackScope {
	case any
}

struct Key: Hashable {
	let type: ObjectIdentifier
	let name: String?

	init(_ type: Any.Type, _ name: String? = nil) {
		self.type = ObjectIdentifier(type)
		self.name = name
	}
}

/// The objects of the `singleton` scope, which containers that share a pool share.
public final class SingletonPool {
	// The one lock of all containers that share the pool: with one of their own each, two threads deadlock.
	// Containers with separate pools still do when factories of each resolve in the other.
	let lock = NSRecursiveLock()
	var objects: [Key: Any] = [:]

	public init() {}
}

public final class Definition<A> {
	var factory: (ResolverType) -> A
	var scope: Scope?
	var configurations: [(A, ResolverType) -> ()] = []
	var testing: [Container.TestSuite: (ResolverType) -> A?] = [:]

	init(factory: @escaping (ResolverType) -> A) {
		self.factory = factory
	}

	@discardableResult
	public func inScope(_ scope: Scope) -> Self {
		self.scope = scope
		return self
	}

	/// Runs after the object is stored, so two objects may refer to each other.
	@discardableResult
	public func thenConfigure(_ configuration: @escaping (A, ResolverType) -> ()) -> Self {
		configurations.append(configuration)
		return self
	}

	@discardableResult
	public func thenConfigure<B>(as type: B.Type, configuration: @escaping (B, ResolverType) -> ()) -> Self {
		thenConfigure { object, resolver in
			if let object = object as? B {
				configuration(object, resolver)
			}
		}
	}

	/// The factory that replaces the registered one in a container of that test suite.
	@discardableResult
	public func whenTesting(_ suite: Container.TestSuite, _ factory: @escaping (ResolverType) -> A?) -> Self {
		testing[suite] = factory
		return self
	}
}

public final class RegistrationContainer {
	unowned let container: Container

	init(_ container: Container) {
		self.container = container
	}

	@discardableResult
	public func register<A>(_ type: A.Type, name: String?, factory: @escaping (ResolverType) -> A) -> Definition<A> {
		container.add(Definition(factory: factory), for: Key(type, name))
	}

	@discardableResult
	public func register<A: AnyObject>(_ type: A.Type, name: String?, factory: @escaping (ResolverType) -> A) -> Definition<A> {
		container.add(Definition(factory: factory), for: Key(type, name))
	}

	/// The block makes its registrations when something is first resolved.
	public func lazy(block: @escaping (RegistrationContainer) -> ()) {
		container.lock.lock()
		defer { container.lock.unlock() }
		container.pending.append(block)
	}
}

/// What an assembly gets. GUESS: `public` and `private` registrations share the container's one set.
public final class ProxyContainer {
	public let `public`: RegistrationContainer
	public let `private`: RegistrationContainer
	public let callback: CallbackRegistrationType

	init(_ container: Container) {
		self.public = RegistrationContainer(container)
		self.private = RegistrationContainer(container)
		self.callback = container
	}
}

public final class Container {
	public enum TestSuite: Equatable, Hashable {
		case automation
		case performance
	}

	public enum Environment: CustomStringConvertible {
		case normal
		// Backticks give the symbol that applications import: an empty label in a tuple.
		case testing(`_`: TestSuite)

		public var description: String {
			switch self {
			case .normal: return "normal"
			case .testing(let suite): return "testing(\(suite))"
			}
		}
	}

	var lock: NSRecursiveLock { pool.lock }
	let environment: Environment
	let pool: SingletonPool
	var definitions: [Key: Any] = [:]
	var objects: [Key: Any] = [:]
	var callbacks: [Key: [(Any, ResolverType) -> ()]] = [:]
	var pending: [(RegistrationContainer) -> ()] = []
	private var reported: Set<Key> = []

	/// What one resolve shares. With other context values it is another object.
	private struct Node: Hashable {
		let key: Key
		let context: Context?
	}

	// The objects without a scope, until the outermost resolve returns.
	private var graph: [Node: Any] = [:]
	private var depth = 0
	// The factories that are running, outermost first. nil stands for thenConfigure, after which a type may be made
	// again, as its object is stored by then.
	private var making: [(node: Node, name: String)?] = []

	// GUESS: applications import no initializer, but without one nothing can make a container.
	public init(assemblies: [AssemblyType], environment: Environment = .normal, pool: SingletonPool = SingletonPool()) {
		self.environment = environment
		self.pool = pool
		let proxy = ProxyContainer(self)
		for assembly in [FrameworkAssembly() as AssemblyType] + assemblies {
			assembly.load(in: proxy)
		}
	}

	public var resolver: ResolverType {
		Resolver(container: self)
	}

	func add<A>(_ definition: Definition<A>, for key: Key) -> Definition<A> {
		lock.lock()
		defer { lock.unlock() }
		definitions[key] = definition
		return definition
	}

	func object<A>(_ type: A.Type, name: String?, resolver: Resolver) -> A? {
		lock.lock()
		defer { lock.unlock() }
		let key = Key(type, name)
		if let value = resolver.context?.values[key] {
			return value() as? A
		}
		while !pending.isEmpty {
			pending.removeFirst()(RegistrationContainer(self))
		}
		guard let definition = definitions[key] as? Definition<A> else {
			if reported.insert(key).inserted {
				NSLog("TeaFoundation: nothing is registered for %@%@", String(reflecting: type), name.map { " named \($0)" } ?? "")
			}
			return nil
		}
		depth += 1
		defer {
			depth -= 1
			if depth == 0 {
				graph = [:]
			}
		}
		let node = Node(key: key, context: resolver.context)
		switch definition.scope {
		case nil:
			return make(definition, node, resolver, stored: { graph[node].flatMap { $0 as? A } }) { graph[node] = $0 }
		case .containerSingleton:
			return make(definition, node, resolver, stored: { objects[key].flatMap { $0 as? A } }) { objects[key] = $0 }
		case .singleton:
			return make(definition, node, resolver, stored: { pool.objects[key].flatMap { $0 as? A } }) { pool.objects[key] = $0 }
		}
	}

	// `stored` must unwrap before it casts: for an optional A, a missing object casts to a present nil.
	private func make<A>(_ definition: Definition<A>, _ node: Node, _ resolver: Resolver, stored: () -> A?,
	                     store: (A) -> ()) -> A? {
		if let object = stored() {
			return object
		}
		var factory: (ResolverType) -> A? = definition.factory
		if case .testing(let suite) = environment, let replacement = definition.testing[suite] {
			factory = replacement
		}
		let name = String(reflecting: A.self)
		let running = making[(making.lastIndex { $0 == nil }.map { $0 + 1 } ?? 0)...].compactMap { $0 }
		if let first = running.firstIndex(where: { $0.node == node }) {
			let cycle = running[first...].map { $0.name } + [name]
			fatalError("TeaFoundation: these factories need each other: \(cycle.joined(separator: " -> "))")
		}
		making.append((node, name))
		let made = factory(resolver)
		making.removeLast()
		// A thenConfigure below the factory may have made and stored the object already; that one counts.
		if let object = stored() {
			return object
		}
		guard let object = made else { return nil }
		store(object)
		making.append(nil)
		defer { making.removeLast() }
		for configuration in definition.configurations {
			configuration(object, resolver)
		}
		for callback in callbacks[Key(A.self)] ?? [] {
			callback(object, resolver)
		}
		return object
	}

	private func observe<A>(_ type: A.Type, _ callback: @escaping (A, ResolverType) -> ()) {
		lock.lock()
		defer { lock.unlock() }
		callbacks[Key(type), default: []].append { object, resolver in
			if let object = object as? A {
				callback(object, resolver)
			}
		}
	}
}

extension Container: CallbackRegistrationType {
	public func whenResolving<A>(_ type: A.Type, scope: CallbackScope, callback: @escaping (A, ResolverType) -> ()) {
		observe(type, callback)
	}

	public func whenResolving<A: AnyObject>(_ type: A.Type, scope: CallbackScope, callback: @escaping (A, ResolverType) -> ()) {
		observe(type, callback)
	}
}

final class Context: ContextType, Hashable {
	var values: [Key: () -> Any?] = [:]

	static func == (left: Context, right: Context) -> Bool { left === right }

	func hash(into hasher: inout Hasher) {
		hasher.combine(ObjectIdentifier(self))
	}

	func use<A>(_ value: A, for type: A.Type, name: String?) {
		values[Key(type, name)] = { value }
	}

	func useWeak<A: AnyObject>(_ value: A, for type: A.Type) {
		values[Key(type)] = { [weak value] in value }
	}
}

struct Resolver: ResolverType {
	let container: Container
	var context: Context? = nil

	var bridgedResolver: TFResolver { BridgedResolver() }

	func resolve<A>(_ type: A.Type) -> A? {
		container.object(type, name: nil, resolver: self)
	}

	func resolve<A: AnyObject>(_ type: A.Type) -> A? {
		container.object(type, name: nil, resolver: self)
	}

	func resolve<A>(_ type: A.Type, name: String?) -> A? {
		container.object(type, name: name, resolver: self)
	}

	func resolve<A: AnyObject>(_ type: A.Type, name: String?) -> A? {
		container.object(type, name: name, resolver: self)
	}

	func resolve<A>(_ type: A.Type, with configure: @escaping (ContextType) -> ()) -> A? {
		container.object(type, name: nil, resolver: adding(configure))
	}

	func resolve<A: AnyObject>(_ type: A.Type, with configure: @escaping (ContextType) -> ()) -> A? {
		container.object(type, name: nil, resolver: adding(configure))
	}

	private func adding(_ configure: (ContextType) -> ()) -> Resolver {
		let context = Context()
		context.values = self.context?.values ?? [:]
		configure(context)
		return Resolver(container: container, context: context)
	}
}

// TFResolver has no known methods.
final class BridgedResolver: NSObject, TFResolver {}
