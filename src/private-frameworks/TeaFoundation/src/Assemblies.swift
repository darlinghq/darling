// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Combine
import Foundation
import TeaFoundationShim

// GUESS: the one requirement is the only method descriptor applications import.
public protocol AssemblyType {
	func load(in container: ProxyContainer)
}

// GUESS: no requirement or refinement of this protocol is among the imported names.
public protocol BundleAssemblyType {}

private let logLock = NSLock()
private var logged: Set<String> = []

/// In the wording of the Objective-C stub classes, once for each name.
func logStub(_ name: String, in type: Any.Type) {
	let line = "Stub called: \(name) in \(String(reflecting: type))"
	logLock.lock()
	defer { logLock.unlock() }
	if logged.insert(line).inserted {
		NSLog("%@", line)
	}
}

/// The registrations of this framework. Applications also use the class to find its bundle.
public final class FrameworkAssembly: AssemblyType, BundleAssemblyType {
	public func load(in container: ProxyContainer) {
		let registrations = container.private
		registrations.register(StartupTaskManager.self, name: nil) { _ in StartupTaskManager() }.inScope(.singleton)
		registrations.register(BackgroundFetchManager.self, name: nil) { _ in BackgroundFetchManager() }.inScope(.singleton)
		registrations.register(RemoteNotificationManager.self, name: nil) { _ in RemoteNotificationManager() }.inScope(.singleton)
		registrations.register(ApplicationStateManagerType.self, name: nil) { _ in ApplicationStateManager() }.inScope(.singleton)
		registrations.register(SceneStateManagerType.self, name: nil) { _ in SceneStateManager() }.inScope(.singleton)
		registrations.register(ScenePhaseManagerType.self, name: nil) { _ in ScenePhaseManager() }.inScope(.singleton)
		registrations.register(DebugCacheRegistry.self, name: nil) { _ in DebugCacheRegistry() }.inScope(.singleton)
	}
}

// The methods of the Objective-C assemblies are not known, so nothing of them is loaded.
public final class BridgedAssembly: AssemblyType {
	private let assembly: TFAssembly

	public init(_ assembly: TFAssembly) {
		self.assembly = assembly
	}

	public func load(in container: ProxyContainer) {
		logStub("load(in:)", in: BridgedAssembly.self)
	}
}

public final class BridgedBundleAssembly: BundleAssemblyType {
	private let assembly: TFBundleAssembly

	public init(_ assembly: TFBundleAssembly) {
		self.assembly = assembly
		logStub("init(_:)", in: BridgedBundleAssembly.self)
	}
}

/// A resolver for views to hold as an observed object. It never changes.
public final class ObservableResolver: ObservableObject, ResolverType {
	private let base: ResolverType

	public init(_ base: ResolverType) {
		self.base = base
	}

	public var bridgedResolver: TFResolver { base.bridgedResolver }

	public func resolve<A>(_ type: A.Type) -> A? { base.resolve(type) }
	public func resolve<A: AnyObject>(_ type: A.Type) -> A? { base.resolve(type) }
	public func resolve<A>(_ type: A.Type, name: String?) -> A? { base.resolve(type, name: name) }
	public func resolve<A: AnyObject>(_ type: A.Type, name: String?) -> A? { base.resolve(type, name: name) }
	public func resolve<A>(_ type: A.Type, with configure: @escaping (ContextType) -> ()) -> A? { base.resolve(type, with: configure) }
	public func resolve<A: AnyObject>(_ type: A.Type, with configure: @escaping (ContextType) -> ()) -> A? {
		base.resolve(type, with: configure)
	}
}
