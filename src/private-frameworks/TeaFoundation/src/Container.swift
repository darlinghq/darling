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

/// `singleton` is one object for each pool, `containerSingleton` one for each container. Without a scope each
/// resolve makes a new object.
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

	/// Runs after the object is stored in its scope, so two objects may refer to each other.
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

	let lock = NSRecursiveLock()
	let environment: Environment
	let pool: SingletonPool
	var definitions: [Key: Any] = [:]
	var objects: [Key: Any] = [:]
	var callbacks: [Key: [(Any, ResolverType) -> ()]] = [:]
	var pending: [(RegistrationContainer) -> ()] = []
	private var reported: Set<Key> = []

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
		switch definition.scope {
		case nil:
			return make(definition, key, resolver) { _ in }
		case .containerSingleton:
			return objects[key] as? A ?? make(definition, key, resolver) { objects[key] = $0 }
		case .singleton:
			pool.lock.lock()
			defer { pool.lock.unlock() }
			return pool.objects[key] as? A ?? make(definition, key, resolver) { pool.objects[key] = $0 }
		}
	}

	private func make<A>(_ definition: Definition<A>, _ key: Key, _ resolver: Resolver, store: (A) -> ()) -> A? {
		var factory: (ResolverType) -> A? = definition.factory
		if case .testing(let suite) = environment, let replacement = definition.testing[suite] {
			factory = replacement
		}
		guard let object = factory(resolver) else { return nil }
		store(object)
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

final class Context: ContextType {
	var values: [Key: () -> Any?] = [:]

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
