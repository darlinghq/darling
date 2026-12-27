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

/// The registrations of this framework. Applications also use the class to find its bundle.
public final class FrameworkAssembly: AssemblyType, BundleAssemblyType {
	public func load(in container: ProxyContainer) {}
}

// The methods of the Objective-C assemblies are not known, so nothing of them is loaded.
public final class BridgedAssembly: AssemblyType {
	private let assembly: TFAssembly

	public init(_ assembly: TFAssembly) {
		self.assembly = assembly
	}

	public func load(in container: ProxyContainer) {
	}
}

public final class BridgedBundleAssembly: BundleAssemblyType {
	private let assembly: TFBundleAssembly

	public init(_ assembly: TFBundleAssembly) {
		self.assembly = assembly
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
